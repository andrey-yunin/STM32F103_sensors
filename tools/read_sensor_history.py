#!/usr/bin/env python3
"""Read Sensor RAM through ST-Link HOTPLUG; never halt, reset or program MCU."""

import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


PROJECT = Path(__file__).resolve().parents[1]
PLUGIN_ROOT = Path.home() / 'st/stm32cubeide_1.19.0/plugins'
RAM_START, RAM_END = 0x20000000, 0x20005000


def find_tool(name, override=None):
    if override:
        return str(Path(override).resolve())
    found = shutil.which(name)
    if found:
        return found
    matches = sorted(PLUGIN_ROOT.glob(f'*/tools/bin/{name}'))
    if not matches:
        raise ValueError(f'Не найден {name}; укажи путь соответствующим аргументом.')
    return str(matches[-1])


def flash_segments(elf):
    """Extract file-backed Flash PT_LOAD ranges from a little-endian ARM ELF32."""
    data = Path(elf).read_bytes()
    if data[:6] != b'\x7fELF\x01\x01' or len(data) < 52:
        raise ValueError('Нужен little-endian ELF32.')
    header = struct.unpack_from('<16sHHIIIIIHHHHHH', data)
    if header[2] != 40 or header[9] != 32:
        raise ValueError('Неподдерживаемый ARM ELF/program header.')
    segments = []
    for i in range(header[10]):
        kind, offset, _, address, size, _, _, _ = struct.unpack_from(
            '<IIIIIIII', data, header[5] + i * header[9])
        if kind == 1 and size and 0x08000000 <= address < 0x08020000:
            if address + size > 0x08020000 or offset + size > len(data):
                raise ValueError('Сегмент выходит за границы Flash/ELF.')
            segments.append((address, data[offset:offset + size]))
    if not segments:
        raise ValueError('Не найдены Flash-сегменты ELF.')
    return segments


def flash_sections(elf):
    """Map allocated, file-backed sections to Flash LMA; segment gaps are not code."""
    data = Path(elf).read_bytes()
    flash_segments(elf)  # Validate supported ELF header and Flash bounds first.
    header = struct.unpack_from('<16sHHIIIIIHHHHHH', data)
    if header[11] != 40 or not header[12]:
        raise ValueError('Нет поддерживаемой таблицы ELF-секций.')
    loads = [struct.unpack_from('<IIIIIIII', data, header[5] + i * header[9])
             for i in range(header[10])]
    sections = []
    for i in range(header[12]):
        _, kind, flags, _, offset, size, _, _, _, _ = struct.unpack_from(
            '<IIIIIIIIII', data, header[6] + i * header[11])
        if not flags & 2 or kind == 8 or not size:
            continue  # Not SHF_ALLOC, SHT_NOBITS, or empty.
        matches = [load for load in loads if load[0] == 1
                   and load[1] <= offset and offset + size <= load[1] + load[4]]
        if len(matches) != 1:
            raise ValueError('Секция ELF не сопоставлена однозначно с PT_LOAD.')
        load = matches[0]
        address = load[3] + offset - load[1]
        if not 0x08000000 <= address < address + size <= 0x08020000:
            raise ValueError('Файловая секция программы вне поддерживаемой Flash.')
        sections.append((address, data[offset:offset + size]))
    if not sections:
        raise ValueError('Нет файловых секций программы для сравнения.')
    return sections


def verify_flash_capture(out, elf, segments):
    actual = [(out / f'flash_{i}.bin').read_bytes() for i in range(len(segments))]
    coverage = [bytearray(len(expected)) for _, expected in segments]
    for index, (_, expected) in enumerate(segments):
        if len(actual[index]) != len(expected):
            raise ValueError('Неполный Flash-снимок.')
    checked = 0
    for address, expected in flash_sections(elf):
        matches = [(i, address - start) for i, (start, contents) in enumerate(segments)
                   if start <= address and address + len(expected) <= start + len(contents)]
        if len(matches) != 1:
            raise ValueError('Секция выходит за границы захвата Flash.')
        index, offset = matches[0]
        if actual[index][offset:offset + len(expected)] != expected:
            raise ValueError(f'Код/данные секции во Flash не совпадают с ELF (секция {address:#010x}). '
                             'RAM не интерпретируется; укажи ELF загруженной прошивки.')
        coverage[index][offset:offset + len(expected)] = b'\x01' * len(expected)
        checked += len(expected)
    padding_differences = []
    for index, (address, expected) in enumerate(segments):
        padding_differences.extend(hex(address + offset)
            for offset, (a, b) in enumerate(zip(actual[index], expected))
            if not coverage[index][offset] and a != b)
    return {'flash_sections_match_elf': True, 'checked_section_bytes': checked,
            'flash_matches_elf': not padding_differences,
            'non_section_padding_differences': padding_differences}


