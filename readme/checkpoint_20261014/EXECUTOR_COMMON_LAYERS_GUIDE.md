# DDS-240 Инструкция унификации общих слоёв Executor

Редакция 1 от 12.10.2026. Инструкция описывает перенос согласованных общих
механизмов на очередную Executor-плату: ответственность слоёв, функции-источники,
границы адаптации и проверку результата. Доменная логика — специфика платы.
Общий каркас берётся из HC, подтверждённые переносы и способы проверки —
из Thermo и Fluidics в пределах их матриц и отчётов.

## Основания и приоритет документов

[Стандарт DDS-240](DDS-240_ECOSYSTEM_STANDARD.md) задаёт обязательные контракты,
[global config](dds240_global_config.h) — канонические константы. Они имеют
приоритет над этой инструкцией и исходным кодом образцов.
[CAN Protocol](CAN_Protocol/2_Frame_Format.md) описывает кадры;
[прикладной протокол](CAN_Protocol/3_Application_Layer.md) — обмен.
[CAN-матрица](CAN_TRANSPORT_AUDIT_MATRIX.md) фиксирует требования и состояние
выравнивания. [Playbook §4.0](EXECUTOR_INDUSTRIALIZATION_PLAYBOOK.md#40-критерии-объёма-и-завершения-проверки--dds240-accept-1-07102026)
задаёт достаточное покрытие и правила зачёта результатов.

Инструкция систематизирует принятые решения и не вводит новую архитектуру,
новые команды, общий исходный модуль или обязательное копирование всего проекта.
Новое требование сначала согласуется и попадает в стандарт/матрицу.
Для конкретной платы до правки составляется её матрица расхождений.

## База реализации и границы подтверждения

| Источник | Версия и роль | Подтверждение и ограничение |
|---|---|---|
| HC | HEAD `6abc1d2706acac36d842594e6331de180c2241ea`, с рабочим main.c из зафиксированного снимка. Общий каркас transport/Dispatcher/queues и базовые safety/Flash/watchdog механизмы. | [Точка HC](Heater_Cooler/NEXT_SESSION_PROMPT.md): подтверждены отдельные блоки, полная промышленная приёмка не завершена; Release отложен. |
| Thermo | `c43368ec5509f2693caed8797d370047af0af346`. Подтверждённая адаптация общего каркаса к измерительной плате. | [Матрица](Thermo/THERMO_HC_UNIFICATION_MATRIX.md), [отчёт §33.100](Thermo/TEMP_SENSORS_EXECUTOR_REPORT.md#33100-итоговое-оформление-приёмки-и-фиксация-thermo--08102026): T01–T15 и согласованный объём испытаний ПО приняты, Release отложен. |
| Fluidics | `ac1aa2b`. Подтверждённая адаптация к исполнительным выходам и асинхронным таймерам. | [Матрица](Fluid/FLUIDICS_HC_THERMO_UNIFICATION_MATRIX.md), [реестр](Fluid/FLUIDICS_UNIFICATION_VERIFICATION.csv): U01–U11 Debug, D03/D04 CODE/BUILD; F17–F19 PASS в объёме rev2; F20/F21 PARTIAL по стенду. |

Хеши исходников HC/Thermo зафиксированы в
[исходном аудите](Fluid/FLUIDICS_UNIFICATION_AUDIT_SOURCES_20261008.json)
и подтверждены [итоговой сверкой](Fluid/test_artifacts/final_audit_20261012/audit_evidence.json).
[Манифест Fluidics](../../STM32F103_pumps_valves/readme/session_20261012.json)
связывает штатную сборку с исходниками и результатами.
При переносе сверять HEAD и рабочие изменения: одного имени проекта недостаточно.
Статус всей платы не заменяет доказательство конкретного блока.

## Ответственность слоёв

| Слой | Владелец и обязанности | Граница с доменом |
|---|---|---|
| HAL и IRQ | Настройка периферии, приём raw CAN в RX-очередь, пробуждение CAN-задачи, фиксация transport errors. | Никаких рецептов, доменных операций и протокольного DONE из ISR. |
| CAN transport | Проверка заголовка, разбор payload, RX/TX-очереди, формирование кадров и общие счётчики. | Передаёт ParsedCanCommand_t; не управляет нагрузкой и не оценивает успех физической операции. |
| Dispatcher и service | ACK после transport acceptance, общие сервисы, проверка/маршрутизация прикладных команд. | Формирует сообщение доменной очереди; конечный результат длительной операции определяет домен. |
| Конфигурация | RAM, mutex, допустимый NodeID, чтение/запись выделенной Flash-страницы. | Layout, mapping и defaults зависят от платы; общие правила ошибок сохраняются. |
| Safety и watchdog | Запрет активации перед reset, вызов безопасного состояния, контроль прогресса, терминальный fatal-путь. | Домен/драйвер определяет физическое safe-state и отмену операций. |
| Домен и драйверы | Алгоритм платы, ресурсы, состояния, измерения/таймеры, применение GPIO/PWM/шины датчиков. | Выполняет низкоуровневую команду и возвращает её результат; рецепты и системные решения принадлежат Дирижёру. |

Поток команды: CAN IRQ → can_rx_queue → CAN Handler → dispatcher_queue →
Dispatcher → service handler либо доменная очередь/задача.
Поток ответа: service/domain → CAN_Send* → can_tx_queue → CAN Handler → HAL CAN.
Обработка состояния периферии в HAL callbacks сохраняется у драйвера;
она не переносит владение протокольной транзакцией в ISR.

## CAN transport и диагностика

Основной источник — [HC task_can_handler.c](../../STM32F103_heater_cooler/App/src/tasks/task_can_handler.c):
`CAN_IsAcceptedCommand`, `CAN_ParseCommand`, `CAN_ConfigureFilterBank`,
`CAN_UpdateDirectFilter`, `CAN_QueueTxFrame`, `CAN_Diagnostics_GetSnapshot`,
`CAN_SendAck`, `CAN_SendNack`, `CAN_SendData`, `CAN_SendDone`,
`app_start_task_can_handler`. IRQ glue сверять с
[HC main.c](../../STM32F103_heater_cooler/Core/Src/main.c) и
[HC stm32f1xx_it.c](../../STM32F103_heater_cooler/Core/Src/stm32f1xx_it.c).

1. Сохранить канонический профиль: CAN 1 Мбит/с, Extended ID, DLC=8,
   AutoRetransmission и TransmitFifoPriority включены. Проверить фактический
   clock/timing платы, IRQ и GPIO трансивера; значения prescaler чужой платы
   без пересчёта не переносить. Политику bus-off не менять автоматически.
2. Два 32-bit mask bank принимают broadcast COMMAND и direct COMMAND текущего
   NodeID. Маска `(0x03FF << 19) | (1 << 2)` проверяет dst/type/IDE;
   source/RTR/priority в неё не добавляются. Настроить фильтры, запустить CAN,
   включить notifications; отказы HAL обрабатываются существующим fatal-путём.
3. До payload выполнить порядок `IDE → RTR → DLC → type → src → dst`.
   Source — Conductor; destination — текущий NodeID или broadcast.
   Невалидный transport не получает ACK/NACK. Использовать существующие
   drop counters; отдельные счётчики RTR/source не вводить самовольно.
4. Передавать в dispatcher_queue непосредственно `ParsedCanCommand_t`:
   `cmd_code`, `device_id`, `data[5]`, `data_len`. Envelope, src/dst и
   is_broadcast отсутствуют. F001 broadcast обязателен; режим F001-only
   для всех broadcast не вводится. Возможная новая политика отдельных
   broadcast-команд согласуется и проверяется в CAN Handler до очереди.
5. Обнулять целый `CanTxFrame_t` во всех четырёх helper; явно задавать
   ExtId/IDE/RTR/DLC и payload. Передавать DATA с явным sequence_info.
   Payload DATA — до 6 байт, неприменяемые байты нулевые; постановка
   в TX-очередь не является подтверждением доставки.
6. Проверять постановку в RX/Dispatcher/application/TX очереди.
   При потере фиксировать соответствующую common metric. Transport queue
   failure не переносит право ACK/NACK из Dispatcher в CAN Handler.
   При application queue-full после ACK вернуть DEVICE_BUSY и учесть overflow.
7. Сохранить ограниченное ожидание mailbox, проверку HAL TX и HAL/ESR
   диагностику. Снимок счётчиков копируется при сохранённом PRIMASK и
   восстанавливает исходное состояние IRQ, включая уже запрещённые IRQ.
8. CAN heartbeat выдаётся после события или штатного timeout ожидания;
   Resource/Parameter и другие ошибочные возвраты его не обновляют.

Полное обнуление всех четырёх helper берётся из HC: в принятом Thermo
полностью обнулён DATA wrapper, а ACK/NACK/DONE используют прежнее заполнение.
Это известная граница источника; переносить более слабый вариант не следует.
В Fluidics имя NACK helper — CAN_SendNackPublic; при работе с существующей
платой сверить объявления/вызовы и локальную матрицу, не переименовывать API
лишь ради косметики. Общий контракт ответа остаётся единым.

Проверка: статический порядок validation и полная инициализация helper;
HOST для PRIMASK и веток ожидания; CAN direct/broadcast/negative cases,
полнота DATA/DONE, F007 и отсутствие необъяснённых потерь в согласованном
профиле. Аппаратный фильтр может скрыть software branch от стенда:
не объявлять выполнение этой ветки без отдельного подтверждения.

## Dispatcher и общие сервисы

Источник — [HC task_dispatcher.c](../../STM32F103_heater_cooler/App/src/tasks/task_dispatcher.c):
`app_start_task_dispatcher`, `Dispatcher_HandleServiceCommand`,
`Dispatcher_HandleGetDeviceInfo`, `Dispatcher_HandleGetUid`,
`Dispatcher_HandleGetStatus`, `Dispatcher_IsValidNodeId`.
Порядок: receive → ACK → маршрутизация к обработчику → проверка параметров
команды → service execution либо domain queue → DATA/DONE или NACK.
Неизвестная команда получает UNKNOWN_CMD. Обработчики проверяют параметры
до изменения конфигурации, сервисного действия или постановки в доменную очередь.
Домен проверяет актуальное состояние ресурса перед физическим действием.
Ошибки параметров возвращаются по контракту конкретной команды.

| Сервис | Контракт переноса | Что зависит от платы |
|---|---|---|
| F001 | Metadata + 96-bit UID, DATA sequence 00/01/82, затем DONE. | DeviceType, версия, число каналов. |
| F002 | Проверка reboot key, PrepareReset, DONE, ограниченное окно передачи, reset. | Физическое safe-state и отмена операций. |
| F003 | Commit bool: успех DONE, отказ NACK FLASH_WRITE. | Layout и checksum конфигурации. |
| F004 | UID в двух DATA 00/81, затем DONE. | Источник UID конкретного MCU. |
| F005 | Валидация группы адресов; ACK старым адресом, RAM → direct filter → DONE новым. Сохранение отдельно F003. | Допустимая группа NodeID. |
| F006 | Проверка factory key, PrepareReset до Flash, bool результата → DONE/NACK, затем reset в принятом контракте. | Defaults и конфигурационная страница. |
| F007 | Единый снимок; metric_id + uint32 LE, независимые DATA с 80, затем DONE. | Дополнительные доменные метрики — только по принятому контракту. |

Значения кодов, keys, common NACK и common metric_id сверяются с global config.
Для доменной команды Dispatcher проверяет применимые параметры и маршрутизирует
её; вызов общих сервисов не должен ждать завершения длительной операции домена.
Не добавлять общий доменный message type взамен согласованного сообщения платы.

Проверка: F001/F004/F007 и последовательности фрагментов; negative parameters;
F005 old ACK/new DONE и восстановление адреса; F003/F006 результаты Flash;
F002/F006 с активной операцией и невозможность последующего ON/старого завершения.
Стендовый объём выбирается по влиянию правки, с зачётом применимых результатов.

## Конфигурация и Flash

Источники — [HC app_flash.c](../../STM32F103_heater_cooler/App/src/app_flash.c)
и [Thermo app_flash.c](../../STM32F103_temp_sensors/App/src/app_flash.c):
`AppConfig_Init`, `AppConfig_Commit`, `AppConfig_FactoryReset`.
[Fluidics app_flash.c](../../STM32F103_pumps_valves/App/src/app_flash.c)
показывает адаптацию к собственному CRC16 и карте 16 выходов.

После создания configMutex проверить NULL и прекратить запуск через safe fatal.
При загрузке проверить magic, checksum и группу NodeID. Некорректная запись
заменяется defaults в RAM без автоматического стирания Flash.
Commit/FactoryReset сериализуются mutex. После failed Unlock erase/program
не выполняются; Erase/Program/Lock участвуют в итоговом bool. Не сообщать
успех при failed Lock. При F006 RAM-адрес сохраняется до reset для ответа.
Старая запись после ошибки может быть утрачена: атомарность страницы не заявляется.

Структуру, CRC/checksum и mapping брать у целевой платы. Linker должен исключать
страницу конфигурации из кода: у рассмотренных STM32F103C8 это 63 KiB кода
и страница 0x0800FC00. Для другой памяти проверить адрес, размер страницы,
выравнивание и способ программирования, а не копировать эти числа.

Проверка: создание mutex/fatal, valid/invalid config, RAM defaults, корректная
группа NodeID, commit/reset/reload; отказ каждой относящейся к правке HAL-стадии
HOST или согласованной инъекцией. Отдельно фиксировать отсутствие независимого
Flash readback, если его не выполняли.

## Safety и граница домена

Источники — [HC app_safety.c](../../STM32F103_heater_cooler/App/src/app_safety.c)
`AppSafety_PrepareReset`, `AppSafety_IsResetPending`, `AppSafety_AllOff`;
[HC heater_outputs.c](../../STM32F103_heater_cooler/App/src/drivers/heater_outputs.c)
для gate перед активацией. Переносы:
[Thermo app_safety.c](../../STM32F103_temp_sensors/App/src/app_safety.c),
[Fluidics app_safety.c](../../STM32F103_pumps_valves/App/src/app_safety.c) и
[Fluidics GPIO](../../STM32F103_pumps_valves/App/src/pumps_valves_gpio.c).

PrepareReset устанавливает latch и safe-state неделимо с сохранением PRIMASK.
Latch до reset не снимается. Проверка запрета и физическая активация также
неделимы; выключение остаётся разрешённым. Драйвер сообщает домену отказ
активации. Safe-state не зависит от CAN, ожиданий RTOS и выделения памяти.

Домен обязан определить отмену queued/in-flight операции, поведение позднего
callback/completion и момент принятия terminal-результата. Невалидный ключ
F002/F006 не отменяет операцию. Валидный reset запрещает новый ON и исключает
завершение уже отменённой операции как успешной. Сервисный CAN-ответ и reset
обслуживаются отдельно от отменённой доменной операции.

Общее требование отмены переносится во все платы, конкретный механизм зависит
от ресурса. [Контроллер Fluidics](../../STM32F103_pumps_valves/App/src/tasks/task_pump_controller.c)
использует `Fluidics_SyncResetState`, operation_id и STOPPING с подтверждением
timer daemon; это пример для асинхронного таймера, не обязательная машина состояний
измерителя. В Thermo safe-state отпускает 1-Wire, у Fluidics выключает GPIO,
у HC отключает силовое управление. LOW не является универсальным safe-level.

Проверка: gate на новом ON, отмена queued/in-flight/late completion, сохранение
IRQ state, наблюдение safe-state и штатное восстановление после reset.
HOST race-модель и физическое измерение выхода записываются раздельно.

## Watchdog и аварийные обработчики

Основной supervisor — [HC task_watchdog.c](../../STM32F103_heater_cooler/App/src/tasks/task_watchdog.c),
`AppWatchdog_Heartbeat`, `AppWatchdog_AllClientsHealthy`, `app_start_task_watchdog`.
Перенос и тестовые хуки — [Thermo watchdog](../../STM32F103_temp_sensors/App/src/tasks/task_watchdog.c)
и [Fluidics watchdog](../../STM32F103_pumps_valves/App/src/tasks/task_watchdog.c).

IWDG запускается до планировщика; supervisor после начального refresh проверяет
прогресс зарегистрированных клиентов и обслуживает IWDG только в здоровой ветке.
Проверять результат ожидания supervisor по HC. При отказе — Error_Handler,
а не цикл RTOS с продолжающими работать задачами. Приоритет supervisor выше CAN,
чтобы busy-loop клиента не лишал его возможности выполнить проверку.

[Fluidics Error_Handler](../../STM32F103_pumps_valves/Core/Src/main.c) и
[fault handlers](../../STM32F103_pumps_valves/Core/Src/stm32f1xx_it.c) показывают
терминальный порядок IRQ off → safe-state → DSB/ISB → цикл без RTOS/refresh.
Если IWDG ещё не запущен, этот цикл ждёт внешнего reset.

Числа не унифицируются автоматически: HC 500 мс × 2 пропуска,
Fluidics 500 мс × 3, Thermo 1000 мс с проверкой прогресса за окно.
Число клиентов, период, idle timeout и IWDG timeout обосновываются задачами платы.
При использовании миллисекунд в RTOS проверить tick frequency либо перенести
явное преобразование в тики. Watchdog не заменяет требования к электрическому
состоянию выводов до startup и во время аппаратного reset.

Проверка: штатный idle, согласованные зависания клиентов, supervisor/fatal
safe-state, IWDG recovery. Реальный processor fault отличать от вызова handler
как функции. GDB halt/freeze не даёт штатного OFF timing; после сеанса снять
breakpoints и восстановить исходный DBGMCU_CR с readback. Инъекция возвращаемого
значения после ожидания не доказывает поведение при немедленной RTOS-ошибке.

## RTOS и сборка

Сверять [HC main.c](../../STM32F103_heater_cooler/Core/Src/main.c),
[Fluidics main.c](../../STM32F103_pumps_valves/Core/Src/main.c), локальные
app_queues.h, FreeRTOSConfig.h, .ioc, .cproject и linker script.
Каждый создаваемый RTOS-объект проверяется; отказ не должен разрешать опасную
операцию. NULL системной очереди/thread/mutex ведёт в safe fatal; недоступный
доменный ресурс может отклонять отдельную команду, как NULL таймера Fluidics.

Назначить владельца каждой очереди и общего состояния. ISR выполняет только
разрешённые неблокирующие операции; critical section не содержит ожиданий.
Размеры очередей, stacks/heap и domain priority выбираются для платы по её
нагрузке. Увеличение очереди само по себе не закрывает потерю ответов.

Cube-правки сохраняются в USER CODE. Debug builder/include/source entries
должны ссылаться на целевой проект. Release — отдельная конфигурация:
чистый Debug не означает её готовности. Перед принимаемой сборкой все флаги
инъекций выключаются; зафиксировать исходники, toolchain/flags, ELF hash,
загрузку и smoke. Отдельный тестовый проект не является обязательным слоем.

## Доменные особенности

| Плата | Остаётся в домене | Общая обязанность |
|---|---|---|
| HC | PWM/SSR/RES, ADC и пригодность feedback, физические каналы. | Единые ответы и сервисы, запрет активации при reset, аппаратный safe-state. |
| Thermo | 1-Wire/ROM map, измерение, кеш, возраст данных, частичный GET_ALL. | Единая граница transport/service, отмена операции, безопасное отпускание линии. |
| Fluidics | 13 насосов/3 клапана, RUN, START/OPEN, таймеры, completion и STOPPING. | DONE по контракту команды, исключение старого completion и ON после reset. |

Объём, калибровка, рецепты и координация устройств принадлежат Дирижёру.
Не переносить между доменами active level, числа watchdog, длительности,
кеш/ROM-логику или силовые алгоритмы лишь потому, что они есть в образце.

## Порядок унификации следующей платы

1. Зафиксировать исходное состояние: HEAD/worktree, конфигурацию сборки,
   образ, стенд и существующие результаты. Прочитать локальные правила.
2. Сверить общий протокол с global config; построить матрицу по слоям этой
   инструкции. Для строки указать требование, фактическое расхождение,
   файл/функцию источника, адаптацию и критерий проверки.
3. Отделить обязательное изменение от доменной особенности и незакрытого
   вопроса. Не переносить новый механизм без принятого требования.
4. Выполнять по одному согласованному блоку: transport/ответы, сервисы/Flash,
   safety/watchdog, RTOS/build, граница домена. После каждого проверить
   фактические файлы, объявления/вызовы и подходящую сборку/проверку.
5. Запланировать конечный профиль испытаний по DDS240-ACCEPT-1 до стенда.
   Зачесть применимые прежние результаты; новые сценарии выбирать по риску
   конкретного изменения. Не копировать весь каталог трёх плат.
6. Вернуть hooks=0, подтвердить конечный build/load/smoke, обновить реестр
   и точку остановки. Разделить CODE, BUILD и BENCH; PARTIAL/DEFERRED сохранить.

Минимальная строка реестра:

| Требование | Расхождение | Источник и версия | Адаптация | Проверка и конечный объём | Свидетельство | Статус и ограничение |
|---|---|---|---|---|---|---|
| Ссылка на стандарт/матрицу | Факт в целевом коде | Файл и функция | Конкретная особенность платы | Метод, критерий, число повторов/длительность | Исходник/hash, build, HOST или CAN/GPIO | CODE/BUILD/BENCH и PASS/FAIL/PARTIAL/NOT RUN/N/A/DEFERRED |

Унификация общих слоёв завершена, когда согласованные строки реализованы,
связность проверена, выбранная конфигурация собирается, необходимая регрессия
подтверждена и ограничения отражены явно. Полная аппаратная, метрологическая
или системная приёмка не следует автоматически из этого результата.
