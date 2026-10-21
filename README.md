# DDS-240 Sensor Executor

Firmware project for the optical position and liquid-level sensor board of the
**DDS-240** analyzer ecosystem. The fully populated board supports **18 optical
sensor channels and 2 reed-switch level inputs**, with a CAN interface to the
Conductor.

## Current Status

As of **2026-10-21**, READ_STATE (0x9025) reads fresh dispenser START GPIO
and returns DATA + DONE without changing search/history. SEARCH_POSITION
(0x9024), installed-mask GET/SET and F003 persistence remain implemented.
Other resources and WORK positioning remain pending.
Full Debug rebuild: zero errors/warnings; text=34964, data=16, bss=15808.
Studio-01 confirms identity, UID, F007 and mask read within its recorded scope;
optical input acceptance remains pending. The next session resumes OPB880T51Z
connection and optical switching checks.
See the [session checkpoint](readme/checkpoint_20261021/Sensor/NEXT_SESSION_PROMPT.md)
and [verification register](readme/checkpoint_20261021/Sensor/SENSOR_VERIFICATION_REGISTER.csv).

## Hardware

| Parameter | Configuration |
|---|---|
| MCU | STM32F103C8T6 |
| System clock | 64 MHz, HSI / 2 × 16 |
| APB1 / APB2 | 32 MHz / 64 MHz |
| Optical inputs | 18 channels through 3.3 V 74HC14 Schmitt-trigger inverters |
| Level inputs | 2 direct reed-switch inputs with external 10 kΩ pull-ups |
| CAN | bxCAN, 1 Mbit/s; MCP2562 transceiver, VIO = 3.3 V |
| Indicators | Work and CAN LEDs, active HIGH, initially LOW |
| Transceiver control | STB, initially LOW for normal operation |
| Debug interface | SWD; JTAG disabled to release GPIO pins |

All sensor GPIOs use input mode with no internal pull resistor. Optical input
conditioning and reed-switch pull-ups are provided by the board circuitry.
The installed-channel mask defaults to zero; mixer uses channels 2/3, dispenser 5/6.

| Signal | MCU pins |
|---|---|
| Optical S1–S11 | PA0–PA10 |
| Optical S12 | PA15 |
| Optical S13–S18 | PB0–PB5 |
| Water / waste level | PB6 / PB7 |
| CAN RX / TX | PA11 / PA12 |
| CAN STB | PB8 |
| Work / CAN LED | PB13 / PB15 |

## RTOS Configuration

FreeRTOS uses CMSIS-RTOS v2, `heap_4`, a 10,240-byte heap and a 1 kHz tick.
HAL uses TIM4 as its time base. Tasks use dynamic allocation.

| Task | CMSIS priority | Stack, 32-bit words |
|---|---|---:|
| `task_watchdog` | Realtime (48) | 128 |
| `task_can_handle` | High (40) | 256 |
| `task_dispatcher` | Normal (24) | 256 |
| `task_sensor` | Normal (24) | 384 |

## Intended System Role

The Sensor Executor will read and normalize physical inputs and provide fresh
sensor states to the Conductor. The Motion Executor performs stepper movements;
the Conductor owns position tracking, homing, working-position maps and
calibration offsets. Executors do not communicate directly with each other.

Working motion uses a step-position map followed by sensor confirmation.
Pair-event history and limited correction are planned; initial map acquisition,
reference-point geometry and edge-to-motion capture remain open.

## Build

Tools used for the verified build:

- STM32CubeIDE 1.19.0;
- STM32CubeMX 6.15.0 and STM32Cube FW_F1 V1.8.7;
- GNU Tools for STM32 13.3.rel1.

1. IDE metadata is ignored, as in the Fluidics project. For a fresh checkout,
   generate the STM32CubeIDE project from `STM32F103_sensors.ioc` using the
   versions listed above. Import the resulting project using **File → Import →
   General → Existing Projects into Workspace** if needed.
2. Select the **Debug** configuration for `STM32F103_sensors`.
3. Build the project. Configuration is stored in
   [STM32F103_sensors.ioc](STM32F103_sensors.ioc).

Historical skeleton size (not the current build): `text=19404`, `data=16`, `bss=15344` bytes.
This build result does not establish functional or hardware acceptance.

## Documentation

- [Internal documentation index](readme/README.md)
- [Development rules](readme/WORK_RULES.md)
- [Workspace quick start](readme/QUICK_START.md)

Detailed requirements, reports, the implementation plan, session checkpoint and
hardware PDFs are maintained in the shared DDS-240 workspace documentation,
outside this repository. The internal index provides workspace-relative links;
those external documents are not included in a standalone GitHub checkout.