def elf_layout(elf, gdb):
    # GDB only opens a local ELF: no target connection, no debugger server.
    members = ('state', 'initial', 'latest', 'history', 'history_count',
               'initial_valid', 'latest_valid', 'history_overflow')
    sample_members = ('timestamp_ms', 'first_channel', 'second_channel', 'pair_state')
    states = ('SENSOR_OBSERVATION_IDLE', 'SENSOR_OBSERVATION_SEARCHING',
              'SENSOR_OBSERVATION_DETECTED')
    expressions = {'address': '(unsigned long)&sensor_observation',
                   'size': 'sizeof(sensor_observation)',
                   'sample_size': 'sizeof(sensor_observation.initial)',
                   'capacity': 'sizeof(sensor_observation.history)/sizeof(sensor_observation.initial)',
                   'busy_address': '(unsigned long)&sensor_search_busy',
                   'busy_size': 'sizeof(sensor_search_busy)'}
    for prefix, names, base in (('field', members, 'sensor_observation'),
                                ('sample', sample_members, 'sensor_observation.initial')):
        for name in names:
            expressions[f'{prefix}_{name}_offset'] = f'(unsigned long)&{base}.{name} - (unsigned long)&{base}'
            expressions[f'{prefix}_{name}_size'] = f'sizeof({base}.{name})'
    expressions.update({name: name for name in states})
    # Bundled ARM GDB has no Python support; plain offline printf works.
    script = '\n'.join(f'printf "SENSOR_{key}=%u\\n", {expr}'
                       for key, expr in expressions.items()) + '\n'
    with tempfile.TemporaryDirectory(prefix='sensor_symbols_') as temp:
        commands = Path(temp) / 'symbols.gdb'
        commands.write_text(script)
        result = subprocess.run([gdb, '-nx', '-q', '-batch', str(elf),
                                 '-x', str(commands)], capture_output=True, text=True,
                                timeout=20)
    lines = [line for line in result.stdout.splitlines() if line.startswith('SENSOR_')]
    if result.returncode or len(lines) != len(expressions):
        raise ValueError('Не удалось прочитать DWARF из ELF:\n' + result.stdout + result.stderr)
    values = {key.removeprefix('SENSOR_'): int(value)
              for key, value in (line.split('=', 1) for line in lines)}
    layout = {key: values[key] for key in ('address', 'size', 'sample_size',
                                          'capacity', 'busy_address', 'busy_size')}
    for key, prefix, names in (('fields', 'field', members),
                                ('sample_fields', 'sample', sample_members)):
        layout[key] = {name: {part: values[f'{prefix}_{name}_{part}']
                              for part in ('offset', 'size')} for name in names}
    layout['states'] = {str(values[name]): name for name in states}
    for key in ('state', 'initial', 'latest', 'history', 'history_count',
                'initial_valid', 'latest_valid', 'history_overflow'):
        field = layout['fields'][key]
        if field['offset'] < 0 or field['offset'] + field['size'] > layout['size']:
            raise ValueError('Некорректное расположение поля ' + key)
    if layout['sample_size'] <= 0 or layout['capacity'] != 32:
        raise ValueError('Неожиданная структура журнала; требуется сверка кода.')
    for address, size in ((layout['address'], layout['size']),
                          (layout['busy_address'], layout['busy_size'])):
        if not RAM_START <= address < address + size <= RAM_END:
            raise ValueError('Символы выходят за RAM STM32F103xB.')
    return layout


def memory_range(layout):
    start = min(layout['address'], layout['busy_address'])
    end = max(layout['address'] + layout['size'],
              layout['busy_address'] + layout['busy_size'])
    return start, end - start


def decode_snapshot(raw, layout):
    start, size = memory_range(layout)
    if len(raw) != size:
        raise ValueError(f'Неполный RAM-снимок: {len(raw)} вместо {size} байт.')
    base = layout['address'] - start

    def number(offset, size):
        chunk = raw[offset:offset + size]
        if len(chunk) != size:
            raise ValueError('Поле выходит за границы снимка.')
        return int.from_bytes(chunk, 'little')

    def field(name):
        item = layout['fields'][name]
        return number(base + item['offset'], item['size'])

    def sample(offset):
        values = {key: number(offset + item['offset'], item['size'])
                  for key, item in layout['sample_fields'].items()}
        if (values['first_channel'], values['second_channel']) != (5, 6) or values['pair_state'] > 3:
            raise ValueError('Некорректный снимок XS5/XS6; проверь образ и чтение.')
        return values

    flags = {key: field(key) for key in ('initial_valid', 'latest_valid', 'history_overflow')}
    busy = number(layout['busy_address'] - start, layout['busy_size'])
    if any(value not in (0, 1) for value in (*flags.values(), busy)):
        raise ValueError('Некорректные bool-поля RAM.')
    count, state = field('history_count'), field('state')
    if count > layout['capacity'] or str(state) not in layout['states']:
        raise ValueError('Некорректное состояние/счётчик журнала.')
    result = {'state': layout['states'][str(state)], 'busy': bool(busy),
              'history_count': count, **{key: bool(value) for key, value in flags.items()}}
    for key in ('initial', 'latest'):
        result[key] = sample(base + layout['fields'][key]['offset']) if flags[key + '_valid'] else None
    history_base = base + layout['fields']['history']['offset']
    result['history'] = [sample(history_base + i * layout['sample_size']) for i in range(count)]
    return result


