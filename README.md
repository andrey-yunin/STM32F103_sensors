# DDS-240 Sensor Executor

Firmware project for the optical position and liquid-level sensor board of the
**DDS-240** analyzer ecosystem. The fully populated board supports **18 optical
sensor channels and 2 reed-switch level inputs**, with a CAN interface to the
Conductor.

## Current Status

As of **2026-10-26**, dispenser START SEARCH_POSITION (0x9024), READ_STATE
(0x9025), installed-mask GET/SET and F003 persistence are implemented.
READ returns domain NACK **0xE900** on observation-history overflow;
otherwise it returns fresh DATA + DONE. Fault persistence and recovery by a
new SEARCH were verified on the board. Other resources and WORK remain pending.

Full Debug rebuild: zero errors/warnings; text=35028, data=16, bss=15808.
Program sections read from the MCU match the local ELF. NodeID 0x90 and mask
0x30 were restored after RAM/Flash configuration tests. Full acceptance remains
incomplete; completed checks and remaining criteria are listed separately.

The next session on **2026-10-27** resumes **R01**: EXTI can still record after
PrepareReset before the Sensor task wakes. The proposed reset-pending guard
passes a host check but **has not been applied to firmware**.
Use the existing [quick start](readme/QUICK_START.md) and linked shared test plan,
report and register. The [2026-10-21 checkpoint](readme/checkpoint_20261021/Sensor/NEXT_SESSION_PROMPT.md)
is historical and does not describe the current image.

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

## 2026-11-13 — CAN transport: bus-off recovery and RX overrun accounting

Ecosystem rollout of the LLD reference implementation (DDS-240_ECOSYSTEM_STANDARD 2.6):

- `app_config.h`: `FLAG_CAN_BUSOFF 0x04`.
- `task_can_handler.c`: `CAN_RecoverFromBusOff()` — 100 ms settle, restart limit 3 per 10 s, `HAL_CAN_Stop` → bank0/bank1 restore → `HAL_CAN_Start` → notifications re-armed; queues preserved. The bus-off flag is handled before RX/TX.
- `stm32f1xx_it.c`: `HAL_CAN_ErrorCallback` signals the task on `HAL_CAN_ERROR_BOF`, accounts `HAL_CAN_ERROR_RX_FOV0` into `rx_queue_overflow`, and clears `hcan->ErrorCode` (HAL clears it only in Init/Start, so latched error bits would otherwise re-trigger on every later interrupt).
- Same pass: unified `CAN_ConfigureFilterBank(bank, destination, msg_type)` signature.

Debug build PASS: text 35428 / data 16 / bss 15816, 0 warnings. BENCH NOT RUN (bus-off injection, overrun flood).

## 2026-11-13 — Watchdog aligned to the shared profile (WD-01)

- `task_watchdog.h`: supervisor period 500 → **1000 ms**, `APP_WATCHDOG_MAX_MISSED_CHECKS` removed;
  idle timeout stays 500 ms.
- `task_watchdog.c`: `AppWatchdog_AllClientsHealthy(previous, missed)` replaced by
  `AppWatchdog_AllClientsProgressed(previous)` — every client must advance in every period,
  `missed[]` removed; on loss of progress `Error_Handler()` runs the terminal path.
- Supervisor priority was already `osPriorityRealtime` (48), above CAN (40).

Debug build PASS: text 35380 / data 16 / bss 15816, 0 warnings. BENCH NOT RUN (watchdog progress loss).

## 2026-11-13 — Reset cause capture (LU-04.4, scope A)

`RCC->CSR` is captured at boot into `volatile uint32_t g_app_reset_csr` (USER CODE PV) and the sticky reset flags are cleared before `HAL_Init()`, matching the Heater/Cooler pattern. The value is available to the debugger only; exporting it over CAN is backlog. Build PASS: text 35412 / data 16 / bss 15824, 0 warnings.

## 2026-11-16 — Safe-state hook added

- `AppSafety_AllOff()` added to `App/inc/app_safety.h` / `App/src/app_safety.c`:
  disables `EXTI4_IRQn` and `EXTI9_5_IRQn`, so the sensor domain stops initiating
  event processing.
- Indicator LEDs are deliberately left alone: they are a diagnostic output, not a
  load (standard §2.5.1.0). `STB` stays active, keeping the CAN transceiver alive.
- Called from `AppSafety_PrepareReset()`, `Error_Handler()` and all four fault
  handlers, matching the other executors.
- Debug: 0 errors, 0 warnings; `text=35604 / data=16 / bss=15824`.
  Firmware not flashed; BENCH NOT RUN.

## 2026-11-16 — Семейный диапазон NodeID в F005

Адресация приведена к канону `dds240_global_config.h`: границы семейства `0x90..0x9F` заданы в
`App/inc/app_config.h` как `CAN_NODE_ID / CAN_NODE_ID_MIN / CAN_NODE_ID_MAX`; макросы
`CAN_DYNAMIC_NODE_ID_MIN/MAX` удалены из `can_protocol.h`; валидация F005 и
`AppConfig_IsValidNodeId` сравнивают только с семейными границами вместо общей формы
«0x02..0x7F, кроме 0x10», которая расходилась с фактическим разбиением адресов.

Debug-сборка PASS: text 35604 / data 16 / bss 15824, 0 ошибок, 0 предупреждений.
Прошивка не выполнялась, BENCH NOT RUN.
