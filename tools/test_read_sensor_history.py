"""Offline tests; no ST-Link connection or CAN access."""
import contextlib
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import read_sensor_history as reader


class HistoryReaderTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.elf = reader.PROJECT / 'Debug/STM32F103_sensors.elf'
        cls.layout = reader.elf_layout(cls.elf, reader.find_tool('arm-none-eabi-gdb'))
        cls.segments = reader.flash_segments(cls.elf)

    def ram(self):
        start, size = reader.memory_range(self.layout)
        raw = bytearray(size)
        base = self.layout['address'] - start
        for name, value in [('state', 2), ('initial_valid', 1), ('latest_valid', 1),
                            ('history_count', 2)]:
            field = self.layout['fields'][name]
            raw[base + field['offset']:base + field['offset'] + field['size']] = value.to_bytes(field['size'], 'little')
        for name, time, state in [('initial', 100, 0), ('latest', 140, 3),
                                   ('history', 120, 1)]:
            offset = base + self.layout['fields'][name]['offset']
            struct.pack_into('<IBBB', raw, offset, time, 5, 6, state)
        offset = base + self.layout['fields']['history']['offset'] + self.layout['sample_size']
        struct.pack_into('<IBBB', raw, offset, 140, 5, 6, 3)
        return raw

    def test_actual_elf_layout_and_segment_bounds(self):
        self.assertEqual(self.layout['capacity'], 32)
        self.assertTrue(all(0x08000000 <= addr < addr + len(data) <= 0x08020000
                            for addr, data in self.segments))

    def test_decodes_mcu_times_and_only_valid_history(self):
        snapshot = reader.decode_snapshot(self.ram(), self.layout)
        self.assertEqual(snapshot['initial']['timestamp_ms'], 100)
        self.assertEqual([(s['pair_state'], s['timestamp_ms']) for s in snapshot['history']],
                         [(1, 120), (3, 140)])
        self.assertFalse(snapshot['busy'])

    def test_stale_invalid_initial_and_unused_history_ignored(self):
        raw = self.ram()
        base = self.layout['address'] - reader.memory_range(self.layout)[0]
        raw[base + self.layout['fields']['initial_valid']['offset']] = 0
        initial = base + self.layout['fields']['initial']['offset']
        raw[initial:initial + self.layout['sample_size']] = b'\xff' * self.layout['sample_size']
        self.assertIsNone(reader.decode_snapshot(raw, self.layout)['initial'])

    def test_invalid_count_bool_and_truncated_reads_rejected(self):
        base = self.layout['address'] - reader.memory_range(self.layout)[0]
        for key, value in [('history_count', 33), ('initial_valid', 2)]:
            raw = self.ram()
            raw[base + self.layout['fields'][key]['offset']] = value
            with self.assertRaises(ValueError):
                reader.decode_snapshot(raw, self.layout)
        with self.assertRaises(ValueError):
            reader.decode_snapshot(self.ram()[:-1], self.layout)

    def run_fake_probe(self, directory, *, mismatch=False, moving=False):
        def fake_run(command, **kwargs):
            self.assertEqual(command[1:5], ['-c', 'port=SWD', 'mode=HOTPLUG', 'freq=1000'])
            uploads = command[5:]
            self.assertEqual(len(uploads) % 4, 0)
            for i in range(0, len(uploads), 4):
                flag, address, size, filename = uploads[i:i + 4]
                self.assertEqual(flag, '-u')
                target = Path(filename)
                if target.name.startswith('flash_'):
                    index = int(target.stem.split('_')[1])
                    content = self.segments[index][1]
                    if mismatch:
                        content = bytes([content[0] ^ 1]) + content[1:]
                else:
                    content = self.ram()
                    if moving and target.name == 'ram_1.bin':
                        content[0] ^= 1
                self.assertEqual(len(content), int(size))
                target.write_bytes(content)
            return type('Result', (), {'returncode': 0, 'stdout': 'offline fake probe', 'stderr': ''})()

        with patch.object(reader, 'elf_layout', return_value=self.layout), \
             patch.object(reader, 'find_tool', side_effect=lambda name, override=None: name), \
             patch.object(reader.subprocess, 'run', side_effect=fake_run), \
             patch('sys.argv', ['reader', '--elf', str(self.elf), '--out', str(directory)]), \
             contextlib.redirect_stdout(io.StringIO()):
            reader.main()

    def test_success_saves_raw_and_reports_verified_snapshot(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / 'read'
            self.run_fake_probe(out)
            result = json.loads((out / 'snapshot.json').read_text())
            self.assertTrue(result['flash_matches_elf'])
            self.assertTrue(result['two_ram_reads_equal'])
            self.assertEqual(result['snapshot']['history_count'], 2)

    def test_wrong_loaded_image_never_interpreted(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / 'read'
            with patch.object(reader, 'decode_snapshot') as decode:
                with self.assertRaisesRegex(ValueError, 'не совпада'):
                    self.run_fake_probe(out, mismatch=True)
                decode.assert_not_called()
            self.assertFalse((out / 'snapshot.json').exists())
            self.assertTrue((out / 'ram_0.bin').exists())

    def test_non_section_gap_accepted_but_reported(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            actual = [bytearray(data) for _, data in self.segments]
            # The current ELF has a 4-byte alignment gap after .isr_vector.
            gap = 0x0800010c
            self.assertFalse(any(addr <= gap < addr + len(data)
                                 for addr, data in reader.flash_sections(self.elf)))
            actual[0][gap - self.segments[0][0]] ^= 0xff
            for index, data in enumerate(actual):
                (out / f'flash_{index}.bin').write_bytes(data)
            result = reader.verify_flash_capture(out, self.elf, self.segments)
            self.assertTrue(result['flash_sections_match_elf'])
            self.assertFalse(result['flash_matches_elf'])
            self.assertEqual(result['non_section_padding_differences'], [hex(gap)])

    def test_data_initializers_remain_strictly_verified(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            for index, (_, data) in enumerate(self.segments):
                actual = bytearray(data)
                if index == 1:
                    actual[0] ^= 1
                (out / f'flash_{index}.bin').write_bytes(actual)
            with self.assertRaisesRegex(ValueError, 'не совпада'):
                reader.verify_flash_capture(out, self.elf, self.segments)

    def test_changing_ram_never_interpreted(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / 'read'
            with patch.object(reader, 'decode_snapshot') as decode:
                with self.assertRaisesRegex(ValueError, 'изменилась'):
                    self.run_fake_probe(out, moving=True)
                decode.assert_not_called()
            self.assertFalse((out / 'snapshot.json').exists())
            self.assertTrue((out / 'ram_1.bin').exists())


if __name__ == '__main__':
    unittest.main()
