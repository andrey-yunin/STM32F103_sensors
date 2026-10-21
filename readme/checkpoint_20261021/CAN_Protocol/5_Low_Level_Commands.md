# CAN Protocol: 5. Low-Level Command Set

---

This document lists the low-level commands that are sent by the Conductor to the various Executor nodes over the CAN bus. These are the primitive hardware-level operations.

All `Conductor <-> Executor` frames use strict `DLC=8`. Tables below describe the used payload bytes; unused bytes are zero-padded.

Thermo F102/F104 update agreed on 2026-10-01: the target successful response
is one DATA frame `02 80 S0 S1 S2 S3 S4 S5`, carrying the complete DS18B20
48-bit serial number. The family byte and ROM CRC are reconstructible;
the requested selector remains in transaction context and DONE. See the
[ecosystem standard §3.2.9](../DDS-240_ECOSYSTEM_STANDARD.md#329-компактный-идентификатор-ds18b20-и-привязка-к-зоне)
for the canonical contract, zone assignment requirements and migration gates.
This is not implemented yet: current Thermo/Studio still use two DATA frames
for index plus full ROM. Empty-map response and explicit format-version
selection remain open; F103/F105 mapping writes retain their existing format.

`DONE` always means that the command reached its defined postcondition. For finite commands this is physical completion; for state commands this is reaching the requested state.

Scope rule:

*   Host-level commands are not defined in this file. The Conductor translates Host API commands into one or more low-level Executor commands.
*   Internal firmware enums such as `CMD_MOVE_RELATIVE`, `CMD_SET_SPEED` or `CMD_STOP` are implementation details and are not part of the CAN contract.
*   `ACK`, `NACK`, `DATA` and `DONE` in this file always refer to the active low-level Executor command, not to Host-level commands.
*   `ACK`, `NACK` and `DONE` carry the low-level `cmd_code` in their payload. `DATA` is command-scoped through the active transaction context (`ACK cmd -> DATA... -> DONE/NACK cmd`) and its bytes `2..7` are command-defined payload.
*   A low-level Executor `DONE` completes only one atomic command for the Conductor. Host-level `DONE` is sent by the Conductor only after the whole Host recipe/job has completed.
*   Internal executor events such as timer expiry, step-counter completion or switch trigger are not protocol `DONE` events. They are local completion events that may lead the executor task to send low-level `DONE`.
*   Executor `NACK.error_code` belongs to the low-level executor namespace. Common codes are `0x0000..0x00FF`; domain codes are globally unique and use `0xE200..0xE5FF` ranges. The Conductor maps these values to Host errors before answering Host.

Executor NACK namespace:

| Range | Owner | Meaning |
| --- | --- | --- |
| `0x0000` | Common | OK / no error |
| `0x0001..0x00FF` | Common | Universal low-level causes |
| `0xE200..0xE2FF` | Motion | Motion-domain executor failures |
| `0xE300..0xE3FF` | Fluidics | Fluidics-domain executor failures |
| `0xE400..0xE4FF` | Thermo | Thermo-domain executor failures |
| `0xE500..0xE5FF` | Photometer | Photometer-domain executor failures |
| `0xE600..0xE6FF` | Scanner | Scanner-domain executor failures |
| `0xE700..0xE7FF` | LLD | Liquid-level detection domain executor failures |

## Command Groups

*   **0x01xx**: Motor Commands
*   **0x02xx**: Pump Commands
*   **0x9022 / 0x9023**: Sensor installed-channel configuration
*   **0x9024 / 0x9025**: Sensor position search / fresh state read
*   **0x06xx**: Scanner Commands
*   **0x07xx**: LLD Commands
*   ... and so on

---

### 0x0101: MOTOR_ROTATE

Rotates a specific motor by a given number of steps.

*   **Executor Target**: **Stepper Motor Control Board** (Address `0x20`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: requested steps have been generated, the motor has stopped, and the axis state has been updated.
*   **Speed Ownership**: `speed` is part of the recipe-level atomic action contract. The Conductor selects this command's requested target/max speed from recipe/action configuration or a technological motion profile.
*   **Speed Validation**: the Motion Executor validates `speed` against local axis limits. Unsafe or unsupported speed values must not start movement; the baseline response is `NACK INVALID_PARAM`.
*   **Acceleration Ownership**: acceleration is not part of this payload. Acceleration is local Motion Executor motion-profile configuration implemented by the motion planner/driver.
*   **Validation**: `steps=0` may complete immediately without STEP generation. `steps!=0` with unpacked `speed=0` is invalid.
*   **Shared Timer Resource**: if the target board maps multiple motors to the same timer base, the executor may reject a command with `MOTOR_BUSY` when another motor in the same timer group is active. For the current Motion STM32F103 baseline, motors `0..3` share `TIM1` and motors `4..7` share `TIM2`.

| Byte(s) | Parameter  | Type    | Description                                      |
|---------|------------|---------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16`| `0x0101` (MOTOR_ROTATE)                          |
| `2`     | `motor_id` | `UINT8` | The ID of the motor on the target Executor board. |
| `3-6`   | `steps`    | `INT32` | Number of steps to rotate (can be negative). Stored as Little-Endian. |
| `7`     | `speed`    | `UINT8` | Target/max speed for this atomic move, packed as `real_speed / 4` (shift right 2). Range: 0–1020, step 4. Executor unpacks: `real_speed = packed_speed << 2`. |

---

### 0x0201: PUMP_RUN_DURATION

Activates a pump for a specific duration. This is the preferred recipe-level pump primitive.

*   **Executor Target**: **Pump and Valve Control Board** (Address `0x30`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: the pump has run for `duration_ms`, has been switched off, and the operation has completed successfully.

| Byte(s) | Parameter     | Type     | Description                                      |
|---------|---------------|----------|--------------------------------------------------|
| `0-1`   | Command Code  | `UINT16` | `0x0201` (PUMP_RUN_DURATION)                     |
| `2`     | `pump_id`     | `UINT8`  | The ID of the pump on the target Executor board.  |
| `3-6`   | `duration_ms` | `UINT32` | Duration to run the pump, in milliseconds. Stored as Little-Endian. |
| `7`     | `reserved`    | `UINT8`  | Must be 0. (Padding for DLC consistency, or future use).       |

> **Migration note:** `PUMP_RUN_DURATION` replaces `PUMP_START + WAIT_MS + PUMP_STOP` as the preferred recipe primitive for dosing by time. The Conductor calculates `duration_ms` from the Host volume and calibration model, then the Fluidics Executor owns timing, switch-off and `DONE`.

---

### 0x0102: MOTOR_HOME

Initiates homing sequence for a specific motor (move towards home switch until trigger).

*   **Executor Target**: **Stepper Motor Control Board** (Address `0x20`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: home condition has been reached, the motor has stopped, and the homed/position state has been updated.

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0102` (MOTOR_HOME)                            |
| `2`     | `motor_id`   | `UINT8`  | The ID of the motor on the target Executor board. |
| `3-4`   | `speed`      | `UINT16` | Speed for homing movement. Stored as Little-Endian. |

---

### 0x0103: MOTOR_START_CONTINUOUS

Starts continuous rotation of a motor (e.g., mixer paddle). Motor runs until `MOTOR_STOP` (0x0104) is received.

*   **Executor Target**: **Stepper Motor Control Board** (Address `0x20`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: continuous motion mode has been entered and local protections are active.

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0103` (MOTOR_START_CONTINUOUS)                |
| `2`     | `motor_id`   | `UINT8`  | The ID of the motor on the target Executor board. |
| `3`     | `speed`      | `UINT8`  | Speed/power setting for continuous rotation.      |

---

### 0x0104: MOTOR_STOP

Stops a motor that is running continuously (counterpart to `MOTOR_START_CONTINUOUS`).

*   **Executor Target**: **Stepper Motor Control Board** (Address `0x20`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: motor output has stopped and the axis has left continuous/active motion state.

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0104` (MOTOR_STOP)                            |
| `2`     | `motor_id`   | `UINT8`  | The ID of the motor to stop.                     |

---

### 0x0202: PUMP_START

Starts a pump. Pump runs until `PUMP_STOP` (0x0203), safety timeout, abort or fault. This command is retained for service/manual control; recipe dosing should use `PUMP_RUN_DURATION`.

*   **Executor Target**: **Pump and Valve Control Board** (Address `0x30`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: pump output is ON and local safety timeout is armed.

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0202` (PUMP_START)                            |
| `2`     | `pump_id`    | `UINT8`  | The ID of the pump on the target Executor board.  |
| `3-6`   | `timeout_ms` | `UINT32` | Safety timeout. `0` means executor default. Stored as Little-Endian. |
| `7`     | `reserved`   | `UINT8`  | Must be 0. |

---

### 0x0203: PUMP_STOP

Stops a running pump (counterpart to `PUMP_START`).

*   **Executor Target**: **Pump and Valve Control Board** (Address `0x30`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: pump output is OFF and the safety timer for this pump is stopped.

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0203` (PUMP_STOP)                             |
| `2`     | `pump_id`    | `UINT8`  | The ID of the pump to stop.                       |

---

### 0x0401: PHOTOMETER_SCAN

Initiates a photometric scan for one wavelength channel of the cuvette already
positioned in the photometer optical path.

*   **Executor Target**: **Photometer Board** (`CAN_ADDR_PHOTOMETER_BOARD = 0x50`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter         | Type     | Description                                      |
|---------|-------------------|----------|--------------------------------------------------|
| `0-1`   | Command Code      | `UINT16` | `0x0401` (PHOTOMETER_SCAN)                       |
| `2`     | `wavelength_ch`   | `UINT8`  | Wavelength channel id `0..7`.                    |
| `3-7`   | Reserved          | `UINT8`  | Must be `0`.                                     |

This follows the DDS-240 executor convention: `COMMAND` byte 2 is the
executor-local channel/resource id. The Photometer board identity is the CAN
NodeID `0x50`; it is not repeated as `photometer_id` in the payload.

*   **Lifecycle**:

```text
Normal:        ACK -> DATA -> DONE
Warning zone:  ACK -> DATA -> DONE, DATA status reports calibration_recommended
Fault zone:    ACK -> NACK, no normal DATA/DONE
```

*   **DATA packing**:

Executor DATA payload has 6 command-defined bytes:

```text
DATA byte 0: subtype DATA = 0x02
DATA byte 1: sequence/info = 0x80 (single DATA frame, EOT)
DATA byte 2: wavelength_ch
DATA byte 3: scan_status
DATA byte 4..5: raw_adc UINT16 LE
DATA byte 6..7: reserved = 0
```

Low-level DATA does not contain Host `cuvette`. The Conductor restores Host
`cuvette` from active recipe/job context.

Host `PHOTOMETER_SCAN_SINGLE 0x6100` still accepts a `wavelength_mask`; the
Conductor expands that mask into one low-level `PHOTOMETER_SCAN` transaction per
selected wavelength channel and aggregates Host `values[8]`.

*   **DONE packing**:

```text
DONE byte 0: subtype DONE = 0x01
DONE byte 1..2: command code = 0x0401 LE
DONE byte 3: wavelength_ch
DONE byte 4..7: reserved = 0
```

---

### 0x0402: PHOTOMETER_CALIBRATE

Runs photometer calibration for one wavelength channel. The Conductor must
prepare the physical reference condition before sending this command. Host
calibration masks are expanded by the Conductor into channel-level low-level
transactions.

*   **Executor Target**: **Photometer Board** (`CAN_ADDR_PHOTOMETER_BOARD = 0x50`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter          | Type     | Description                                      |
|---------|--------------------|----------|--------------------------------------------------|
| `0-1`   | Command Code       | `UINT16` | `0x0402` (PHOTOMETER_CALIBRATE)                  |
| `2`     | `wavelength_ch`    | `UINT8`  | Wavelength channel id `0..7`.                    |
| `3`     | `calibration_type` | `UINT8`  | `0=air`, `1=water`.                              |
| `4-7`   | Reserved           | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
Success: ACK -> DONE
Failure: ACK -> NACK
```

*   **Postcondition on DONE**:

The Photometer Executor has updated RAM calibration state for the selected
wavelength channel: `gain_code`, reference raw value and validity flag.
Persistent storage is not implied by `DONE`; if persistence is required, it is
handled by the common service command `F003 FLASH_COMMIT` after the calibration
policy allows it.

*   **Conductor lock policy**:

During active `PHOTOMETER_CALIBRATE`, the Conductor must not send conflicting
domain commands to the same Photometer Executor:

```text
forbidden: PHOTOMETER_SCAN, repeated PHOTOMETER_CALIBRATE
allowed by policy: F001 GET_DEVICE_INFO, F007 GET_STATUS
```

---

### 0x0403: PHOTOMETER_GET_WAVELENGTH

Returns the configured wavelength value for one Photometer channel.

*   **Executor Target**: **Photometer Board** (`CAN_ADDR_PHOTOMETER_BOARD = 0x50`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter       | Type     | Description                                      |
|---------|-----------------|----------|--------------------------------------------------|
| `0-1`   | Command Code    | `UINT16` | `0x0403` (PHOTOMETER_GET_WAVELENGTH)             |
| `2`     | `wavelength_ch` | `UINT8`  | Wavelength channel id `0..7`.                    |
| `3-7`   | Reserved        | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
ACK -> DATA -> DONE
```

*   **DATA packing**:

```text
DATA byte 0: subtype DATA = 0x02
DATA byte 1: sequence/info = 0x80 (single DATA frame, EOT)
DATA byte 2: wavelength_ch
DATA byte 3..4: wavelength_nm UINT16 LE
DATA byte 5..7: reserved = 0
```

Host `PHOTOMETER_GET_WAVELENGTHS 0x6300` remains plural. The Conductor obtains
the full list by querying channels `0..7` and aggregating the Host response.

Canonical wavelength-channel table for current Photometer baseline:

| Channel | Wavelength |
| --- | --- |
| `0` | `340 nm` |
| `1` | `405 nm` |
| `2` | `450 nm` |
| `3` | `510 nm` |
| `4` | `546 nm` |
| `5` | `578 nm` |
| `6` | `630 nm` |
| `7` | `670 nm` |

---

### Photometer status and fault contract

`F007 GET_STATUS` remains the common executor/CAN health plane. It does not
replace the `ACK/DATA/DONE/NACK` lifecycle of the active command and must not be
expanded with Photometer driver internals.

Future Photometer runtime, calibration, ADC, MCP, SPI and light diagnostics are
planned for the read-only Engineering Diagnostics Layer:

```text
CAN_CMD_SRV_GET_DIAG_CAPS  = 0xF020
CAN_CMD_SRV_GET_DIAG_BLOCK = 0xF021
CAN_DIAG_BLOCK_PHOTOMETER_*
```

The detailed runtime states, scan/calibration statuses, ADC windows, timing
constants, RAM calibration model, domain NACK extension and future diagnostic
block roadmap are fixed in:

```text
DDS-240_readme/DDS-240_eko_system/Photometer/PHOTOMETER_EXECUTOR_IMPLEMENTATION_PLAN.md
section 6.2.2
```

Current Photometer domain NACK extension synchronized in `dds240_global_config.h`:

| NACK | Value | Host error |
| --- | ---: | --- |
| `CAN_ERR_PHOT_CALIBRATION_REQUIRED` | `0xE500` | `ERR_PHOT_CALIBRATION 0x5009` |
| `CAN_ERR_PHOT_ADC_OVER_RANGE` | `0xE501` | `ERR_PHOT_OVERFLOW 0x5007` |
| `CAN_ERR_PHOT_ADC_UNDER_RANGE` | `0xE502` | `ERR_PHOT_UNDERFLOW 0x5008` |
| `CAN_ERR_PHOT_GAIN_LIMIT` | `0xE503` | `ERR_PHOT_CALIBRATION 0x5009` |
| `CAN_ERR_PHOT_BAD_REFERENCE` | `0xE504` | `ERR_PHOT_CALIBRATION 0x5009` |
| `CAN_ERR_PHOT_LAMP_NOT_STABLE` | `0xE505` | `ERR_PHOT_LAMP_WEAK 0x5003` |
| `CAN_ERR_PHOT_ADC_ERROR` | `0xE506` | `ERR_PHOT_ADC 0x5006` |
| `CAN_ERR_PHOT_MCP_ERROR` | `0xE507` | `ERR_PHOT_GENERAL 0x5000` |
| `CAN_ERR_PHOT_SPI_ERROR` | `0xE508` | `ERR_PHOT_GENERAL 0x5000` |
| `CAN_ERR_PHOT_CALIBRATION_FAILED` | `0xE509` | `ERR_PHOT_CALIBRATION 0x5009` |
| `CAN_ERR_PHOT_UNSUPPORTED_WAVELENGTH` | `0xE50A` | `ERR_PHOT_WAVELENGTH 0x500A` |
| `CAN_ERR_PHOT_NOT_READY` | `0xE50B` | `ERR_PHOT_GENERAL 0x5000` |

---

### 0x0601: SCAN_REQUEST

Requests the scanner to start or stop barcode scanning.

*   **Executor Target**: **Scanner Board** (Address `0x60`)
*   **Payload Parameters (DLC = 8)**:
*   **DONE Postcondition**: START — scanner is actively decoding and will report results via SCAN_GET_DATA; STOP — scanner has stopped decoding and the laser is off.

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0601` (SCAN_REQUEST)                          |
| `2`     | `device_id`  | `UINT8`  | Reserved, must be `0`.                           |
| `3`     | `action`     | `UINT8`  | `0` = STOP scanning, `1` = START scanning.       |
| `4-7`   | Reserved     | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
START: ACK -> DONE
STOP:  ACK -> DONE
```

---

### 0x0602: SCAN_GET_DATA

Returns the last successfully decoded barcode data, if available.

*   **Executor Target**: **Scanner Board** (Address `0x60`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0602` (SCAN_GET_DATA)                         |
| `2`     | `device_id`  | `UINT8`  | Reserved, must be `0`.                           |
| `3-7`   | Reserved     | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
Data available:   ACK -> DATA -> DONE
No data:          ACK -> NACK(SCAN_ERR_NO_DATA)
Scanner fault:    ACK -> NACK(SCAN_ERR_HARDWARE)
```

*   **DATA packing**:

```text
DATA byte 0: subtype DATA = 0x02
DATA byte 1: sequence/info (0x80 for single frame, or sequence for multi-frame)
DATA byte 2..3: barcode_length UINT16 LE (0 = no data)
DATA byte 4..7: first 4 bytes of barcode data (zero-padded if shorter)
```

If the barcode is longer than 4 bytes, subsequent DATA frames continue with `byte 1` sequence incremented:

```text
DATA[0]: byte 1 = 0x00, bytes 4..7 = chars 0..3
DATA[1]: byte 1 = 0x01, bytes 4..7 = chars 4..7
...
DATA[n]: byte 1 = 0x80 | n, bytes 4..7 = final chars (EOT marker)
```

---

### 0x0701: LLD_GET_STATUS

Returns the current liquid-level detection status: differential frequency, baseline and controller state.

*   **Executor Target**: **LLD Board** (`CAN_ADDR_LLD_BOARD = 0x70`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0701` (LLD_GET_STATUS)                        |
| `2-7`   | Reserved     | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
Success:  ACK -> DATA -> DONE
No data:  ACK -> NACK(0xE700 LLD_ERR_NO_DATA)
HW error: ACK -> NACK(0xE701 LLD_ERR_HW_ERROR)
```

*   **DATA packing** (17 B → 3 fragmented DATA frames; aligned to `dds240_global_config.h` — returns F₁, F₂, F_diff and KА state):

```text
DATA byte 0: subtype DATA = 0x02
DATA byte 1: sequence (bit 7 = EOT marker)
DATA byte 2..5:   f1_hz       int32 LE  — channel 1 (needle, PA6/TIM3_CH1)
DATA byte 6..9:   f2_hz       int32 LE  — channel 2 (reference, PA7/TIM3_CH2)
DATA byte 10..13: f_diff_hz   int32 LE  — f2 - f1
DATA byte 14..17: baseline_hz int32 LE  — adaptive reference f_diff in air
DATA byte 18:     state       uint8 (0=IDLE, 1=ARMED, 2=TRIGGERED, 3=ERROR)
```

*   **Change note (04.08.2026)**: prior packing was 9 B (f_diff + baseline + state → 2 DATA),
    insufficient vs the documented contract. `0x0704 TOUCH_EVENT` and F007 (common-only) unchanged.

---

### 0x0702: LLD_ARM

Arms the LLD: starts frequency measurement and resets the baseline.

*   **Executor Target**: **LLD Board** (`CAN_ADDR_LLD_BOARD = 0x70`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0702` (LLD_ARM)                               |
| `2-7`   | Reserved     | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
Success:  ACK -> DONE
Busy:     ACK -> NACK(0xE702 LLD_ERR_BUSY)
```

*   **DONE Postcondition**: LLD is armed, timer is running, touch detection is active.

---

### 0x0703: LLD_DISARM

Disarms the LLD and stops monitoring.

*   **Executor Target**: **LLD Board** (`CAN_ADDR_LLD_BOARD = 0x70`)
*   **Payload Parameters (DLC = 8)**:

| Byte(s) | Parameter    | Type     | Description                                      |
|---------|-------------|----------|--------------------------------------------------|
| `0-1`   | Command Code | `UINT16` | `0x0703` (LLD_DISARM)                            |
| `2-7`   | Reserved     | `UINT8`  | Must be `0`.                                     |

*   **Lifecycle**:

```text
Success:  ACK -> DONE
```

*   **DONE Postcondition**: LLD is idle, timer is stopped.

---

### 0x0704: LLD_TOUCH_EVENT (async event)

Asynchronous event sent by the LLD to the Conductor when liquid touch is detected. The Conductor (knowing the current Z position) stops the motion, immerses to `Z_immersion` and aspirates.

*   **Executor Target**: **LLD Board** (`CAN_ADDR_LLD_BOARD = 0x70`), sent asynchronously to the Conductor
*   **Lifecycle** (async event, no preceding COMMAND):

```text
DATA -> DONE(0x0704)
```

*   **DATA packing** (single DATA frame, 5 of 6 payload bytes):

```text
DATA byte 0: subtype DATA = 0x02
DATA byte 1: sequence/info = 0x80 (single frame, EOT)
DATA byte 2..5: f_diff_hz   int32 LE — differential frequency at trigger moment
DATA byte 6:    state       uint8 (2 = LLD_STATE_TRIGGERED)
DATA byte 7:    reserved    uint8 = 0
```

*   **Correlation**: `cmd_code` is NOT in the DATA payload (ecosystem standard). The receiver binds the DATA frame to the event through the trailing `DONE(0x0704)`.
*   **Snapshot**: `f_diff_hz` is captured at the detection moment (out-parameter of `LLD_Controller_ProcessSample`).

*   **LLD domain NACK codes**:

| Code | Name | Meaning |
|------|------|---------|
| `0xE700` | `CAN_ERR_LLD_NO_DATA` | No LLD data available |
| `0xE701` | `CAN_ERR_LLD_HW_ERROR` | TIM/TLC555CDR failure |
| `0xE702` | `CAN_ERR_LLD_BUSY` | LLD already in progress |

---


## Sensor command registry — reconciled 2026-10-21

The agreed command set of 2026-10-19 is retained. The registry below is
consistent with [global config](../dds240_global_config.h), the
[Sensor requirements](../Sensor/SENSOR_EXECUTOR_REQUIREMENTS.md) and current
Sensor firmware. Byte tables and examples use hexadecimal values and
zero-based byte indices; all frames have DLC=8.

| Code | Canonical constant | Purpose | Current implementation |
| --- | --- | --- | --- |
| 0x9022 | CAN_CMD_SENSOR_GET_INSTALLED_MASK | Read installed-channel mask from RAM | CODE/BUILD |
| 0x9023 | CAN_CMD_SENSOR_SET_INSTALLED_MASK | Update installed-channel mask in RAM | CODE/BUILD |
| 0x9024 | CAN_CMD_SENSOR_SEARCH_POSITION | Prepare observation and detect a mark in one transaction | CODE/BUILD, dispenser START only |
| 0x9025 | CAN_CMD_SENSOR_READ_STATE | Read fresh GPIO state for the requested position condition | AGREED; routed, handler not implemented |

There is no separate PREPARE_SEARCH or WAIT_DETECTION command. Those
intermediate proposals, including READ_STATE at 0x9026, were superseded
before implementation; they are not aliases for the current commands.
Host API identifiers 0x9020/0x9021/0x90F0 do not define additional low-level
Sensor commands. Common services F001–F007 remain separate from this list;
F003 persists RAM configuration to Flash.

Latest recorded Debug build: PASS on 2026-10-19; BENCH NOT RUN.
The tables describe contracts; they do not imply all handlers are implemented.

### Sensor ACK, NACK and DONE byte layout

COMMAND travels from Conductor to Sensor; all responses travel back.
ACK and NACK use their own message types in the Extended CAN ID.
DATA and DONE share the DATA/DONE/LOG message type and use byte 0 as subtype.
The factory Sensor NodeID is 0x90; the Conductor NodeID is 0x10.

| Byte | ACK | NACK | DONE |
| --- | --- | --- | --- |
| 0 | Command code, low byte | Command code, low byte | 01, DONE subtype |
| 1 | Command code, high byte | Command code, high byte | Command code, low byte |
| 2 | 00 | Error code, low byte | Command code, high byte |
| 3 | 00 | Error code, high byte | Target: 00 for mask commands; resource for search/read |
| 4 | 00 | 00 | 00 |
| 5 | 00 | 00 | 00 |
| 6 | 00 | 00 | 00 |
| 7 | 00 | 00 | 00 |

ACK confirms acceptance for processing. DONE confirms the command's
postcondition. A terminal NACK replaces DONE on failure. DATA belongs to
the active command transaction; it does not contain a universal command code.
See [the ecosystem standard §2.3](../DDS-240_ECOSYSTEM_STANDARD.md#23-жизненный-цикл-транзакции).

### 0x9022: SENSOR_GET_INSTALLED_MASK

Target: Sensor optical-input/reed-switch board, NodeID family `0x90–0x9F`.
Canonical constant: `CAN_CMD_SENSOR_GET_INSTALLED_MASK` in
[global config](../dds240_global_config.h).

Returns the current RAM configuration of installed channels, without reading GPIO.
Bit `(channel - 1)` corresponds to channel 1–20 (XS1–XS20). A set bit means
installed; it does not report the electrical state or health of the sensor.
The default mask is `0x00000000`; F001 still reports a capacity of 20 channels.

| Request bytes | Value / meaning |
| --- | --- |
| 0–1 | `22 90` — command code, little-endian |
| 2–7 | Unused, send zeros |

Response: `ACK -> DATA -> DONE`. One DATA frame:

| DATA bytes | Value / meaning |
| --- | --- |
| 0 | `02` — DATA subtype |
| 1 | `80` — last fragment, index 0 |
| 2–5 | `uint32_t` installed mask, little-endian |
| 6–7 | `00 00` |

Example for installed channels 2, 3, 5, 6: mask `0x00000036`,

```text
COMMAND: 22 90 00 00 00 00 00 00
ACK:     22 90 00 00 00 00 00 00
DATA:    02 80 36 00 00 00 00 00
DONE:    01 22 90 00 00 00 00 00
```

DONE confirms the RAM mask was read and returned; it does not confirm
physical input levels or sensor health.

### 0x9023: SENSOR_SET_INSTALLED_MASK

Same target and channel mapping as GET. Canonical constant:
`CAN_CMD_SENSOR_SET_INSTALLED_MASK`.

| Request bytes | Value / meaning |
| --- | --- |
| 0–1 | `23 90` — command code, little-endian |
| 2 | Unused, send 00 |
| 3–6 | `uint32_t` installed mask, little-endian |
| 7 | Unused, send 00 |

Allowed mask: `0x00000000..0x000FFFFF`. Values outside this range receive
`ACK -> NACK CAN_ERR_INVALID_PARAM (0x0006)` without changing the mask.
Pairs 2/3 (mixer) and 5/6 (dispenser) must each be enabled or disabled
together; a mask containing only one member of a pair is also invalid.
SET is executed by the Sensor task and receives DEVICE_BUSY (0x0003)
if a search is active. An application queue overflow also returns DEVICE_BUSY.
Success: `ACK -> DONE` after updating RAM. No DATA is returned.
Persistence is a separate `F003 FLASH_COMMIT` operation; SET itself does not
write Flash. A following GET returns the updated RAM value.

Example for channels 2, 3, 5, 6:

```text
COMMAND: 23 90 00 36 00 00 00 00
ACK:     23 90 00 00 00 00 00 00
DONE:    01 23 90 00 00 00 00 00
```

DONE confirms the new RAM mask was applied; Flash persistence requires F003.

### 0x9024 / 0x9025: Sensor search and fresh state

Contract corrected 2026-10-19 to one search transaction. Dispenser START
SEARCH_POSITION is implemented (BUILD); READ_STATE is routed but currently
returns UNKNOWN_CMD. Other resources/WORK are not implemented. BENCH NOT RUN.
The command set is SEARCH_POSITION and READ_STATE; no separate WAIT command.

| Code | Canonical constant | Meaning |
| --- | --- | --- |
| 0x9024 | CAN_CMD_SENSOR_SEARCH_POSITION | Prepare inputs and detect the requested mark within one transaction |
| 0x9025 | CAN_CMD_SENSOR_READ_STATE | Read fresh GPIO state |

Both requests: bytes 0–1 code little-endian; byte 2 resource; byte 3 START(0)/WORK(1);
byte 4 position number; bytes 5–7 zero. START number is 0; WORK uses drawing
numbers: dispenser 1–8, mixer 1–2.

| Request byte | SEARCH_POSITION | READ_STATE | Meaning |
| --- | --- | --- | --- |
| 0 | 24 | 25 | Command code, low byte |
| 1 | 90 | 90 | Command code, high byte |
| 2 | resource | resource | 00 dispenser; 01 mixer; 02 reagent rotor; 03 reaction rotor |
| 3 | position_type | position_type | 00 START; 01 WORK |
| 4 | position_number | position_number | 00 for START; WORK numbering as above |
| 5 | 00 | 00 | Reserved |
| 6 | 00 | 00 | Reserved |
| 7 | 00 | 00 | Reserved |

Resource IDs and WORK numbering define the agreed addressing scheme, not
implemented recognition for every resource. Current SEARCH_POSITION accepts
only resource=00, START=00, position=00 with installed channels 5/6.
It rejects other resources with INVALID_DEVICE_ID (0x0002), invalid parameters
with INVALID_PARAM (0x0006), and an active search with DEVICE_BUSY (0x0003).
Missing dispenser pair also receives INVALID_DEVICE_ID. A rejected search
does not replace the current observation or clear its history.

Search, initially absent: ACK → DATA(00, found=0, ready) →
DATA(81, found=1, detected) → DONE.
Search, initially detected: ACK → DATA(80, found=1) → DONE.
READ: ACK → DATA(80, fresh GPIO state) → DONE.

| DATA byte | Meaning |
| --- | --- |
| 0 | 0x02 DATA |
| 1 | Sequence index from zero, bit 0x80 marks last DATA |
| 2 | Resource |
| 3 | START / WORK |
| 4 | Requested position number, not a decoded slit number |
| 5 | Pair state: bit 0 first input, bit 1 second input |
| 6 | Target condition present in the snapshot: 0 no, 1 yes |
| 7 | Zero |

Byte 5 contains both raw GPIO levels; byte 6 is the Sensor's evaluation of
the requested mark condition, not a second GPIO byte. For dispenser START,
`found = (pair_state == 0)`. Channel 5 is bit 0, channel 6 is bit 1:

| Channel 5 GPIO | Channel 6 GPIO | DATA byte 5 | DATA byte 6 |
| --- | --- | --- | --- |
| LOW | LOW | 00 | 01 |
| HIGH | LOW | 01 | 00 |
| LOW | HIGH | 02 | 00 |
| HIGH | HIGH | 03 | 00 |

For OPB880T51Z connected according to the board schematic, light through
the slit gives GPIO LOW after 74HC14. Physical polarity and wiring remain
to be verified on the bench. Sequence is a fragment index plus EOT, not
pair_state or found.

#### SEARCH_POSITION examples — dispenser START

Initially absent, example initial GPIO pair 03, later detected at 00:

```text
COMMAND: 24 90 00 00 00 00 00 00
ACK:     24 90 00 00 00 00 00 00
DATA:    02 00 00 00 00 03 00 00   ready; Conductor may start Motion
DATA:    02 81 00 00 00 00 01 00   detected; Conductor sends STOP Motion
DONE:    01 24 90 00 00 00 00 00
```

Initially detected; Conductor does not start Motion:

```text
COMMAND: 24 90 00 00 00 00 00 00
ACK:     24 90 00 00 00 00 00 00
DATA:    02 80 00 00 00 00 01 00
DONE:    01 24 90 00 00 00 00 00
```

#### READ_STATE examples — agreed contract, handler pending

Fresh GPIO pair 00 after Motion stop confirmation and Sensor search DONE:

```text
COMMAND: 25 90 00 00 00 00 00 00
ACK:     25 90 00 00 00 00 00 00
DATA:    02 80 00 00 00 00 01 00
DONE:    01 25 90 00 00 00 00 00
```

If both GPIOs are HIGH, the DATA instead is `02 80 00 00 00 03 00 00`.
The same successful DONE follows: found=0 means the mark condition is absent
now, not a read failure or cancellation of the earlier detection.
DONE confirms that fresh GPIO state was read and returned; it does not
confirm the needle's calibrated working position.

Current firmware response, before the READ_STATE handler is implemented:

```text
COMMAND: 25 90 00 00 00 00 00 00
ACK:     25 90 00 00 00 00 00 00
NACK:    25 90 01 00 00 00 00 00   UNKNOWN_CMD (0001)
```

Conductor starts Motion on the initial ready DATA and immediately sends STOP
on detection DATA, without waiting for DONE. It must process each DATA upon
arrival. With initial detection it does not start Motion. Sensor DONE confirms
search completion and release of BUSY. No separate WAIT or normal completion
command is needed; all search DATA belong to the same active transaction.

Initial state is read from GPIO; detection uses the saved trigger snapshot.
READ follows Motion stop confirmation and Sensor DONE; it reads GPIO directly,
without restarting search or clearing history. DONE remains
01 code_lo code_hi resource 00 00 00 00.
Search DONE releases BUSY, but registration of post-detection transitions
continues. READ_STATE does not end observation or consume detection/history.
Cancellation, failure to detect, the end of history recording, TX failure
handling and response ordering across tasks remain open. Behavior of a
READ_STATE request during an active search is not specified by the agreed
normal sequence and must be settled before treating that use as supported.
