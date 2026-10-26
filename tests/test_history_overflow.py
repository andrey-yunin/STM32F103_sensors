"""Host check of the production history/READ handlers; no MCU or firmware hooks.

The C function bodies and private observation type are taken from the current
source, not reimplemented. GPIO, RTOS, PRIMASK and CAN are host substitutes.
This verifies logic, not real interrupt timing or the flashed image.
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[1]
GLOBAL = PROJECT.parent / "DDS-240_readme/DDS-240_eko_system/dds240_global_config.h"


def function(source, name):
    match = re.search(r"^(?:static )?(?:bool|void) " + re.escape(name) + r"\(", source, re.M)
    if match is None:
        raise AssertionError(f"Missing production function: {name}")
    pos = source.index("{", match.end())
    depth, end = 1, pos + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end] + "\n"


class HistoryOverflowTest(unittest.TestCase):
    def test_production_handlers(self):
        cc = shutil.which("cc")
        if cc is None:
            self.skipTest("Host C compiler is required")
        source = (PROJECT / "App/src/tasks/task_sensor_controller.c").read_text()
        config = (PROJECT / "App/inc/app_config.h").read_text()
        protocol = (PROJECT / "App/inc/can_protocol.h").read_text()
        names = (
            "CAN_ERR_SENSOR_HISTORY_OVERFLOW", "CAN_ERR_INVALID_DEVICE_ID",
            "CAN_ERR_INVALID_PARAM", "CAN_CMD_SENSOR_READ_STATE",
            "CAN_SENSOR_RESOURCE_DISPENSER_DISC", "CAN_SENSOR_POSITION_START",
            "CAN_DATA_PAYLOAD_MAX", "CAN_DATA_SEQ_EOT_MASK",
        )
        defines = []
        for name in names:
            value = re.search(r"^#define\s+" + name + r"\s+(\w+)", protocol, re.M)
            self.assertIsNotNone(value, name)
            defines.append(f"#define {name} {value[1]}\n")
            if name == "CAN_ERR_SENSOR_HISTORY_OVERFLOW":
                self.assertRegex(GLOBAL.read_text(), rf"#define\s+{name}\s+{value[1]}\b")
        types = []
        for name in ("SensorExtiSample_t", "SensorCommand_t"):
            match = re.search(r"typedef struct \{[^}]*\} " + name + ";", config, re.S)
            self.assertIsNotNone(match, name)
            types.append(match[0])
        observation = source[source.index("typedef enum {"):source.index("// --- Чтение установленных входов ---")]
        bodies = "\n".join(function(source, name) for name in (
            "SensorController_ReadDispenserPair", "SensorController_EndObservation",
            "SensorController_BeginObservation", "SensorController_OnExti",
            "SensorController_SendStartData", "SensorController_HandleReadState",
        ))
        prelude = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define SENSOR_CHANNEL_DISPENSER_HORIZONTAL_1 5U
#define SENSOR_CHANNEL_DISPENSER_HORIZONTAL_2 6U
#define SENSOR_INPUT_XS5 4U
#define SENSOR_INPUT_XS6 5U
#define Opt_sens_5_Pin (1U << 4)
#define Opt_sens_6_Pin (1U << 5)
#define FLAG_SENSOR_DETECTED 1U
#define osFlagsError 0x80000000U
static void *task_sensorHandle = (void *)1;
static uint32_t primask, saved_mask, tick, installed = 0x30;
static uint8_t pair;
static unsigned nacks, data_frames, dones, fatal, notified;
static uint16_t last_error, last_command;
static uint8_t last_payload[6];
static uint32_t __get_PRIMASK(void) { return primask; }
static void __disable_irq(void) { primask = 1; }
static void __set_PRIMASK(uint32_t value) { primask = value; }
static uint32_t HAL_GetTick(void) { return tick; }
static void *osThreadGetId(void) { return task_sensorHandle; }
static uint32_t osThreadFlagsClear(uint32_t flags) { (void)flags; return 0; }
static uint32_t AppConfig_GetInstalledSensorMask(void) { return installed; }
static bool SensorInputs_ReadRawPair(unsigned a, unsigned b, uint8_t *out) {
    assert(a == SENSOR_INPUT_XS5 && b == SENSOR_INPUT_XS6);
    *out = pair; return true;
}
static bool SensorController_NotifyDetected(void) { ++notified; return true; }
static void Error_Handler(void) { assert(primask == saved_mask); ++fatal; }
static void CAN_SendNack(uint16_t cmd, uint16_t error) {
    assert(primask == saved_mask); ++nacks; last_command = cmd; last_error = error;
}
static void CAN_SendData(uint16_t cmd, uint8_t seq, const uint8_t *data, size_t len) {
    assert(primask == saved_mask && seq == 0x80 && len == 6);
    ++data_frames; last_command = cmd; memcpy(last_payload, data, len);
}
static void CAN_SendDone(uint16_t cmd, uint8_t resource) {
    assert(primask == saved_mask && resource == 0); ++dones; last_command = cmd;
}
'''
        checks = r'''
static void replies_clear(void) { nacks = data_frames = dones = fatal = 0; }
static void begin(void) {
    SensorExtiSample_t initial;
    pair = 0; ++tick;
    assert(SensorController_BeginObservation(0, &initial));
    SensorController_CompleteSearch();
}
static void changes(unsigned count) {
    for (unsigned i = 0; i < count; ++i) {
        pair ^= 1; ++tick; SensorController_OnExti(Opt_sens_5_Pin);
    }
}
static void read_state(SensorCommand_t *cmd) {
    replies_clear(); SensorController_HandleReadState(cmd);
    assert(primask == saved_mask && fatal == 0);
    assert(last_command == CAN_CMD_SENSOR_READ_STATE);
}
int main(void) {
    SensorCommand_t cmd = {.cmd_code = CAN_CMD_SENSOR_READ_STATE, .data_len = 5};
    begin(); changes(32);
    assert(sensor_observation.history_count == 32 && !sensor_observation.history_overflow);
    read_state(&cmd);
    assert(!nacks && data_frames == 1 && dones == 1);
    assert(last_payload[3] == pair && last_payload[4] == (pair == 0));
    puts("PASS: exactly32 transitions still allow fresh DATA/DONE");
    changes(1);
    assert(sensor_observation.history_overflow && sensor_observation.history_count == 32);
    SensorObservation_t before = sensor_observation;
    read_state(&cmd);
    assert(nacks == 1 && !data_frames && !dones && last_error == 0xE900);
    assert(!memcmp((const void *)&sensor_observation, &before, sizeof(before)));
    puts("PASS: 33rd transition -> NACK E900 only; history unchanged");
    read_state(&cmd);
    assert(nacks == 1 && !data_frames && !dones && sensor_observation.history_overflow);
    puts("PASS: READ does not clear the fault");
    cmd.device_id = 1; read_state(&cmd);
    assert(nacks == 1 && last_error == CAN_ERR_INVALID_DEVICE_ID && !data_frames && !dones);
    cmd.device_id = 0;
    for (unsigned i = 0; i < 5; ++i) {
        cmd.data[i] = 1; read_state(&cmd);
        assert(nacks == 1 && last_error == CAN_ERR_INVALID_PARAM && !data_frames && !dones);
        cmd.data[i] = 0;
    }
    cmd.data_len = 4; read_state(&cmd);
    assert(nacks == 1 && last_error == CAN_ERR_INVALID_PARAM);
    cmd.data_len = 5; installed = 0; read_state(&cmd);
    assert(nacks == 1 && last_error == CAN_ERR_INVALID_DEVICE_ID);
    installed = 0x30;
    puts("PASS: invalid resource/parameters/mask retain existing error priority");
    primask = saved_mask = 1;
    read_state(&cmd);
    assert(nacks == 1 && last_error == 0xE900);
    primask = saved_mask = 0;
    puts("PASS: original PRIMASK restored before CAN response");
    begin();
    assert(!sensor_observation.history_count && !sensor_observation.history_overflow);
    read_state(&cmd);
    assert(!nacks && data_frames == 1 && dones == 1);
    assert(last_payload[3] == 0 && last_payload[4] == 1);
    puts("PASS: new observation clears overflow and restores normal READ");
    for (pair = 0; pair < 4; ++pair) {
        read_state(&cmd);
        assert(!nacks && data_frames == 1 && dones == 1);
        assert(last_payload[3] == pair && last_payload[4] == (pair == 0));
    }
    puts("PASS: all four fresh GPIO states retain DATA/DONE behavior");
    return 0;
}
'''
        code = prelude + "\n".join(defines + types) + observation + bodies + checks
        with tempfile.TemporaryDirectory(prefix="sensor_history_test_") as temp:
            path = Path(temp)
            (path / "test.c").write_text(code)
            compiled = subprocess.run(
                [cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-fsanitize=undefined",
                 str(path / "test.c"), "-o", str(path / "test")], capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            result = subprocess.run([str(path / "test")], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stderr, "")
            print(result.stdout, end="")


if __name__ == "__main__":
    unittest.main()