def render(snapshot):
    print(f"state={snapshot['state']}  busy={int(snapshot['busy'])}  "
          f"history_count={snapshot['history_count']}  overflow={int(snapshot['history_overflow'])}")
    print('Запись          Время MCU, мс   GPIO   XS5        XS6')

    def row(label, value):
        if value is None:
            print(f'{label:<16} —')
            return
        state = value['pair_state']
        levels = ['перекрыт' if state & (1 << bit) else 'открыт' for bit in (0, 1)]
        print(f"{label:<16} {value['timestamp_ms']:>12}   {state:02b}     {levels[0]:<10} {levels[1]}")

    row('initial', snapshot['initial'])
    row('latest', snapshot['latest'])
    for index, value in enumerate(snapshot['history']):
        row(f'history[{index}]', value)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--elf', type=Path, default=PROJECT / 'Debug/STM32F103_sensors.elf')
    parser.add_argument('--gdb')
    parser.add_argument('--programmer')
    parser.add_argument('--serial', help='ST-Link serial, если подключено несколько отладчиков')
    parser.add_argument('--out', type=Path, help='Новый каталог для raw/log/JSON (по умолчанию /tmp)')
    parser.add_argument('--layout-only', action='store_true', help='Только ELF, без подключения к плате')
    parser.add_argument('--capture', type=Path, help='Разобрать сохранённый каталог, без подключения к плате')
    args = parser.parse_args()
    elf = args.elf.resolve()
    elf_hash = hashlib.sha256(elf.read_bytes()).hexdigest()
    layout = elf_layout(elf, find_tool('arm-none-eabi-gdb', args.gdb))
    segments = flash_segments(elf)
    if args.layout_only:
        print(json.dumps({'elf': str(elf), 'sha256': elf_hash, 'layout': layout,
                          'flash_ranges': [(hex(addr), len(data)) for addr, data in segments]}, indent=2))
        return
    if args.capture:
        if args.out:
            raise ValueError('--capture и --out не совмещаются.')
        out = args.capture.resolve()
        request = json.loads((out / 'request.json').read_text())
        if request['elf_sha256'] != elf_hash or request['layout'] != layout:
            raise ValueError('ELF/layout отличается от сохранённого запроса; нельзя переиспользовать RAM-снимок.')
        interpret_capture(out, elf, layout, segments, elf_hash)
        return
    programmer = find_tool('STM32_Programmer_CLI', args.programmer)
    out = args.out or Path(tempfile.mkdtemp(prefix='sensor_ram_'))
    if args.out:
        out.mkdir(parents=True, exist_ok=False)
    out = out.resolve()
    print(f'Артефакты: {out}', flush=True)
    connection = [programmer, '-c', 'port=SWD', 'mode=HOTPLUG', 'freq=1000']
    if args.serial:
        connection.append('sn=' + args.serial)
    commands = []
    for index, (address, expected) in enumerate(segments):
        commands.extend(['-u', hex(address), str(len(expected)), str(out / f'flash_{index}.bin')])
    start, size = memory_range(layout)
    for index in range(2):
        commands.extend(['-u', hex(start), str(size), str(out / f'ram_{index}.bin')])
    command = connection + commands
    (out / 'request.json').write_text(json.dumps({'command': command, 'elf': str(elf),
        'elf_sha256': elf_hash, 'layout': layout}, indent=2) + '\n')
    result = subprocess.run(command, capture_output=True, text=True, timeout=45)
    (out / 'programmer.log').write_text(result.stdout + result.stderr)
    if result.returncode:
        raise ValueError(f'Ошибка ST-Link; см. {out / "programmer.log"}. Автоматического reset/halt нет.')
    interpret_capture(out, elf, layout, segments, elf_hash)


def interpret_capture(out, elf, layout, segments, elf_hash):
    verification = verify_flash_capture(out, elf, segments)
    first, second = [(out / f'ram_{index}.bin').read_bytes() for index in range(2)]
    if first != second:
        raise ValueError('RAM изменилась между чтениями. Оставь датчики неподвижными и повтори; оба raw сохранены.')
    snapshot = decode_snapshot(second, layout)
    artifact = {'interpreted_at': datetime.now().astimezone().isoformat(),
                'elf_sha256': elf_hash, **verification,
                'two_ram_reads_equal': True, 'snapshot': snapshot,
                'note': 'Чтения не атомарны; совпадение не гарантирует отсутствия изменений между ними. timestamp_ms — HAL tick MCU.'}
    (out / 'snapshot.json').write_text(json.dumps(artifact, ensure_ascii=False, indent=2) + '\n')
    render(snapshot)
    print('Секции программы соответствуют ELF; два RAM-снимка совпали. Время — HAL tick MCU, uint32, мс.')
    if verification['non_section_padding_differences']:
        print('Отличия заполнения вне ELF-секций: ' + ', '.join(verification['non_section_padding_differences']))
    print(f'Сохранено: {out / "snapshot.json"}')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        print(f'Ошибка: {exc}', file=sys.stderr)
        sys.exit(1)
