# DDS-240 ECOSYSTEM STANDARD (Advanced Level)
**Версия:** 1.9 (21 августа 2026)
**Статус:** Обязателен для всех Executor-устройств на базе STM32. CAN transport reference target: `STM32F103_heater_cooler`.

**Критерии проверки и приёмки, редакция DDS240-ACCEPT-1 от 07.10.2026:**
[Industrialization Playbook §4.0](EXECUTOR_INDUSTRIALIZATION_PLAYBOOK.md#40-критерии-объёма-и-завершения-проверки--dds240-accept-1-07102026)
и §8 задают выбор объёма, зачёт прежних результатов, регрессию, работу
с отклонениями и условие завершения. [Внешние источники](external_references/2026-10-07/sources.json)
сохранены с датами и хешами. Критерии применяются к конкретному уровню
ПО платы/оборудования/анализатора; внешние нормы не становятся автоматически
юридическими требованиями DDS-240. Технические CAN/domain-контракты этого
стандарта и `dds240_global_config.h` данным уточнением не меняются.


## 1. Архитектурный фундамент
Все устройства должны строиться на базе FreeRTOS (CMSIS_V2) с четким разделением ответственности между задачами.

### 1.0. Глобальный конфиг экосистемы
Канонический набор общих констант DDS-240 вынесен в файл `dds240_global_config.h`.

Практический порядок доведения новых STM32 Executor-плат описан в `EXECUTOR_INDUSTRIALIZATION_PLAYBOOK.md`. Этот playbook является рабочей инструкцией для инженера или AI-ассистента, когда контекст предыдущих сессий недоступен.

Этот файл является источником для новых плат и Дирижера по следующим группам:

*   CAN bitrate, strict executor DLC, 29-bit Extended ID, NodeID и DeviceType.
*   Message type, response subtype, service command `0xF001..0xF007`.
*   Общие `GET_STATUS` metric_id и базовые NACK-коды.
*   Требования `ACK without DONE`, TX FIFO ordering, IWDG supervisor, safe-state и RTOS resource checks.

Локальные `can_protocol.h` конкретной платы могут сохранять доменные алиасы, но новые общие значения должны сначала добавляться в `dds240_global_config.h`, а затем синхронизироваться в доменные заголовки.

#### 1.0.1. Правила работы с `dds240_global_config.h`

`dds240_global_config.h` является reference config экосистемы, а не требованием немедленно подключить его во все существующие прошивки.

Правила применения:

*   **Текущие стабильные исполнители не переписываются автоматически.** Если локальный `can_protocol.h` уже проверен на железе, он может оставаться локальным до планового этапа интеграции.
*   **Новые платы и Дирижер сверяются с global config первыми.** При разработке Motion, Thermo, Fluidics v2 или Conductor packer/parser значения NodeID, DeviceType, service-команд, NACK-кодов, DLC policy и `GET_STATUS` берутся из `dds240_global_config.h`.
*   **Общие изменения сначала в global config.** Новая service-команда, общая метрика `GET_STATUS`, общий NACK-код, изменение CAN policy, watchdog/safe-state policy или recovery rule сначала добавляются в `dds240_global_config.h`, затем переносятся в локальные реализации.
*   **Доменные команды могут оставаться локальными.** Команды конкретного исполнителя (`Fluidics 0x020x`, `Motion 0x010x`, `Thermo 0x901x`) допускается хранить в локальном протоколе, если они не являются общим контрактом всей экосистемы.
*   **Противоречия запрещены.** Локальный протокол платы не должен расходиться с global config по CAN ID layout, strict DLC, NodeID, DeviceType, service `0xF001..0xF007`, Magic Keys, common NACK registry и common `GET_STATUS` metric_id.
*   **Интеграция выполняется поэтапно.** Для каждой платы сначала проводится diff-аудит локального протокола против `dds240_global_config.h`, затем перенос значений, сборка, CAN-регрессия и запись результата в отчет.

Практический порядок для будущих работ:

1. Открыть `dds240_global_config.h`.
2. Сверить локальный `can_protocol.h` или Conductor packer/parser по общим блокам.
3. Перенести только общие значения, не затрагивая проверенную доменную логику без необходимости.
4. Собрать проект и пройти базовый CAN smoke-test: `GET_DEVICE_INFO`, `GET_UID`, strict DLC, foreign address и ACK/DATA/DONE ordering.
5. После базового smoke-test пройти диагностический CAN-набор: `GET_STATUS`, NACK matrix, broadcast, CAN fault counters и очереди.
6. Зафиксировать результат в интеграционном отчете конкретного исполнителя.


#### 1.0.2. Роли образцовых Executor-проектов DDS-240

С 20.08.2026 проекты разделяются по роли. Единственным целевым эталоном
транспортного CAN-уровня является `STM32F103_heater_cooler`. Он сначала
доводится до Advanced-профиля и проходит стендовую приёмку; до этого он имеет
статус **target reference**, а не завершённого эталона. Остальные проекты дают
проверенные доменные или инфраструктурные блоки и не отменяют обязательный
аудит по сводной матрице `CAN_TRANSPORT_AUDIT_MATRIX.md`.

| Роль | Проект | Что переносится |
| --- | --- | --- |
| CAN transport target reference | `STM32F103_heater_cooler` | Итоговая модель transport, diagnostics, queues, callbacks, fragmentation и watchdog для всех Executor. |
| Motion domain source | `STM32F103_step_motors_refactored` | STEP/DIR/EN, motion safety, task/watchdog wiring и проверенные CAN bench-сценарии. |
| Fluidics domain/source blocks | `STM32F103_pumps_valves` | Насосы, клапаны, силовой safe-state и двухбанковый filter pattern; CAN-дефекты не копируются. |
| Measurement/source blocks | `STM32F103_temp_sensors`, `STM32F103_photometer` | Measurement domain, diagnostics snapshot, service/data patterns и watchdog; общий CAN-профиль сверяется с Heater reference. |
| Transport/source blocks | `STM32F103_lld` | Runtime filter update, fragmented DATA и CAN bench cases; реализация сверяется с Heater reference. |

`STM32F103_step_motors` без суффикса `refactored` считается legacy/archive и
не входит в план выравнивания.

Доменная логика Thermo (`1-Wire`, DS18B20, temperature mapping, отсутствие Host-level `TEMP_DATA.status`) не является универсальным требованием для actuator-плат. Для моторов и насосов сохраняются собственные reference-проекты.

#### 1.0.3. Единый стиль общих уровней (зафиксировано 21.08.2026)

Практический перенос по слоям описан в
[инструкции единых слоёв Executor](EXECUTOR_COMMON_LAYERS_GUIDE.md)
(редакция 12.10.2026): функции-источники HC/Thermo/Fluidics, границы домена,
адаптация и проверка. Требования задаются настоящим стандартом и global config;
[CAN-матрица](CAN_TRANSPORT_AUDIT_MATRIX.md) хранит состояние выравнивания,
локальные матрицы — результаты конкретной платы. Инструкция не повышает
статусы приёмки исходных проектов и не вводит альтернативную общую архитектуру.

Общие уровни Executor-прошивки реализуются по одной канонической модели. Нельзя
выбирать структуру Dispatcher, queue flow, имена общих структур или API путем
механического копирования одного из существующих проектов.

К общим уровням относятся:

* transport metadata и `ParsedCanCommand_t`;
* `task_can_handler` и `task_dispatcher`;
* общий жизненный цикл `ACK -> DATA... -> DONE/NACK`;
* service-команды `F001..F007` и common NACK registry;
* queue ownership, application overflow и diagnostics snapshot;
* watchdog heartbeat, error handling и safe-state boundary.

> История решения 21.08.2026: предлагалось передавать в Dispatcher отдельный
> внутренний envelope с `is_broadcast`, не расширяя `ParsedCanCommand_t`
> адресами CAN. Предложение отменено 24.08.2026; общее требование
> синхронизировано с принятым решением 07.09.2026.

`dispatcher_queue` передаёт непосредственно `ParsedCanCommand_t` с полями
`cmd_code`, `device_id`, `data[5]`, `data_len`. Структура содержит только
разобранный payload; `src_addr`, `dst_addr`, `is_broadcast` и отдельный
`CanCommandEnvelope_t` не добавляются. Поле `device_id` сохраняет своё имя.
Происхождение команды Host Direct Operation или recipe Executor не передаётся.

Direct/broadcast проверяются аппаратным двухбанковым фильтром и программной
перевалидацией в CAN Handler. Если потребуется ограничить отдельные
broadcast-команды, прикладная проверка выполняется в CAN Handler по raw CAN
header до постановки команды в `dispatcher_queue`. Для неё не создаются
новая очередь или envelope; конкретные ограничения требуют отдельного
согласования и этим уточнением не вводятся.

Единый канонический порядок Dispatcher:

```text
receive from dispatcher_queue
-> send ACK
-> route common service or domain command
-> return DATA/DONE or NACK
```

Transport-проверки завершены до Dispatcher; проверка прикладных параметров
выполняется в service/domain обработчиках после ACK.

`STM32F103_heater_cooler` является проектом, в котором эта общая Advanced-модель
сначала формируется и принимается. `STM32F103_lld`, Pumps, Photometer, Thermo и
Motion предоставляют только проверенные функциональные source blocks. Их
структура Dispatcher не является альтернативным общим стилем и не переносится
целиком.

Дополнительная функция, проверка или изменение общего API допускается только
после фиксации требования в стандарте или `CAN_TRANSPORT_AUDIT_MATRIX.md`, с
последующей синхронной реализацией в Heater и активных Executor-проектах.

### 1.1. Обязательные задачи (Tasks)
1.  **Transport Task (`task_can_handler`)**: Приоритет `High`. Только прием/передача сырых фреймов.
2.  **Dispatcher Task (`task_dispatcher`)**: Приоритет `Normal`. Прикладная логика, транзакции, сервисный слой.
3.  **Application Task(s)**: Приоритет `Realtime` (движение) или `BelowNormal` (мониторинг). Прямое взаимодействие с железом.

### 1.2. Межзадачное взаимодействие (IPC)
*   **Очереди (`osMessageQueue`)**: Категорически запрещено использование глобальных переменных для передачи команд. Только очереди с фиксированным размером структур.
*   **Флаги (`osThreadFlags`)**: Использование для Event-driven уведомлений (например, `FLAG_CAN_RX`).
*   **Инкапсуляция**: Глобальные данные (Shadow RAM Config) должны быть скрыты внутри модулей (`static`) и доступны только через Thread-safe API (Mutex-protected).

### 1.3. RTOS Resource Provisioning
Каждый Executor обязан явно проверять создание критических RTOS-объектов по текущему проверенному pattern Motion/Fluidics/Thermo. Молчаливый отказ `osThreadNew`, `osMessageQueueNew`, `osTimerNew` или аналогичного API для критического startup-path запрещен.

Обязательные правила:

*   После создания критических очередей и задач проверяется `NULL`/ошибка возврата.
*   Если домен использует safety timer или другой RTOS timer, проверяется создание и запуск таймера до включения ресурса.
*   Если не создана критическая задача или очередь, Executor переводит выходы в safe state и входит в `Error_Handler()` до приема команд.
*   Если не создан или не запускается доменный safety timer, исполнитель не включает нагрузку и завершает команду прикладным отказом (`NACK`, например `DEVICE_BUSY`), без `DONE`.
*   `configTOTAL_HEAP_SIZE` должен рассчитываться под фактическое количество задач, очередей, timer task, software timers и диагностических сервисов. CubeMX default не считается промышленной настройкой.
*   После добавления диагностических сервисов, очередей или software timers требуется повторная проверка старта задач и регрессия `ACK/DONE` на доменных командах.

Проверенный исторический ориентир для STM32F103 Fluidics был `configTOTAL_HEAP_SIZE = 8192` при трех задачах приложения, CAN/Dispatcher/Fluidics очередях, timer task и 16 one-shot software timers. Текущий Fluidics baseline 05.05.2026 после IWDG/watchdog-task и finite `PUMP_RUN_DURATION` использует `configTOTAL_HEAP_SIZE = 10240`. Для Motion, Thermo и будущих плат значение рассчитывается отдельно, но правило проверки RTOS-объектов обязательно такое же.

Перспективное усиление: после отдельного решения экосистемы этот baseline может быть расширен до обязательной проверки `osMutexNew()` и `osSemaphoreNew()` во всех платах. До такой миграции отсутствие явной проверки mutex/semaphore в уже проверенных Motion/Fluidics/Thermo не считается расхождением с текущим образцом; новые проверки mutex/semaphore добавляются как hardening только согласованным блоком.

---

## 2. Стандарт CAN-связи (Транспорт)

### 2.1. Физический уровень
*   **Bitrate**: 1 Mbit/s.
*   **Executor DLC Policy**: Strict DLC=8 for `Conductor -> Executor` and `Executor -> Conductor` CAN frames. Unused bytes are padded with `0x00`.
*   **Host Boundary**: This executor policy does not change `Host -> Conductor` / `User_Commands`, where command-specific dynamic DLC remains allowed.
*   **ID Format**: 29-bit Extended ID.
*   **Addressing**: Для service provisioning динамический `NodeID` выбирается из диапазона `0x02..0x7F`, кроме `0x10`, зарезервированного за Дирижером. Продуктовые адреса по умолчанию могут находиться вне этого диапазона; например, Heater/Cooler использует `0x80`. Такой адрес должен быть известен Дирижеру и сервисному сканеру как заводской адрес платы.
*   **Reference Timing**: STM32F103 executor profile verified at APB1=32 MHz, Prescaler=2, BS1=11TQ, BS2=4TQ, SJW=1TQ, sample point 75%.
*   **Reference HAL Profile**: STM32 bxCAN Executor profile uses `CAN_MODE_NORMAL`, `TimeTriggeredMode=DISABLE`, `AutoBusOff=DISABLE`, `AutoWakeUp=DISABLE`, `AutoRetransmission=ENABLE`, `ReceiveFifoLocked=DISABLE`, `TransmitFifoPriority=ENABLE`.

### 2.2. Фильтрация и надежность
*   **Broadcast**: Транспортный CAN-уровень ОБЯЗАН принимать все валидные `COMMAND`-кадры с `DstAddr = 0x00` и передавать их в Диспетчер. Транспорт не анализирует `cmd_code` из payload и не вводит правило `F001-only`. `F001 GET_DEVICE_INFO` гарантированно поддерживает broadcast discovery; ограничения для отдельных service/domain-команд являются прикладной политикой и проверяются в Диспетчере или доменном обработчике.
*   **Mailbox Guard**: Перед вызовом `HAL_CAN_AddTxMessage` обязательна проверка наличия свободных ящиков (`HAL_CAN_GetTxMailboxesFreeLevel`) с таймаутом ожидания до 10мс.
*   **TX FIFO Ordering**: Для STM32 bxCAN Executor-узлов обязательна настройка `TransmitFifoPriority = ENABLE`. Многокадровые ответы должны сохранять порядок постановки `DATA...DONE`; `DONE` является терминальным кадром ответа и не должен обгонять последние DATA-кадры.
*   **Transport Envelope Drop**: Кадры с невалидной транспортной оболочкой игнорируются без `ACK/NACK`. К таким кадрам относятся: не Extended ID, чужой `DstAddr`, неверный `Message Type`, `DLC != 8` для executor-уровня. `src_addr` и `RTR` не являются отдельными общими drop-счетчиками transport contract; авторизация источника и допустимость типа кадра задаются соответствующим прикладным/драйверным профилем.
*   **Hardware CAN Filter Configuration**: Каждый STM32 Executor обязан настраивать аппаратный CAN-фильтр (bxCAN 32-bit ID mask mode) на приём только COMMAND-фреймов (msg_type=0), адресованных данному узлу или broadcast. Для этого используются два filter bank:
    *   **Bank 0**: broadcast COMMAND — `dst=CAN_ADDR_BROADCAST(0x00)`, `msg_type=CAN_MSG_TYPE_COMMAND`
    *   **Bank 1**: direct COMMAND — `dst=<собственный NodeID>`, `msg_type=CAN_MSG_TYPE_COMMAND`
    *   Маска: `(0x03FF << 19) | (1 << 2)` — проверяются поля dst (8 бит), msg_type (2 бита) и IDE=1 (extended frame)
    *   priority, src_addr, RTR — don't care для аппаратного фильтра; программная проверка не должна добавлять новые обязательные общие drop-счетчики без изменения этого стандарта
    *   Всё остальное (ACK/DATA/DONE других узлов, COMMAND к чужим адресам) отсекается аппаратно; CPU не получает прерывание, диагностические счётчики `DROP_WRONG_DST`/`DROP_WRONG_TYPE` не растут
    *   Реализация: `reg = (EXID << 3) | (IDE << 2)`, где `IDE=1` для extended, EXID строится через `CAN_BUILD_ID(0, 0, dst, 0)`
    *   Конфигурация `AutoRetransmission = ENABLE` обязательна для всех Executor-плат, чтобы потеря арбитража при одновременной передаче нескольких устройств не приводила к безвозвратной потере фрейма
*   **Conductor ACK Timeout**: Дирижер обязан трактовать отсутствие `ACK` в заданное окно как transport/protocol timeout и применять retry/fault policy.

#### Двухблочная система фильтрации (обязательная для всех Executor)

Принята 17.08.2026 и уточнена 20.08.2026. Все Executor-платы обязаны
реализовывать **двухблочную систему фильтрации** (defense in depth): аппаратный
фильтр + программная перевалидация transport envelope в `task_can_handler`.
Целевой эталон итоговой реализации — `STM32F103_heater_cooler`; для его
доведения используются проверенные фрагменты из `STM32F103_pumps_valves` и
`STM32F103_lld`. Код этих источников не считается готовым стандартом: известные
расхождения фиксируются в `CAN_TRANSPORT_AUDIT_MATRIX.md`. Один блок без
другого не является полным выполнением канона.

**Блок 1 — аппаратный (bxCAN 32-bit ID mask mode):**
-   Банк 0: broadcast COMMAND (`dst=0x00`, `msg_type=COMMAND`).
-   Банк 1: direct COMMAND (`dst=<рантайм-адрес>` из `AppConfig_GetPerformerID()`).
-   Маска: `(0x03FF << 19) | (1 << 2)` — dst (8 бит), msg_type (2 бита), IDE=1.
-   `priority`, `src_addr`, `RTR` — don't care.
-   Чужой dst, чужой msg_type и Standard ID отсекаются аппаратно до firmware:
    CPU не получает прерывание, программные счетчики `DROP_WRONG_DST`/
    `DROP_WRONG_TYPE`/`DROP_NOT_EXT` для таких кадров не растут.
-   При `SET_NODE_ID` банк 1 переконфигурируется на новый адрес **до** отправки
    `DONE` (`CAN_UpdateDirectFilter`), чтобы переход `ACK` со старого / `DONE`
    с нового адреса был корректным.

**Блок 2 — программный (re-validation в `task_can_handler`, task context):**
-   Кадр, прошедший аппаратный фильтр, дополнительно проверяется в
    task context: `IDE == CAN_ID_EXT`, `dst == рантайм-адрес || dst == broadcast`,
    `msg_type == COMMAND`, `DLC == 8`.
-   После успешной transport-проверки и direct, и broadcast `COMMAND`-кадры
    разбираются в `ParsedCanCommand_t` и передаются в `dispatcher_queue`
    без envelope и без `is_broadcast` (коррекция от 24.08.2026, §1.0.3).
    Если потребуется проверка допустимости конкретного `cmd_code` для
    broadcast, она выполняется как отдельная прикладная проверка в CAN Handler
    до очереди, пока доступен raw CAN header. Это не задача hardware filter.
-   Каждая невалидная проверка инкрементирует свой диагностический счетчик
    (`dropped_not_ext`, `dropped_wrong_dst`, `dropped_wrong_type`,
    `dropped_wrong_dlc`) и завершает обработку кадра без `ACK/NACK`.
-   Программная перевалидация не отменяет требование аппаратного фильтра:
    она закрывает сценарии, где аппаратный фильтр настроен ошибочно, а также
    дает наблюдаемую диагностику через `GET_STATUS` (metrics `DROP_*`).

#### Уточнение общего профиля по реализации HC — 01.10.2026

Согласовано при унификации Thermo. Этот блок уточняет программную часть
правил выше: RTR и источник теперь явно входят в общий профиль приёма команд
Executor. Прежняя формулировка о проверках, задаваемых отдельным профилем,
сохранена как история; при реализации применяется таблица ниже.
Два аппаратных банка и программная проверка — самостоятельные уровни:
добавление проверок RTR/source не является следствием перехода на два банка.

Аппаратный уровень сохраняет правила блока 1: bank0 COMMAND/broadcast,
bank1 COMMAND/runtime NodeID, маска IDE+dst+type. Priority, source и RTR
аппаратно не проверяются. Банки настраиваются до HAL_CAN_Start и включения
RX notifications. F005 выполняет RAM NodeID → обновление bank1 → DONE;
bank0 при смене адреса сохраняется. Ошибка HAL_CAN_ConfigFilter ведёт
в Error_Handler, как в HC.

Программный уровень выполняется CAN-задачей после извлечения кадра из RX
очереди, до чтения payload как команды и передачи диспетчеру. Порядок
проверок основан на CAN_IsAcceptedCommand() в HC; пункт 7 добавлен
как целевое требование 14.10.2026 и ещё требует переноса в firmware:

| Порядок | Условие приёма | Действие при нарушении | Метрика F007 |
|---|---|---|---|
| 1 | IDE == CAN_ID_EXT | Отбросить, увеличить dropped_not_ext | 0x0006 |
| 2 | RTR == CAN_RTR_DATA | Отбросить без отдельного счётчика | Нет |
| 3 | DLC == 8 | Отбросить, увеличить dropped_wrong_dlc | 0x0009 |
| 4 | msg_type == COMMAND | Отбросить, увеличить dropped_wrong_type | 0x0008 |
| 5 | src_addr == CAN_ADDR_CONDUCTOR (0x10) | Отбросить без отдельного счётчика | Нет |
| 6 | dst == runtime NodeID или CAN_ADDR_BROADCAST (0x00) | Отбросить, увеличить dropped_wrong_dst | 0x0007 |

При первом нарушении обработка прекращается без ACK/NACK. Поэтому ранний
отказ по RTR или source не увеличивает счётчик более поздней проверки.
Фраза выше «каждая невалидная проверка инкрементирует свой счётчик» относится
только к четырём проверкам с назначенными метриками в таблице. При функции
с указателем NULL отклоняется до доступа к структуре без изменения метрик.

Remote frame не содержит payload, даже при DLC=8; его нельзя разбирать как
команду. Проверка source задаёт допустимый адрес отправителя, но не является
криптографической аутентификацией. Сервисный инструмент при прямой работе
с Executor также формирует COMMAND с source=0x10. Priority программно
не ограничивается этим профилем. Direct и broadcast проходят одинаковые
проверки; допустимость конкретной команды и параметров остаётся отдельной
прикладной проверкой.

Набор F007 сохраняется: **18 метрик 0x0001..0x0012**, без новых полей и без
переиспользования существующих метрик для RTR/source. Аппаратно отсеянные
кадры не учитываются программными DROP-счётчиками. Отсутствие CAN-ответа
само по себе не доказывает аппаратное отбрасывание.

Источник реализации: [HC task_can_handler.c](../../STM32F103_heater_cooler/App/src/tasks/task_can_handler.c),
функции CAN_ConfigureFilterBank, CAN_UpdateDirectFilter, CAN_IsAcceptedCommand
и startup CAN-задачи. Это общий целевой контракт; его фиксация не означает
автоматической реализации или приёмки на всех платах. В Thermo аппаратный
T01 реализован (BUILD, BENCH pending), программный T02 ещё не перенесён.

### 2.3. Жизненный цикл транзакции

1. CAN Handler проверяет кадр по таблице выше. Невалидный кадр
   отбрасывается без ACK/NACK. Принятая команда передаётся в очередь Dispatcher.
2. Dispatcher извлекает команду и отправляет ACK, подтверждая приём к обработке.
3. Dispatcher направляет команду сервисному или доменному обработчику.
   Неизвестный код получает NACK UNKNOWN_CMD.
4. Обработчик проверяет параметры по контракту конкретной команды: ресурс,
   допустимые значения и защитный ключ. При отказе отправляет соответствующий
   NACK без выполнения операции.
5. Сервис выполняет действие либо команда передаётся в доменную очередь.
   Исполнитель проверяет актуальное состояние ресурса перед действием.
6. Успех завершается DONE, перед которым при необходимости отправляются DATA.
   Отказ исполнения завершается NACK; до него могут быть отправлены частичные DATA.

```text
transport invalid                 -> drop, без ACK/NACK
transport valid -> Dispatcher -> ACK
    -> unknown command            -> NACK UNKNOWN_CMD
    -> invalid parameter          -> NACK по контракту команды
    -> service/domain execution   -> [DATA...] -> DONE либо NACK
```

DONE и NACK — альтернативные терминальные результаты. После завершения
транзакции её DATA не отправляются. ACK сам по себе не подтверждает успех
операции. Назначение полей и обработку параметров определяет контракт команды.

#### DATA context rule

`DATA`-кадр является частью активной low-level transaction, а не самостоятельным универсальным пакетом с обязательным `command_code` внутри payload.

Общий executor-level формат `DATA`:

```text
byte 0: Sub-Type DATA (0x02)
byte 1: sequence/info
byte 2..7: command-defined payload
```

Команда, к которой относится `DATA`, определяется transaction context-ом:

```text
ACK command X -> DATA... -> DONE/NACK command X
```

Обязательные правила:

*   Получатель не должен требовать универсальный `command_code` внутри `DATA` payload.
*   `DATA` сопоставляется с командой по активной transaction, открытой `ACK` и закрытой `DONE` или `NACK`.
*   Если `DATA` пришел без активной transaction, после закрытия окна ожидания или после `DONE/NACK`, он считается unexpected/late/stale и не должен продвигать Host job или recipe step.
*   Смысл bytes `2..7` задает конкретная команда: температура, service inventory, UID fragment, status metric, scan result и т.п.
*   Если домену нужен channel/sensor/resource index, он размещается в command-defined payload этой команды и описывается в спецификации команды, а не в общем transport contract.

#### DATA sequence rule

Для строгих многофреймовых потоков `byte 1` кодирует номер фрагмента и признак
последнего фрагмента:

*   одиночный DATA-кадр: `0x80`;
*   промежуточный DATA-фрагмент с индексом `n`: `n` (бит EOT = 0);
*   последний DATA-фрагмент с индексом `n`: `0x80 | n` (бит EOT = 1).

Канонические примеры:

*   `F001 GET_DEVICE_INFO` с 16 байтами данных: `0x00 -> 0x01 -> 0x82`;
*   `F004 GET_UID` с 12 байтами данных: `0x00 -> 0x81`;
*   `F007 GET_STATUS`: каждая метрика является самостоятельным DATA-элементом и передается с `0x80`.

#### Executor channel/resource convention

Для low-level команд текущих executor families первый selector внутри
`COMMAND` payload должен обозначать локальный канал или ресурс целевой платы, а
не повторять identity самой платы. Identity платы задается `NodeID` в CAN ID и
проверяется service/inventory слоем.

Текущий convention:

```text
COMMAND byte 0..1: low-level command code
COMMAND byte 2:    executor-local channel/resource id
COMMAND byte 3..7: command-specific parameters / reserved zero padding
```

Примеры:

```text
Motion:     byte 2 = motor_id
Fluidics:   byte 2 = pump_id или valve_id
Thermo:     byte 2 = sensor channel id
Photometer: byte 2 = wavelength channel id
```

Для текущих Executor-семейств `channel/resource id` на low-level CAN-уровне
является zero-based локальным индексом ресурса. Если Host-команда использует
one-based идентификатор зоны или ресурса, Дирижёр преобразует его в локальный
`ch_idx` перед упаковкой команды исполнителю. Например, для Heater/Cooler
`thermo_id 1..4` преобразуется в `channel 0..3`.

**Heater/Cooler: уточнение доменного контракта, принято 23.09.2026.**
Каналы 0 и 3 управляют внешними SSR-25DD через GPIO on/off: `ENABLE`
включает выход, `DISABLE` выключает. Duty, программное PWM-окно и
периодический Tick для нагревателей не используются. `SET_POWER` доступен
только каналам Пельтье 1 и 2; для корректного канала нагрева команда
завершается `ACK -> NACK(CAN_ERR_INVALID_PARAM)` без изменения выхода.
Неверный номер канала по-прежнему возвращает `CAN_ERR_HC_INVALID_CHANNEL`.
Для Пельтье `SET_POWER` сохраняет duty 0..100% и применяет его только при
разрешённом канале; `ENABLE` применяет сохранённый duty, `DISABLE` обнуляет
физический выход, сохраняя заданный duty. `SAFE_OFF` выключает все выходы
и сбрасывает сохранённый duty Пельтье. Регулятор температуры и таймеры
процесса остаются у Дирижёра. Исторические указания о duty для всех четырёх
каналов заменены этим решением; формат domain `GET_STATUS` для GPIO-каналов
требует отдельного уточнения до реализации и не должен выдавать фиктивный PWM.

Системный mapping Дирижера обязан следовать тому же правилу:

```text
system_id конкретного ресурса -> node_id платы + ch_idx ресурса на плате
```

Примеры resource-level mapping:

```text
Motion:     SYS_*_MOTOR        -> node 0x20 + motor ch_idx
Fluidics:   SYS_*_PUMP/VALVE   -> node 0x30 + pump/valve ch_idx
Thermo:     SYS_THERMO_*       -> node 0x40 + sensor ch_idx
Photometer: SYS_PHOTOMETER_WL_* -> node 0x50 + wavelength ch_idx
```

Board-level identity, например NodeID или DeviceType, не должна подменять
domain resource id. Для Photometer `SYS_PHOTOMETER_MAIN`/`photometer_id` не
является валидным target для low-level `SCAN/CALIBRATE/GET_WAVELENGTH`.

Если Host-level команда использует группу каналов, например wavelength mask,
Дирижер разворачивает этот Host mask в набор low-level channel/resource
transactions и агрегирует Host response на своей стороне.

`DONE` имеет единый принцип на всех внешних интерфейсах DDS-240: команда успешно завершена по своему контракту. Уровень интерфейса обязан быть явным:

*   `Host DONE` отправляет Дирижер только после завершения всего Host recipe/job.
*   `Executor DONE` отправляет исполнитель Дирижеру только для одной low-level atomic-команды.
*   Внутренние события прошивки не называются `DONE`; для них используются термины `COMPLETE`, `EXPIRED`, `STOPPED`, `FAULT`.
*   Разные устройства не меняют смысл `DONE`; различаются только постусловия конкретных команд.

Обязательные правила:

*   Спецификация каждой команды обязана явно задавать постусловие `DONE`.
*   Для finite-команд (`MOTOR_ROTATE`, `MOTOR_HOME`, `PUMP_RUN_DURATION`, будущие `MIX_RUN_MS`, `SCAN_SINGLE`) `DONE` отправляется только после фактического завершения операции и перевода ресурса в конечное безопасное/штатное состояние.
*   Для state-команд (`PUMP_START`, `PUMP_STOP`, `VALVE_OPEN`, `VALVE_CLOSE`, `MOTOR_START_CONTINUOUS`, `MOTOR_STOP`) `DONE` отправляется после достижения требуемого состояния.
*   Протокольный `DONE` должен отправляться из task context после обновления состояния ресурса. ISR/callback может только остановить критический выход и поставить внутреннее completion-событие.
*   Аварийное отключение, watchdog recovery, fault-handler safe-state и защитный auto-off не являются штатным `DONE` для текущей команды. Если связь и состояние Executor позволяют, такой сценарий должен фиксироваться через fault/status/recovery, иначе Дирижер обнаруживает его по operation timeout.
*   Рецепты Дирижера должны по возможности строиться из finite-команд. Команды удержания состояния используются для ручного режима, сервиса, диагностики и случаев, где состояние действительно должно удерживаться до отдельной команды.

### 2.3.1. Обязанности Дирижера при промышленной эксплуатации
Дирижер является владельцем сценария и обязан отличать транспортные ошибки от прикладных отказов:

*   **ACK timeout**: отсутствие `ACK` не является `NACK`; это transport/protocol timeout с отдельной retry/fault policy.
*   **Operation timeout**: для каждой исполнительной команды Дирижер задает верхний предел ожидания `DONE`. Safety timeout исполнителя не заменяет сценарный timeout Дирижера.
*   **ACK without DONE**: если `ACK` получен, но `DONE` не пришел в operation timeout, Дирижер считает команду невыполненной или неизвестно завершенной. Возможные причины: зависание доменной задачи, отказ RTOS-ресурса, IWDG recovery. Дирижер не продолжает recipe step как успешный, выполняет recovery/discovery и сверяет состояние узла.
*   **Finite actuator ownership**: длительность физической операции должен вести ближайший к железу Executor, если операция измеряется локально доступной величиной. Для насоса базовая величина - время работы, поэтому рецептные дозирующие шаги должны использовать `PUMP_RUN_DURATION(duration_ms)`, а не `PUMP_START + WAIT_MS + PUMP_STOP`.
*   **Volume translation**: если Host задает объем жидкости, Дирижер переводит объем в `duration_ms` по калибровочной модели и передает Executor уже физический параметр времени. Executor включает насос, сам выдерживает это время, выключает насос и только потом отправляет `DONE`.
*   **Recipe pause ownership**: `WAIT_MS` на стороне Дирижера используется для технологических пауз между операциями, а не как основной способ дозирования насосом.
*   **Motion speed ownership**: Host-команды верхнего уровня задают технологическую цель, а не скорость двигателя. `speed` является контрактом recipe-level atomic action: Дирижер выбирает его для `MOTOR_ROTATE/HOME/START_CONTINUOUS` из recipe/action config или технологического профиля и передает Executor в low-level payload.
*   **Motion speed validation**: Motion Executor обязан валидировать command `speed` против локального профиля оси (`min_speed`, `max_safe_speed`, timer/driver limits). Небезопасная или невалидная скорость не должна запускать движение; базовая политика - `NACK INVALID_PARAM`.
*   **Motion acceleration ownership**: ускорение не является частью текущего `MOTOR_ROTATE 0x0101` payload. Acceleration является локальным motion-profile параметром Executor и реализуется в motion planner/driver как профиль разгона/торможения конкретной оси.
*   **Motion finite validation**: для ненулевого `MOTOR_ROTATE.steps` значение `speed=0` должно отклоняться как invalid parameter. Для `steps=0` допустим быстрый successful completion без запуска STEP.
*   **Motion timer-group resource lock**: если Motion Executor использует общий timer base для нескольких каналов, resource lock действует на всю timer group, а не только на `motor_id`. Для текущего Motion STM32F103 industrial baseline: `TIM1 group = motors 0..3`, `TIM2 group = motors 4..7`, максимум один active motion profile на группу.
*   **Resource lock**: пока ресурс занят шагом рецепта, Дирижер запрещает конфликтующие команды на тот же канал или shared hardware group. Разрешены только диагностические запросы, штатный stop/close и аварийная recovery-политика.
*   **Service recovery**: после `COMMIT`, `REBOOT`, `FACTORY_RESET` и смены `NodeID` Дирижер выполняет повторный discovery и сверку `NodeID`, `device_type`, `UID`.
*   **Timeout encoding**: длительности на executor-уровне передаются как `uint32_t` Little-Endian в payload bytes 3-6 при `DLC=8`.
*   **Host boundary**: динамический DLC допустим только на уровне `Host -> Conductor`; на уровне `Conductor <-> Executor` Дирижер обязан формировать strict `DLC=8`.

### 2.3.2. Executor NACK Namespace

Executor `NACK.error_code` имеет собственное пространство кодов и не является
Host error registry. Дирижер обязан нормализовать raw executor NACK в Host/job
ошибку на boundary-слое. Host не получает raw `0xE?xx` значения как внешний API.

Общие executor NACK коды `0x0000..0x00FF` имеют один и тот же смысл для всех
плат. Доменные NACK коды должны быть глобально уникальны: один и тот же
numeric value не может означать разные причины в зависимости от NodeID,
команды или типа исполнителя.

| Диапазон | Владелец | Назначение |
|:---------|:---------|:-----------|
| `0x0000` | Common | OK / нет ошибки |
| `0x0001..0x00FF` | Common | Универсальные причины: unknown command, invalid channel/resource, busy, invalid key, flash write, invalid param |
| `0xE200..0xE2FF` | Motion | Доменные ошибки Motion Executor |
| `0xE300..0xE3FF` | Fluidics | Доменные ошибки Fluidics Executor |
| `0xE400..0xE4FF` | Thermo | Доменные ошибки Thermo Executor |
| `0xE500..0xE5FF` | Photometer | Доменные ошибки Photometer Executor |

Текущие common коды:

| Код | Константа | Смысл |
|:----|:----------|:------|
| `0x0000` | `CAN_ERR_NONE` | Нет ошибки |
| `0x0001` | `CAN_ERR_UNKNOWN_CMD` | Неизвестная low-level команда |
| `0x0002` | `CAN_ERR_INVALID_DEVICE_ID` | Неверный channel/resource id |
| `0x0003` | `CAN_ERR_DEVICE_BUSY` | Ресурс или исполнитель занят |
| `0x0004` | `CAN_ERR_INVALID_KEY` | Неверный magic key |
| `0x0005` | `CAN_ERR_FLASH_WRITE` | Ошибка записи во Flash |
| `0x0006` | `CAN_ERR_INVALID_PARAM` | Некорректное значение значащего параметра; неверный CAN DLC отбрасывается транспортом |

Локальные имена вида `CAN_ERR_INVALID_MOTOR_ID`,
`CAN_ERR_INVALID_SENSOR_ID`, `CAN_ERR_MOTOR_BUSY` являются aliases на common
значения, если описывают ту же универсальную причину. Реальные доменные причины
обязаны уходить в доменный диапазон. Пример: Thermo `SENSOR_FAILURE` не является
busy и не должен использовать `0x0003`; текущий стандартный код -
`CAN_ERR_THERMO_SENSOR_FAILURE = 0xE400`.

### 2.3.3. Host Command Translation Boundary

Host-команды верхнего уровня являются стабильным внешним API DDS-240. Дирижер обязан парсить их строго по документации `Host_Commands_API/User_Commands` и не менять порядок, типы или смысл параметров ради удобства executor-уровня.

Host payload не является low-level payload. Между Host-командой и CAN-командой исполнителю всегда есть слой технологического перевода:

1. `Host parser` разбирает команду верхнего уровня в канонические поля API.
2. `Recipe selector` выбирает сценарий и технологические шаги.
3. `Parameter translator / calibrator` переводит пользовательские величины в физические параметры исполнителей.
4. `Device mapping` выбирает плату, NodeID, физический канал и shared-resource group.
5. `Low-level packer` формирует strict `DLC=8` atomic-команды `Conductor -> Executor`.
6. `Job manager` ожидает `ACK/DONE` по каждой atomic-команде и отправляет Host `DONE` только после завершения всего Host job/recipe.

Примеры перевода:

| Host-величина | Внутренний перевод Дирижера | Executor-команда |
|:--------------|:----------------------------|:-----------------|
| `volume_ul` для насоса | `duration_ms = calibrator(pump_id, volume_ul, operation_type)` | `PUMP_RUN_DURATION(pump_id, duration_ms)` |
| `cuvette` / `slot` | позиция, `steps`, профиль скорости | `MOTOR_ROTATE/MOTOR_HOME/...` |
| технологическая пауза | локальный recipe timer Дирижера | `WAIT_MS` без команды исполнителю |

Если калибровка неизвестна, просрочена или возвращает недопустимое значение, Дирижер не должен запускать исполнитель по default-параметру. Host-команда завершается ошибкой уровня Host/job, а low-level команда на исполнитель не отправляется.

Для Fluidics это правило означает: Host-команда с объемом жидкости не превращается в `PUMP_START + WAIT_MS + PUMP_STOP`. Дирижер переводит объем в `duration_ms`, отправляет `PUMP_RUN_DURATION`, а Fluidics владеет локальным временем, выключением насоса и low-level `DONE`.

### 2.3.4. Граница интеграции Дирижера с совместимыми Executor

Этот раздел фиксирует общий принцип экосистемы, а не Thermo-специфичную доработку. Он не меняет executor-протокол. Motion, Fluidics, Thermo и будущие исполнители рассматриваются через единый DDS-240 contract; уже принятые промышленные участки не переписываются без конкретной причины и отдельного решения.

Доработки Дирижера должны адаптироваться к существующему контракту исполнителей, а не менять смысл `ACK`, `DATA`, `DONE`, `NACK`, service-команд или Host API. Если текущий путь уже работает и соответствует промышленному уровню DDS-240, он сохраняется. Изменение требуется только там, где есть подтвержденный интеграционный разрыв: например, смешение service/recovery responses с Host job, отсутствие проверки ожидаемого узла/команды или некорректное преобразование low-level ответа в Host-level response.

Executor response является low-level ответом на low-level команду Дирижера. Он не является Host API packet и не транслируется Host напрямую без обработки на стороне Дирижера.

Интеграционный принцип для Дирижера:

*   Перед отправкой команды исполнителю Дирижер фиксирует минимальный context ожидания: `expected_node_id`, `expected_command`, при необходимости `expected_channel` или shared-resource group, а также источник операции: Host job или внутренняя операция Дирижера.
*   `ACK`, `DATA`, `DONE` и `NACK` сопоставляются только с ожидаемой low-level transaction.
*   Если low-level transaction была начата Host-командой, результат используется для продвижения соответствующего Host job/recipe и формирования Host-level `DATA/DONE/ERROR` по правилам Host API.
*   Если low-level transaction была начата самим Дирижером (`F001`, `F004`, `F007`, discovery, recovery, health-check), результат остается внутри Дирижера и обновляет inventory, diagnostics, mapping или recovery/fault state.
*   Текстовые диагностические сообщения Дирижера не являются Host API response и не должны отправляться через Host protocol output. Они должны входить в существующий logging path (`task_logger` / `log_queue`) отдельно от бинарных Host `CM>` packets.
*   Перспективное требование для инженерного приложения: `task_logger` должен допускать отдельный CAN log sink. Предпочтительный формат на CAN - structured log event (`level`, `source`, `event_id`, `node_id`, `command`, `metric_id`, `value/delta`, timestamp), а не произвольная строка; текстовая расшифровка выполняется приложением инженера.
*   Service responses, инициированные Дирижером, не должны продвигать active Host job.
*   Доменные особенности конкретной платы реализуются только на границе mapping/translation/response policy соответствующего домена. Они не должны создавать обходной протокол или менять общий transaction lifecycle.
*   Любая новая семантика, которая требует изменить executor response format, NACK registry, service command behavior, timeout/recovery contract или Host API, считается изменением общей экосистемы и должна быть вынесена на отдельное обсуждение до фиксации в документации или коде.

#### 2.3.4.1. Разделение RX-владельцев: Host-операции vs внутренние контуры (зафиксировано 2026-08-18)

Общая концепция экосистемы для плат классов «термодатчики» и «термостатирование»
(применима и к будущим sensor/actuator платам с двумя путями доступа).

Если на одной плате есть два пути операций — **внешние Host-команды** и
**автономные внутренние операции Дирижера** — ответы executor'а обязаны
распределяться по разным RX-очередям/owner'ам:

| Путь | Owner | RX-очередь | Назначение |
|---|---|---|---|
| Host-команды (USB) | `HOST_DIRECT_OPERATION` | `can_host_direct_rx_queue_handle` | пользовательские `0x80xx/0x90xx` через host_direct_operation |
| Внутренний контур Дирижера | `THERMOSTAT` / `THERMO_MONITOR` | `can_thermostat_rx_queue_handle` / `can_thermo_monitor_rx_queue_handle` | автономный циклический контроль без Host |

Правила:
- Host-команды никогда не используют owner/очередь, зарезервированную под
  внутренний контур, и наоборот.
- Owner внутреннего контура остаётся зарезервированным и незанятым до его
  активации (не создаёт ложной активности в роутере).
- Исключительность доступа к узлу в каждый момент времени гарантирует гейт
  «exclusive node owner» роутера: активна только одна операция одного владельца,
  поэтому DATA/DONE разных путей не смешиваются.
- Эталон реализации: плата 0x40 (Host `0x9010/0x9011` → host_direct,
  циклический GET_ALL → `THERMO_MONITOR`) и плата 0x80 (Host `0x8002/0x8003` →
  host_direct, будущий `ThermostatPolicy_Run()` → `THERMOSTAT`).

### 2.3.5. Граница Policy-слоев Дирижера (Conductor Policy Ownership Boundary)

Общее правило экосистемы: Дирижер владеет двумя направлениями преобразования — `Host -> Executor` (технологический перевод параметров) и `Executor -> Host` (интерпретация данных в Host-смысл). Общий механизм перевода параметров (`Host Command Translation Boundary`, §2.3.3) закрывает первое направление для всех исполнителей без per-domain модулей.

Отдельный per-domain Policy-модуль на стороне Дирижера оправдан **тогда и только тогда**, когда в направлении `Executor -> Host` появляется смысл, **не выразимый в executor-протоколе**, либо состояние, **принадлежащее самому Дирижеру**:

1.  **Синтез Host-статуса/решения по данным.** Исполнитель отдает сырое значение (например, температуру `°C` и `OK/ERR`), а Host-протокол требует поле/решение, которого нет на проводе (`TEMP_DATA.status = normal/overheat/underheat/error`). Статус синтезируется Дирижером по своим порогам, freshness, mapping и recipe-контексту (эталон — `TemperaturePolicy`).
2.  **Владение состоянием Дирижером (`CONDUCTOR_OWNED_STATE`).** Уставка/состояние принадлежат Дирижеру и могут вообще не ходить на шину (`0x8001 SET_TEMP` пишет в RAM-policy и flash, плата получает только результирующие команды типа `ENABLE` с уставкой). Эталон — `ThermostatPolicy` + `AppConfig`.

**Acceptance criterion для новых доменов:** новая пара «исполнитель/команда» получает отдельный Policy-модуль только если выполняется одно из условий выше. Просто «перевод параметров или формата» недостаточно — это закрывается общим слоем §2.3.3 и recipe/job/transaction timeout policy. Если исполнитель сам отдает Host-смысл (`DONE`/`DATA` 1:1), общего слоя достаточно, и per-domain модуль не создается.


Каждая плата-исполнитель считается совместимой с DDS-240 только после прохождения общего набора CAN-тестов:

*   **Discovery**: `0xF001 GET_DEVICE_INFO` возвращает `ACK -> DATA... -> DONE`.
*   **UID Readout**: `0xF004 GET_UID` возвращает полный UID исполнителя в DATA-кадрах и завершает транзакцию `DONE`.
*   **Multi-frame Ordering**: `0xF001` и `0xF007` возвращают все DATA-кадры до DONE; после DONE нет DATA той же транзакции.
*   **Unknown Command**: неизвестный `cmd_code` возвращает `NACK`.
*   **Invalid Channel**: индекс канала вне диапазона возвращает `NACK`.
*   **Invalid Resource Type**: команда не своего типа ресурса возвращает `NACK` (например, команда насоса на индекс клапана).
*   **Invalid Magic Key**: сервисная команда с неверным ключом возвращает `NACK`.
*   **Broadcast**: команда с `DstAddr = 0x00` принимается, если команда разрешена для broadcast.
*   **Foreign Destination**: команда с чужим `DstAddr` игнорируется без ACK/NACK.
*   **Strict Frame Format**: все executor-кадры используют 29-bit Extended ID и `DLC=8`; кадры с `DLC != 8` игнорируются без ACK/NACK и обрабатываются Дирижером по ACK timeout.
*   **RTOS Startup Integrity**: все критические задачи, очереди и таймеры создаются успешно; при отказе Executor уходит в safe state/Error_Handler, а не принимает команды в частично рабочем состоянии.

Для поэтапного доведения платы используется следующая градация:

*   **Level A / базовый CAN smoke-test**: `GET_DEVICE_INFO`, `GET_UID`, strict `DLC=8`, foreign destination, ACK/DATA/DONE ordering и базовая сборка прошивки. Этот уровень разрешает переход к физическим тестам без нагрузки.
*   **Level B / диагностический CAN уровень**: `GET_STATUS (0xF007)`, NACK matrix, broadcast policy, счетчики transport drops, RX/TX/application queue overflow и CAN fault callbacks. Этот уровень нужен для объяснимой диагностики отказов на стенде.
*   **Level C / промышленный уровень**: safe-state hook, watchdog/recovery, fault-handler safe state, operation timeout policy и доменные тесты с физическими нагрузками.

### 2.5. Safety / Failsafe Policy
Этот раздел фиксирует утвержденную общую safety-концепцию DDS-240. Она является baseline для всех Executor-плат и основана на уже проверенном Fluidics pattern.

Safety-логика делится на два уровня:

*   **Baseline / обязательный уровень** - должен быть реализован перед watchdog и физическими нагрузками.
*   **Hardening / усиление по возможности** - допустимые улучшения реализации, которые не меняют архитектурный контракт и не являются блокером, если baseline уже прошел приемку.

Каждый Executor обязан иметь явно описанное безопасное состояние:

*   При старте и после reset все исполнительные выходы переводятся в safe state.
*   При потере связи исполнитель не должен оставаться в опасном активном состоянии без ограничения по времени.
*   Длительные действия должны иметь timeout или иной аппаратно-программный предел.
*   Если safety timer или иной механизм ограничения не может быть запущен, исполнитель обязан оставить/вернуть канал в safe state и завершить команду ошибкой (`NACK` без `DONE`).
*   Автоотключение по safety timeout должно быть задокументировано: отправляется диагностическое событие или состояние фиксируется для последующего запроса.
*   Независимый watchdog (`IWDG`) обязателен для STM32 Executor-плат. Кормление watchdog выполняет только supervisor-задача после проверки heartbeat всех критических задач; отдельным доменным задачам запрещено напрямую вызывать refresh watchdog.
*   Safe state определяется доменом платы: Fluidics - насосы/клапаны OFF, Motion - остановка движения, Thermo - отсутствие опасного управляющего воздействия.

### 2.5.1. Mandatory Safe-State Hook
Каждая STM32 Executor-плата обязана иметь доменный safe-state hook: одну функцию или минимальный набор функций, которые переводят все исполнительные выходы платы в безопасное состояние.

Требования к safe-state hook:

*   Вызывается после инициализации GPIO, до приема исполнительных команд.
*   Вызывается из `Error_Handler()`.
*   Вызывается из fault handlers до входа в бесконечный аварийный цикл: `NMI_Handler`, `HardFault_Handler`, `MemManage_Handler`, `BusFault_Handler`, `UsageFault_Handler`.
*   Не использует RTOS-очереди, mutex, динамическую память, CAN-отправку или длительные задержки.
*   Не должен зависеть от работоспособности планировщика FreeRTOS.
*   Допускает прямую работу с GPIO/HAL или регистрами, необходимую для безопасного выключения выходов.

Baseline допускает HAL-вызовы для GPIO, если они не используют RTOS/CAN/dynamic memory и фактически подтверждены на стенде. Это соответствует проверенному Fluidics pattern (`PumpsValves_AllOff()`): выходы переводятся в safe state при старте, в `Error_Handler()`, fault handlers и watchdog recovery.

Доменная трактовка:

*   **Fluidics**: все насосы и клапаны переводятся в `OFF`.
*   **Motion**: прекращаются STEP-импульсы, драйверы переводятся в disable/safe stop, если это поддержано железом.
*   **Thermo / temperature sensors**: 1-Wire bus отпускается в idle/high-Z open-drain состояние; активная DS18B20 транзакция считается прерванной. Если будущий Thermo-вариант имеет нагреватели/силовые выходы, они дополнительно переводятся в `OFF`.

Если safe-state hook был вызван из fault handler, Executor не обязан отправлять `NACK/DONE`: связь может быть недоступна, а приоритетом является физическая безопасность. Дирижер обязан обнаружить такую ситуацию по timeout связи и выполнить recovery/discovery после восстановления узла.

#### 2.5.1.1. Optional Safe-State Hardening

Следующие меры являются рекомендациями по усилению, а не обязательным baseline:

*   Использовать прямую запись в GPIO-регистры (`BSRR/BRR`) вместо HAL для критического fault path.
*   Явно отключать timer outputs через регистры (`CCER`, `CR1`, `BDTR`, `DIER`, pending flags), если плата использует PWM/STEP.
*   Повторять safe-state после инициализации периферии, которая могла изменить состояние выходов или alternate-function конфигурацию.
*   Минимизировать количество кода в fault path и избегать любых вызовов, поведение которых зависит от внешнего состояния, блокировок или callback-ов.

Hardening выполняется после baseline-приемки или вместе с ней, если это не увеличивает риск и не ломает уже проверенный pattern. Для уже проверенной платы не требуется пересматривать принятый HAL-level safe-state без отдельного решения.

### 2.6. CAN Fault Handling
Каждый Executor должен иметь единый минимум диагностики CAN:

*   Обработка `bus-off` и восстановление после перезапуска CAN-контроллера.
*   Счетчики CAN-ошибок: bus errors, error warning, error passive, bus-off, restart count.
*   Диагностическая service-команда или DATA/LOG-ответ для чтения состояния транспорта.
*   Зафиксированное поведение при переполнении RX/TX очередей.

### 2.7. Watchdog
Для промышленной готовности STM32 Executor-платы должны использовать аппаратный IWDG:

*   IWDG обслуживается только при штатной работе основных задач.
*   После watchdog reset GPIO переводятся в safe state до приема новых команд.
*   Причина последнего reset должна быть доступна через сервисный статус или диагностический ответ.
*   Supervisor-задача является единственным местом вызова refresh IWDG. Доменные задачи только публикуют heartbeat/progress marker.
*   Минимальная приемка IWDG: длительный idle без ложного reset; затем fault-injection зависания критической задачи с подтверждением safe state до reset и восстановлением связи после reset.
*   Минимальная приемка fault handlers: управляемый вход в fault handler после включения тестовой нагрузки должен немедленно перевести доменные выходы в safe state, не отправлять `DONE` и завершиться аппаратным reset/recovery.
*   Дирижер должен быть готов к сценарию `ACK` без `DONE`: Executor мог уйти в watchdog recovery после безопасного отключения выходов.

#### 2.7.1. Общий watchdog-контракт Executor-плат

Общий watchdog-контракт DDS-240 описывает только те уровни, которые одинаковы для всех STM32 Executor-плат. Он не задает доменную частоту опроса датчиков, длительность движения, время работы насоса или другой технологический цикл конкретной платы.

Единый переносимый слой:

*   `task_watchdog` является единственным владельцем `HAL_IWDG_Refresh()`.
*   Критические задачи публикуют прогресс через `AppWatchdog_Heartbeat(client)` или эквивалентный API.
*   Heartbeat является признаком продвижения задачи, а не просто фактом нахождения в idle loop.
*   Базовые клиенты watchdog: CAN transport task, Dispatcher task и одна или несколько доменных application task.
*   Критические задачи, ожидающие событие или очередь, должны использовать ограниченный timeout ожидания вместо бесконечного блокирования, если это требуется для регулярного heartbeat.
*   Reference timeout общего слоя задается в `dds240_global_config.h`: `DDS240_WATCHDOG_TASK_IDLE_TIMEOUT_MS = 500`, `DDS240_WATCHDOG_SUPERVISOR_PERIOD_MS = 1000`.
*   Supervisor refresh IWDG только если все зарегистрированные критические клиенты продвинулись с предыдущей проверки.
*   Если хотя бы один критический клиент не продвинулся, supervisor вызывает доменный safe-state hook и прекращает refresh IWDG.

#### 2.7.2. Граница доменной специфики watchdog

Доменная специфика watchdog определяется профилем конкретного Executor и не должна выводиться из общего слоя автоматически.

Правила адаптации:

*   Общий timeout heartbeat не должен менять физический или технологический смысл доменного цикла.
*   Если доменная задача имеет длинное штатное ожидание, оно разбивается на watchdog-safe интервалы или получает heartbeat в безопасных точках прогресса.
*   Если доменная операция имеет собственный poll/processing loop, heartbeat ставится в точках, подтверждающих реальное продвижение этой операции.
*   Safe-state hook всегда доменный: Fluidics выключает насосы/клапаны, Motion останавливает движение/STEP, Thermo отпускает или переводит в безопасное состояние 1-Wire/температурный домен.
*   Доменные timing-константы (`conversion delay`, `idle delay`, `motion poll timeout`, `pump duration`) не заменяются механически на watchdog timeout. Они сохраняют технологический смысл и адаптируются отдельным уровнем.
*   Если watchdog recovery произошел после `ACK`, Executor не отправляет штатный `DONE` из recovery/fault path. Дирижер обнаруживает ситуацию по operation timeout и выполняет recovery/discovery.

Для каждой платы в локальном плане или отчете должно быть явно указано, какие задачи являются watchdog clients и где именно их heartbeat считается валидным прогрессом. Если профиль платы отличается от Motion/Fluidics/Thermo по доменному циклу, это не считается нарушением общего стандарта при сохранении общего supervisor-контракта.

#### 2.7.3. Согласованная основа и порядок миграции — 24.09.2026

**Последующее уточнение для испытаний Heater (24.09):** пользователь согласовал
сравнение A: 500 мс / два последовательных пропуска и B: 1000 мс / один
пропуск. A — исходный вариант испытаний; при первом пропуске допускает refresh,
при втором вызывает фатальный отказ. Это экспериментальное исключение из
строгого правила §2.7.1, не окончательный общий тайминг. Принятая архитектура
сохраняется; выбор периода/допуска и миграция других плат — после аудита
и приёмки. Условия: [план испытаний Heater](Heater_Cooler/HEATER_COOLER_EXECUTOR_TEST_PLAN.md).

Пользователь принял общую основу watchdog по Motion/Thermo для реализации
и приёмки в Heater. Это принятие архитектуры, не подтверждение стендовой
готовности Heater или безопасности произвольного силового процесса.

- Фиксированный список критических клиентов задаётся профилем платы;
  один писатель на счётчик. Heartbeat подтверждает продвижение контролируемого
  участка, штатный idle допускается, ошибка RTOS не подтверждает прогресс.
- Базовый профиль Executor: idle CAN/Dispatcher 500 мс, supervisor 1000 мс,
  прогресс всех клиентов между проверками, без допуска трёх пропущенных окон.
  Доменные периоды и ограничения длительности операций сохраняются отдельно.
- Только supervisor выполняет периодический refresh IWDG. Запуск IWDG и
  первое контрольное окно имеют ограниченный бюджет; начальная загрузка
  счётчика при HAL init не доказывает работоспособность клиентов.
- При отказе: аппаратный safe-state и исключение дальнейшего исполнения
  управляющих команд до reset, без refresh и синтетических DONE. Для Heater
  используется фатальный Error_Handler (IRQ off перед safe-off и аварийный цикл).
  Однократное отключение с последующим osDelay само по себе не обеспечивает
  удержание OFF при работающей доменной задаче.
- Приоритет supervisor выбирается по профилю; для Heater — существующий
  Realtime выше контролируемых задач. Для Motion/Conductor приоритет и
  дополнительные клиенты требуют проверки их собственных deadlines.
- IWDG рассчитывается по MCU, диапазону LSI и бюджету исполнения. Профиль
  STM32F103 256/624 даёт около 4 с номинально; он не переносится механически
  на H723. После reset выходы OFF, причина сброса доступна диагностике,
  незавершённое воздействие не возобновляется автоматически.
- Приёмка включает idle и нагрузку, зависание каждого клиента, отказ
  supervisor/блокировку IRQ, отсутствие повторного включения до reset,
  recovery/discovery и диагностику причины. Watchdog не заменяет токовую,
  температурную защиту или отдельную политику потери связи.

Миграционная оговорка: у Pumps изменение 500 мс / 3 пропуска связано с
расследованием IWDG reset под нагрузкой 07.08.2026 (commit 7794ce1 и общий
NEXT_SESSION_PROMPT, запись 07.08). Не установлены виновный клиент и
измеренный штатный предел задержки; запись заканчивается планом проверки.
У Photometer и LLD вариант с тремя пропусками имеет собственные bench PASS.
Существующие настройки этих плат не отменяются автоматически: сначала
диагностика интервалов прогресса и приёмка Heater, затем отдельная миграция.
Обоснованные профильные исключения документируются и испытываются.

Уточнение §2.7.1: указанные там DDS240_WATCHDOG_* определения фактически
отсутствуют в текущем dds240_global_config.h. Значения 500/1000 мс закреплены
здесь нормативно. До синхронизации заголовков нельзя ссылаться на них как на
существующие макросы. Global config сейчас требует namespace CAN_* и исключает
firmware-local internals; размещение общих runtime-констант нужно согласовать
отдельно, без молчаливого нарушения этого правила. Условия сравнения профилей:
Heater_Cooler/HEATER_COOLER_EXECUTOR_TEST_PLAN.md.

---

## 3. Сервисный слой и Идентификация (0xFxxx)
Каждое устройство обязано поддерживать диапазон команд `0xF001 - 0xF00F` для обслуживания.

### 3.1. Обязательные сервисные команды
*   **`0xF001` (Get Info)**: Возврат типа устройства, версии прошивки и UID чипа.
*   **`0xF002` (Reboot)**: Перезагрузка по Magic Key `0x55AA`.
*   **`0xF003` (Commit)**: Сохранение текущих настроек из RAM во Flash.
*   **`0xF004` (Get UID)**: Возврат полного UID чипа в DATA-кадрах.
*   **`0xF005` (Set NodeID)**: Изменение сетевого адреса устройства.
*   **`0xF006` (Factory Reset)**: Очистка Flash-конфигурации по Magic Key `0xDEAD`.
*   **`0xF007` (Get Status)**: Возврат диагностического статуса исполнителя, включая CAN fault counters и счетчики переполнения очередей.

### 3.1.1. Подготовка Executor к сервисному reset

**Принято пользователем 24.09.2026.** Это дополнение общего контракта;
наличие требования не означает его реализации или приёмки в текущих прошивках.
Применяется к `F002 REBOOT` и `F006 FACTORY_RESET` всех Executor. Сам по себе
`F003 COMMIT` не переводит плату в подготовку к reset.

1. Проверить формат и Magic Key. Невалидная команда не запускает переход
   в подготовку к reset; сохраняется штатный NACK-путь.
2. После принятия валидной команды прекратить обычное доменное управление,
   запретить новую активацию и перевести плату в документированное безопасное
   состояние. Запрет действует до reset и охватывает команды в очередях,
   уже исполняемые операции и автоматические пути повторного запуска.
3. Для `FACTORY_RESET` начать очистку конфигурации только после подготовки
   безопасного состояния. Ошибка подготовки или очистки не разрешает
   возобновление нагрузок и не должна выдаваться за успешное завершение.
4. Сохранить работу CAN/RTOS для предусмотренного сервисного ответа и
   выполнить reset. Ожидание отправки должно иметь определённый конечный
   предел; постановка DONE в TX queue сама по себе не доказывает доставку.
   Форматы ACK/DONE/NACK и Magic Key этим дополнением не изменяются.

Безопасное состояние и способ его достижения определяются профилем платы.
Для Heater/Cooler — SSR LOW и останов PWM Пельтье. Для остальных профилей
используется утверждённый safe-state (§2.5), с отдельным обоснованием порядка
остановки, удержания механизма или прерывания измерений. Этот пункт не меняет
ранее принятую политику Fluidics OFF и Motion safe stop автоматически.
Исполнитель без силовых выходов также прекращает обычные операции перед reset.

Один аппаратный AllOff без синхронизации с доменными операциями не реализует
контракт. Конкретные API и механизм синхронизации не задаются этим разделом:
они должны исключить включение уже начатой командой после safe-state.
Запрет IRQ на всё время Flash/ожидания CAN не используется как штатный путь
подготовки. Watchdog не отключается и не обслуживается фиктивными heartbeat;
бюджет подготовки и реакция на её отказ определяются и проверяются для платы.
Фатальные отказы обрабатываются по §2.5/§2.7, без требования отправить DONE.

Приёмка: валидный/невалидный ключ; активные выходы; выполняющаяся и очередная
ENABLE/доменная операция; отсутствие повторной активации до reset; F006 с
ошибкой очистки; занятый CAN; watchdog при зависании подготовки; safe-state
после reset и восстановление discovery. Проверяются реальные выходы и времена.
Сначала реализация и приёмка Heater, затем перенос общего порядка с адаптацией
safe-state остальных Executor. Статус переноса ведётся в матрице аудита.

### 3.2. Единый формат `GET_DEVICE_INFO`
Ответ `0xF001` должен начинаться с ACK, затем передавать один или несколько DATA-кадров и завершаться DONE.

Первый DATA-кадр обязан иметь следующий формат:

| Byte | Поле | Описание |
|:-----|:-----|:---------|
| 0 | `0x02` | Sub-Type DATA |
| 1 | `0x80` или sequence | `0x80` для одиночного DATA; для многофрагментного ответа действует общий DATA sequence rule |
| 2 | `device_type` | Тип устройства из раздела 3.4 |
| 3 | `fw_major` | Major версия прошивки |
| 4 | `fw_minor` | Minor версия прошивки |
| 5 | `channel_count` | Количество каналов/ресурсов платы |
| 6-7 | `uid0..uid1` | Начало MCU UID или `0x00` |

Если UID не помещается в первый DATA-кадр, исполнитель передает дополнительные DATA-кадры перед DONE. Для стандартного 96-битного UID это три DATA-кадра с sequence/info `0x00`, `0x01`, `0x82`, затем `DONE`.

Для Sensor (DeviceType 0x08) с 13.10.2026 согласован channel_count=20:
18 оптических входов и два геркона. Это ёмкость платы, а не число подключённых
или исправных датчиков. Проверка готовности системы учитывает отдельно
заданную комплектацию/маску установленных датчиков; резервные и неподключённые
каналы сами по себе не означают неисправность. Проверка всех 20 входных цепей
относится к стендовой приёмке платы. Каноническая константа —
CAN_SENSOR_CHANNELS_DEFAULT в global config.

### 3.2.1. Единый формат `GET_STATUS (0xF007)`
Ответ `0xF007` должен начинаться с ACK, затем передавать набор DATA-кадров и завершаться DONE.

Каждый DATA-кадр статуса содержит одну метрику:

| Byte | Поле | Описание |
|:-----|:-----|:---------|
| 0 | `0x02` | Sub-Type DATA |
| 1 | `0x80` | EOT=1 для текущей метрики |
| 2-3 | `metric_id` | Идентификатор метрики, `uint16_t LE` |
| 4-7 | `value` | Значение метрики, `uint32_t LE` |

Обязательные CAN diagnostic metrics для STM32 Executor:

| Metric ID | Метрика |
|:----------|:--------|
| `0x0001` | RX frames accepted by transport task |
| `0x0002` | TX frames submitted to HAL |
| `0x0003` | RX queue overflow |
| `0x0004` | TX queue overflow |
| `0x0005` | Dispatcher queue overflow |
| `0x0006` | Dropped frame: not Extended ID |
| `0x0007` | Dropped frame: foreign destination |
| `0x0008` | Dropped frame: non-COMMAND message type |
| `0x0009` | Dropped frame: invalid executor DLC |
| `0x000A` | TX mailbox guard timeout |
| `0x000B` | `HAL_CAN_AddTxMessage` error |
| `0x000C` | CAN error callback count |
| `0x000D` | CAN error-warning count |
| `0x000E` | CAN error-passive count |
| `0x000F` | CAN bus-off count |
| `0x0010` | Last HAL CAN error code |
| `0x0011` | Last CAN ESR register snapshot |
| `0x0012` | Application/domain queue overflow |

Дирижер обязан читать `0xF007` при вводе узла в работу, после recovery/discovery и при подозрении на деградацию шины. Формат метрик общий для Fluidics, Motion, Thermo и Photometer. Текущий промышленный baseline: `0xF007` остается common executor/CAN health (`0x0001..0x0012`), а доменные driver internals и raw snapshots не добавляются в `F007`.

#### 3.2.1.1. Диагностический boundary layer

Общий принцип DDS-240: промышленная диагностика определяется требованиями экосистемы, а не набором функций конкретной HAL-библиотеки.

Порядок построения диагностического слоя для любого Executor-периферийного модуля:

1. Сначала определить, какие состояния и отказы нужно объяснять на стенде, в сервисе и при recovery.
2. Для каждого состояния определить источник raw-фактов: HAL return status, HAL error function, peripheral register, RTOS API result, ISR-context check, внутренний resource-lock state или доменная проверка.
3. Реализовать boundary layer, который переводит raw-факты в локальный status enum, counters и `last_*` diagnostic fields.
4. Отдавать наружу агрегированные counters/status, а не прямой HAL-код как единственный контракт: common executor/CAN health через `GET_STATUS`, расширенный service context через future engineering diagnostics layer.
5. Raw HAL/register details сохранять как supporting detail (`last_hal_error`, `last_esr`, `last_spi_error` и т.п.), чтобы сервисная диагностика могла отличить аппаратный отказ от ошибки discipline/API usage.

Архитектурное правило:

```text
DDS-240 diagnostic requirements -> boundary status/counters -> raw HAL/RTOS/register sources
```

а не наоборот:

```text
HAL API list -> случайный набор diagnostic states
```

Пример для CAN:

```text
HAL_CAN_GetError(), CAN ESR, HAL callbacks
  -> CAN diagnostics counters
  -> common GET_STATUS metrics 0x0001..0x0012
```

Пример для SPI:

```text
HAL_SPI_Transmit/TransmitReceive status, HAL_SPI_GetError(),
osMutexAcquire result, ISR context check, chip-select discipline checks
  -> SpiBusStatus_t + SPI bus counters
  -> CAN_DIAG_BLOCK_* engineering diagnostics, not common F007
```

HAL слой является raw source. Executor boundary layer является промышленным контрактом диагностики.

HAL обычно сообщает только низкоуровневый факт (`HAL_OK`, `HAL_ERROR`, `HAL_BUSY`, `HAL_TIMEOUT` и peripheral-specific error flags). DDS-240 boundary layer обязан дополнить это состояниями, которых HAL не знает:

*   invalid logical device/channel/resource;
*   invalid API argument;
*   запрещенный вызов из ISR/callback context;
*   resource lock/mutex timeout;
*   queue overflow или software timer/resource provisioning fault;
*   нарушенная bus discipline, например wrong DLC для CAN или chip-select recovery для SPI;
*   domain-specific fault, например calibration invalid, saturation, underflow, sensor missing.

Такой подход обязателен для новых shared infrastructure layers (`can_transport`, `spi_bus`, future `i2c_bus`, `onewire_bus`, `adc_frontend` и т.п.). Он позволяет Дирижеру и сервисному инструменту видеть не только факт отказа периферии, но и класс причины: software/API misuse, RTOS/resource contention, transport/protocol fault, hardware peripheral fault или domain fault.

#### 3.2.1.2. Roadmap: read-only Engineering Diagnostics Layer

Расширенная доменная диагностика является отдельным этапом развития экосистемы, а не расширением `0xF007`.

Целевой сервисный слой:

*   `CAN_CMD_SRV_GET_DIAG_CAPS (0xF020)` - read-only discovery поддерживаемых диагностических блоков;
*   `CAN_CMD_SRV_GET_DIAG_BLOCK (0xF021)` - read-only snapshot одного advertised diagnostic block;
*   selectors `CAN_DIAG_BLOCK_*` определяются в `dds240_global_config.h`.

Правила слоя:

*   `GET_DIAG_CAPS` и `GET_DIAG_BLOCK` не запускают моторы, насосы, клапаны, нагреватели, свет, ADC scan или calibration;
*   не меняют mapping, calibration, runtime state, driver config и Flash;
*   поддержанный блок считается доступным только если исполнитель явно вернул его через `GET_DIAG_CAPS`;
*   нормальная recipe-логика Дирижера не зависит от driver internals из этого слоя;
*   инженерное ПО может читать эти snapshots для service/debug UI и прикладывать их к инженерному логу;
*   reset counters, active self-test, force/set operations и stimulation tools проектируются отдельными protected service actions, а не как часть read-only diagnostics.

Планируемые блоки по текущим исполнителям:

| Executor | Diagnostic blocks |
|:---------|:------------------|
| Motion | `MOTION_STATE`, `MOTION_QUEUE`, `MOTION_TMC`, `MOTION_LIMITS`, `MOTION_FAULTS` |
| Fluidics | `FLUIDICS_STATE`, `FLUIDICS_TIMERS`, `FLUIDICS_MAPPING`, `FLUIDICS_IO`, `FLUIDICS_FAULTS` |
| Thermo | `THERMO_SUMMARY`, `THERMO_1WIRE_SCAN`, `THERMO_CHANNEL_MAP`, `THERMO_RAW`, `THERMO_BUS` |
| Photometer | `PHOTOMETER_SUMMARY`, `PHOTOMETER_CALIBRATION`, `PHOTOMETER_ADC`, `PHOTOMETER_MCP`, `PHOTOMETER_SPI`, `PHOTOMETER_LIGHT` |

До реализации этого слоя действующим обязательным baseline остается `F007` common health плюс command lifecycle `ACK/DATA/DONE/NACK/timeout`.

Первый рабочий срез маршрутизации Host error -> executor source зафиксирован
для фотометра:
[`Diagnostics/Host_Error_Routing_Matrix.md`](Diagnostics/Host_Error_Routing_Matrix.md).
Документ намеренно ограничен `ERR_PHOT_* 0x50xx`, чтобы не смешивать разные
домены до поэтапной приемки.

### 3.2.2. Правила контроля `GET_STATUS` на стороне Дирижера
Счетчики `GET_STATUS` являются монотонными диагностическими счетчиками. Исполнитель только считает события и отдает снимок. Решение о деградации, retry, recovery или остановке сценария принимает Дирижер.

Дирижер хранит предыдущий успешный снимок для каждого Executor-узла и после каждого нового успешного `GET_STATUS` считает дельты:

```text
delta = current_value - previous_value
```

Для `uint32_t` счетчиков расчет дельты должен выполняться с учетом естественного переполнения `uint32_t`. Первый успешный `GET_STATUS` после старта, discovery или recovery считается baseline: Дирижер запоминает его без поднятия fault по старым значениям.

Рекомендуемые моменты опроса:

*   после `GET_DEVICE_INFO` при вводе узла в работу;
*   периодически в фоне, например раз в 1-5 секунд;
*   сразу после `ACK timeout`, `DONE timeout` или подозрительного `NACK`;
*   после `COMMIT`, `REBOOT`, `FACTORY_RESET`, смены NodeID и повторного discovery;
*   перед запуском критического сценария, если требуется чистый health-baseline.

`GET_STATUS` не заменяет timeout текущей команды. Он нужен для диагностики причины после события. Например, если команда получила `ACK timeout`, а следующий `GET_STATUS` отвечает и показывает `delta dropped_wrong_dlc > 0`, значит исполнитель жив, но команда была отброшена как невалидная транспортная оболочка.

### 3.2.3. Decision Matrix для Дирижера
Дирижер должен трактовать дельты метрик следующим образом:

| Метрика / группа | Типовая причина | Решение Дирижера |
|:-----------------|:----------------|:-----------------|
| `dropped_wrong_dlc > 0` | Ошибка packer/protocol boundary, кадр не `DLC=8` | Не ретраить тот же кадр. Зафиксировать software/protocol fault, проверить формирование Conductor -> Executor кадра. |
| `dropped_not_ext > 0` | Отправлен Standard ID или на шине чужой трафик | Проверить CAN packer и фильтрацию. Для собственных команд Дирижера - software fault. |
| `dropped_wrong_dst > 0` | Неверный NodeID, устаревший адрес после `SET_NODE_ID`, чужой трафик | Выполнить discovery, сверить NodeID/UID, обновить маршрутизацию. |
| `dropped_wrong_type > 0` | На Executor попали не `COMMAND` кадры | Проверить маршрутизацию, bridge/switch, packer message type. |
| `rx_queue_overflow > 0` | Transport task не успевает принять поток кадров | Снизить частоту команд, проверить нагрузку шины и приоритеты задач. |
| `dispatcher_queue_overflow > 0` | Dispatcher перегружен валидными командами | Снизить частоту команд к узлу, увеличить очередь/производительность, проверить сценарий. |
| `app_queue_overflow > 0` | Доменная задача не успевает принимать команды | Снизить частоту доменных команд, проверить выполнение длительных операций и размер очереди. |
| `tx_queue_overflow > 0` | Узел генерирует ответы быстрее, чем transport task передает | Проверить частоту запросов, DATA-ответы и состояние CAN TX. |
| `tx_mailbox_timeout > 0` | bxCAN mailbox долго не освобождается | Проверить ACK на шине, физику, терминаторы, загрузку шины, bus state. |
| `tx_hal_error > 0` | HAL отказал при постановке кадра в CAN TX | Читать `last_hal_error`/`last_esr`, выполнить recovery policy для узла. |
| `error_warning/passive > 0` | Деградация физического уровня CAN | Пометить узел/шину как degraded, проверить кабель, питание, скорость, терминаторы. |
| `bus_off_count > 0` | Тяжелая CAN-авария | Вывести узел из активного сценария, выполнить recovery/discovery после восстановления. |

Транспортные drops (`wrong_dlc`, `not_ext`, `wrong_dst`, `wrong_type`) не должны приводить к `NACK`: кадр не дошел до прикладной логики. Для текущей команды Дирижер увидит `ACK timeout`, а `GET_STATUS` используется для уточнения причины.

### 3.2.4. Реестр расхождений исполнителей (аудит 20.08.2026)
Сверка реальных реализаций Executor-плат выявила расхождения с каноническим
контрактом. Полная сводная CAN-матрица вынесена в
`CAN_TRANSPORT_AUDIT_MATRIX.md`; она является текущим рабочим источником для
транспортного выравнивания. Таблица ниже сохраняет общий реестр service/config
расхождений и не заменяет CAN-матрицу.

| № | Параметр | Канон (эталон) | Соответствует | Отклонение | Действие |
|:-:|----------|----------------|---------------|------------|----------|
| 1 | `SET_NODE_ID` payload-байт `new_id` | **Байт 2** (`device_id`/`sensor_id`), подтверждено `CONDUCTOR_INTEGRATION_GUIDE.md` и стендом Fluid | Thermo, Photometer, Motion refactored, Pumps | **Scanner**: читает байт 3 (`data[0]`) | Исправить Scanner на байт 2 |
| 2 | `SET_NODE_ID` commit-семантика | **RAM-only**; сохранение только через `F003 COMMIT` | Thermo, Photometer, Motion refactored, Pumps | **Scanner**: auto-commit во flash сразу | Исправить Scanner: убрать auto-commit |
| 3 | NACK при invalid `SET_NODE_ID` | **`CAN_ERR_INVALID_PARAM 0x0006`** (семантически корректно) | Thermo, Pumps (стенд PASS 05.08.2026) | Motion refactored: `CAN_ERR_UNKNOWN_CMD 0x0001` | Выровнять Motion refactored на `0x0006` |
| 4 | CAN hardware-фильтр | **§2.2 двухблочная система:** итоговая реализация сначала принимается на Heater/Cooler; bank0 = broadcast COMMAND, bank1 = direct COMMAND на **рантайм-адрес** `AppConfig_GetPerformerID()`, маска `(0x03FF<<19)\|(1<<2)`; переконфиг bank1 при `SET_NODE_ID` до `DONE`; **плюс** программная перевалидация в `task_can_handler` (IDE/dst/msg_type/DLC) с диагностикой | P/LLD имеют проверенные исходные паттерны аппаратного блока; остальные требуют выравнивания | Сначала довести и принять HC; затем все активные платы → `CAN_TRANSPORT_AUDIT_MATRIX.md` |
| 5 | TX source-адрес | **Рантайм** `AppConfig_GetPerformerID()` | Thermo, Photometer, Step motors, Pumps | **Scanner**: hardcoded | Исправить Scanner на рантайм |
| 6 | `SET_NODE_ID` transition | **ACK со старого NodeID, DONE с нового** — задокументировано в `CONDUCTOR_INTEGRATION_GUIDE.md`; Conductor обязан принимать оба адреса в транзакции | Pumps (стенд PASS), Photometer (стенд PASS) | — | Сохранять семантику во всех платах |
| 7 | app_flash паттерн | `AppConfig_t` + Magic `0x55AAEEFF` + CRC16 (Poly `0xA001`) + recursive mutex | Все платы | — | Единый паттерн сохраняется |
| 8 | Magic Key конфигурации | **`0x55AAEEFF`** (стандарт, §4.2) | Thermo, Scanner, Pumps, Motion refactored | **Photometer**: `0x50484F54` ("PHOT") + доп. поле `version` | Привести Photometer к `0x55AAEEFF` (поле `version` — допустимое расширение, но magic обязан быть единым) |
| 9 | `F004 GET_UID` DATA-фрейминг (12 Б) | **Фрагментация**: `seq=0x00` (без EOT) → `seq=0x81` (EOT на последнем), напр. через `CAN_SendDataFragmented`; строгая multi-frame семантика по `3_Application_Layer.md §3.2` | Photometer; LLD имеет fragmented helper, требуется сверка с общей sequence rule | **Scanner, Motion refactored** (тест-гайд `EXECUTOR_TESTING_GUIDE.md` §8.3): два независимых одиночных DATA с `seq=0x80` | Исправить Scanner и Motion refactored; подтвердить LLD и сначала реализовать/принять HC helper |

**Канонические правила для новой реализации (в т.ч. LLD):**
- `new_id` принимается из байта 2 payload.
- Валидация `new_id`: `0x02..0x7F`, исключая `0x10` (Conductor).
- Изменение адреса — RAM-only, применяется до отправки `DONE` (переход `ACK` со старого / `DONE` с нового адреса).
- Транспорт: **двухблочная система фильтрации по §2.2** (аппаратный блок: 2 банка — bank0 = broadcast COMMAND, bank1 = direct COMMAND на рантайм-адрес, маска `(0x03FF<<19)|(1<<2)`; программный блок: перевалидация IDE/dst/msg_type/DLC в `task_can_handler` с диагностикой); TX source-адрес из рантайма.
- NACK невалидного `SET_NODE_ID`: `CAN_ERR_INVALID_PARAM (0x0006)`.
- **Наименования полей/API конфигурации** (уточнение 03.08.2026): у плат встречаются три вариации — `performer_id` + `AppConfig_Get/SetPerformerID` (Thermo, Photometer, Pumps), `node_id` + `AppConfig_Get/SetNodeID` (Scanner), расширенная `version` (Photometer). Единый канон: **`performer_id`** + **`AppConfig_Get/SetPerformerID`**, без отдельного поля `version` (при необходимости версионирование layout — через выделение резервных байт). Переименование у Scanner — желательно, не блокирует.

### 3.2.5. План выравнивания исполнителей
Управляемый чеклист работ по приведению плат к канону (детали расхождений — в реестре §3.2.4). Правки вносятся по каждой плате отдельно; после внесения и проверки — отметка статуса.

**Scanner (0x60):** service/config-правки зафиксированы 03.08.2026, но текущий
CAN transport audit остаётся открытым
- [x] `SET_NODE_ID`: читать `new_id` из байта 2 payload (сейчас — байт 3, `data[0]`)
- [x] `SET_NODE_ID`: убрать auto-commit — только RAM, сохранение через `F003 COMMIT`
- [x] TX source: рантайм `AppConfig_GetPerformerID()` (сейчас hardcoded)
- [ ] CAN-фильтр: привести к §2.2 двухблочной системе (2 банка, bank1 = рантайм-адрес, переконфиг при `SET_NODE_ID`, плюс программная перевалидация) — переведён на permissive 03.08.2026, требуется канон §2.2
- [x] (желательно) `node_id` → `performer_id`, API `Get/SetNodeID` → `Get/SetPerformerID`
- [ ] `F004 GET_UID` фрейминг: фрагментация `seq=0x00/0x81` (сейчас два DATA с `0x80`) — реестр строка 9

**Motion refactored (0x20):**
- [ ] `F004 GET_UID` фрейминг: фрагментация `seq=0x00/0x81` (документированный пример в `EXECUTOR_TESTING_GUIDE.md` §8.3 показывает `0x80/0x80`) — реестр строка 9
- [ ] CAN transport: hardware filter, `AutoRetransmission`, diagnostics и queue/error handling выровнять по принятому Heater/Cooler reference

**Pumps (0x30):** аппаратный блок фильтра проверен на стенде 05.08.2026 и
используется как исходный паттерн; полный CAN-профиль выравнивается по
Heater/Cooler после его приёмки
- [x] NACK при invalid `SET_NODE_ID`: `CAN_ERR_INVALID_PARAM 0x0006` (было `CAN_ERR_UNKNOWN_CMD 0x0001`)
- [x] CAN-фильтр: §2.2 двухблочная система (2 банка, bank1 = рантайм-адрес, переконфиг при `SET_NODE_ID` до `DONE`; программная перевалидация в `task_can_handler` присутствует) — исходный аппаратный блок
- [ ] HAL CAN-профиль: `AutoRetransmission = ENABLE` (в текущем исходнике Pumps установлено `DISABLE`)
- [ ] Подготовка TX-кадра: обнулять весь `CanTxFrame_t`, включая `CAN_TxHeaderTypeDef`, перед заполнением
- [ ] Framing многофреймовых DATA: не маркировать каждый кадр как `0x80`; для `F001/F004` использовать общий DATA sequence rule
- [x] Регрессия на стенде: прямой/broadcast `F001`/`F007` к 0x30, чужой `dst=0x50` (тишина), `SET_NODE_ID 0x30↔0x32` (ACK со старого, DONE с нового адреса, старый адрес после перехода молчит), NACK-матрица (`0x00`/`0x01`/`0x10`/`0x80` → `0x0006`), bus errors 0. При рефакторинге фильтров был потерян `HAL_CAN_Start` — восстановлен (коммит `3113620`)

**Heater/Cooler (0x80):** целевой CAN transport reference; реализация ещё не
принята. Выполнить локальный чеклист §11 и стендовую регрессию до переноса
требований в остальные активные Executor.
- [x] RX callback FIFO0, wrapper task и учет RX/TX/Dispatcher queue overflow
- [ ] Два filter bank с runtime address и update до `DONE`
- [~] software re-validation и базовый diagnostics snapshot готовы; transport
      drop counters, mailbox/HAL errors и F007 packing открыты
- [ ] F001/F004/F007 fragmentation, watchdog/safe-state и CAN bench

**Step motors refactored (0x20):**
- [ ] NACK при invalid `SET_NODE_ID`: `CAN_ERR_INVALID_PARAM 0x0006` (сейчас `CAN_ERR_UNKNOWN_CMD 0x0001`)
- [ ] Остальной CAN transport выровнять по Heater/Cooler reference

`STM32F103_step_motors` без суффикса `refactored` — legacy/archive и в план
выравнивания не входит.

**Photometer (0x50):**
- [ ] Magic Key: `0x55AAEEFF` (сейчас `0x50484F54` "PHOT"); поле `version` — допустимое расширение, оставить

**Thermo (0x40):** доменный и service-паттерн сохранён, но транспорт не
считается эталоном; hardware filter, profile и diagnostics выровнять по
Heater/Cooler после его приёмки.

**LLD (0x70):** Stage 6 (app_flash, `SET_NODE_ID`/`COMMIT`/`FACTORY_RESET`)
реализован по канону; runtime filter и fragmentation используются как исходные
CAN-блоки, полный транспорт выравнивается по Heater/Cooler.

**Общее:**
- [ ] После каждой правки — сверка по §6 «Регрессионная сверка протокола» (NodeID, команды, NACK, ACK/DONE transition)

### 3.2.6. Доменный статус Heater/Cooler `0x0810`

Семантика принята 24.09.2026. Это доменный статус, отдельный от сервисного F007.
Шесть байт данных канала: `channel:u8`, `duty_applied:u8`,
`feedback_mV:u16 LE`, `fault_flags:u8`, `state:u8`.

| Поле | Значение |
| --- | --- |
| channel | 0..3, общий логический номер канала |
| duty_applied | Пельтье: применённый duty 0..100; выключенный канал — 0. SSR: 0/100 означает OFF/ON, а не PWM |
| feedback_mV | Измерение шунта Пельтье; 0xFFFF — измерение недоступно или отсутствует |
| fault_flags | Бит 0 (0x01) — RES fault; бит 1 (0x02) — ошибка ADC; бит 2 (0x04) — ошибка запуска PWM; остальные биты зарезервированы, передаются нулями |
| state | 0 — выключен; 1 — разрешён; 2 — заблокирован неисправностью |

Разрешённый канал Пельтье может иметь duty=0. Отсутствие ADC у SSR не является
неисправностью: feedback=0xFFFF без установки ADC fault по этой причине.
Недоступное измерение не подменяется нулём. Duty/SSR ON описывают управляющий
выход, а не подтверждают фактическую мощность или исправность нагрузки.
Поле state не является состоянием температурного регулирования Дирижёра.
Новые значения синхронизируются через dds240_global_config.h и локальные
заголовки; приёмка ответа и его обработки Дирижёром выполняется отдельно.

### 3.2.7. Последнее успешное измерение: общий паттерн исполнителей

Согласовано 30.09.2026. Сначала реализуется и принимается в Heater/Cooler,
затем переносится в Thermo. Это целевое поведение, ещё не реализованное
в Thermo: там ошибка немедленно инвалидирует значение, запрос сокращает idle.

- Исполнитель обновляет измерения независимо от запросов. Результаты по CAN
  выдаёт по запросу Дирижёра; запрос не запускает преобразование и не меняет
  расписание измерений.
- Хранит последний полный успешный результат, время этого измерения и
  отдельно исход последней завершённой попытки обновления.
- Ошибка обновления не стирает успешное измерение и не обновляет его время.
- По запросу выдаёт результат только при возрасте меньше допустимого срока.
  При истечении срока или отсутствии результата сообщает недоступность
  по контракту конкретной команды. Успешное измерение восстанавливает данные.
- Периоды измерений, запросов и допустимый возраст определяются для каждого
  устройства по требованиям применения. Общим является поведение.
- Реакция силовых выходов и latch на отказ измерений задаются отдельно.

Для HC предварительно сохраняются 100 мс между попытками и срок 300 мс.
Это не нормативные значения и не подтверждённые требования быстрой защиты.
Числовое feedback в 0810 означает последнее успешное измерение моложе
300 мс, а не преобразование в момент запроса. Единичный отказ обновления
при ещё пригодной паре не устанавливает ADC bit ответа. До первого результата
и завершения попытки: 0xFFFF без ADC bit; при отказе без успешной пары или
истечении срока: 0xFFFF и ADC bit 0x02. Для SSR: 0xFFFF без ADC bit.
Диагностический ADC bit ответа не меняет latch/state/duty: state=2 означает
фактическую блокировку выхода. Формат шести байт сохраняется. Согласование
периода опроса Дирижёра и окончательного допустимого возраста ещё не завершено.

Референс модели «значение/качество/время»: OPC UA Part 4 §7.11
(https://reference.opcfoundation.org/specs/OPC-10000-4/7.11), Part 8 §7.3.2
(https://reference.opcfoundation.org/specs/OPC-10000-8/7.3.2).
Окно пригодности и формат DDS-240 — наш контракт, не реализация OPC UA
и не требование этих стандартов скрывать ошибки обновления.

### 3.2.8. Восстановление измерений HC/Thermo под управлением Дирижёра

Согласовано 30.09.2026; целевая политика Дирижёра, реализация и приёмка
этим решением не объявляются завершёнными.

- Ошибка/устаревание измерений является диагностикой исполнителя. Для ADC
  HC она сама не отключает выходы и не создаёт аварийную блокировку.
- Дирижёр отключает зависимые силовые каналы командами и контролирует
  завершение, продолжая опрос измерений. Для Thermo зависимые выходы
  определяются по карте зон и находятся на силовом исполнителе HC.
- После восстановления пригодных данных Дирижёр явно разрешает повторное
  включение требуемых каналов с учётом остальных блокирующих неисправностей.
- После ограниченного числа неуспешных попыток получить данные Дирижёр
  перезапускает проблемный измерительный узел через F002. До возобновления
  работы проверяет доступность узла и пригодность измерений.
- Попытки перезапуска ограничены. Исчерпание восстановления приводит к
  аварийному останову системы Дирижёром и уведомлению хоста EMERGENCY STOP
  с причиной и идентификатором проблемной платы.

Начальная ошибка измерения не равна системному аварийному останову.
Существующие RES/watchdog и аварийные пути сохраняются. Временные параметры,
лимиты, реакция на отсутствие подтверждения команд и wire-формат уведомления
хоста подлежат отдельной детализации в Дирижёре. Форматы ответов исполнителей
этот раздел не меняет. См. отчёт Heater/Cooler §35.23 и отчёт Thermo §33.12.

### 3.2.9. Компактный идентификатор DS18B20 и привязка к зоне

Согласовано 01.10.2026. Статус: **целевое решение, код и приёмка ещё не
выполнены**. Этот раздел задаёт новую редакцию успешных ответов F102/F104;
существующая прошивка Thermo и Studio пока используют прежние два DATA
с индексом и полным ROM. До согласованного перехода старый формат остаётся
фактическим. Детали пустого канала и определения версии перечислены ниже
как открытые решения, поэтому миграцию нельзя считать готовой к внедрению.

#### Представление идентификатора

ROM DS18B20 состоит из family code 0x28, 48-битного серийного номера и CRC8.
CRC вычисляется по первым семи байтам. Источник:
[DS18B20 datasheet, 64-Bit Lasered ROM Code](https://www.analog.com/media/en/technical-documentation/data-sheets/DS18B20.pdf).

Thermo проверяет семейство и исходный ROM CRC на стороне 1-Wire, затем
передаёт все шесть байтов серийного номера. Для валидных ROM семейства 0x28
это обратимое представление: дополнительных коллизий относительно полного
ROM не возникает. Произвольное усечение серийного номера или замена хешем
не применяются. CRC служит обнаружению ошибок, не абсолютной гарантией
целостности или подлинности датчика.

```text
ROM[0]    = 0x28
ROM[1..6] = S0 S1 S2 S3 S4 S5
ROM[7]    = CRC8(ROM[0..6])

Компактный идентификатор = S0 S1 S2 S3 S4 S5
```

Порядок байтов сохраняется как в массиве rom_code[1..6]. Это массив байтов,
а не число с новым порядком endian. При восстановлении полный ROM получают
добавлением 0x28 в начало и вычислением CRC8; восстановленный CRC не заменяет
проверку исходного ROM, полученного по 1-Wire. Thermo сохраняет полный ROM
для Match ROM и существующей таблицы Flash. Новая таблица преобразования
идентификаторов и изменение Flash layout этим решением не требуются.

#### Целевые ответы F102 и F104

| Команда | Selector запроса | Смысл шести байтов ответа |
|---|---|---|
| F102 GET_PHYS_ID | Физический индекс после F101 | Серийный номер обнаруженного датчика |
| F104 GET_CHANNEL_MAP | Логический канал 0..7 | Серийный номер датчика, привязанного к каналу |

При успешном чтении валидного идентификатора:

```text
ACK(command)
DATA: 02 80 S0 S1 S2 S3 S4 S5
DONE(command, requested_index_or_channel)
```

Extended CAN ID, RTR=DATA, DLC=8 и адресация сохраняются. DATA содержит
subtype=0x02, sequence_info=0x80 и шесть байтов идентификатора; номер канала,
family и ROM CRC в DATA не входят. Привязка DATA к запрошенному selector
берётся из активной транзакции; DONE повторяет selector. Получатель должен
проверять контекст и соответствие DONE запросу. Два неразличимых чтения ROM
к одному узлу одновременно недопустимы. EOT завершает идентификатор,
успех операции подтверждается DONE. Ошибки не подменяются фиктивным ID.

F102 обращается к временному физическому индексу списка обнаружения,
F104 — к постоянному логическому каналу. Эти пространства не смешиваются.
F104 возвращает привязку, а не доказательство текущего присутствия датчика
на шине. Для обнаружения нового непривязанного датчика нужен F101/F102;
одного чтения F104 недостаточно.

F103/F105 пока сохраняют запись полного ROM двумя командными кадрами.
Их сокращение не согласовано. Новые форматы чтения не меняют F001/F004,
GET_TEMP/GET_ALL, число каналов, температурные единицы, NACK namespace или
18 метрик F007. Устранение фрагментации ROM не означает устранения всех
многокадровых ответов Thermo.

#### Ответственность за назначение зон

Thermo владеет связью «логический канал → полный ROM». Дирижёр владеет
связью «зона → NodeID Thermo/канал» и должен проверять идентичность датчика
по утверждённой конфигурации. Компактный идентификатор нужен для обнаружения
замены; штатное регулирование продолжает использовать канал и температуру.

Текущая карта H723: ch0 — диск образцов, ch1 — реагенты 1, ch2 — реагенты 2,
ch3 — стекло сканера (system_mapping.h; номера зон 1..4). Произвольная
запись ROM через Studio не меняет эту карту в Дирижёре. Каналы 4..7 этим
решением не получают новых назначений.

Целевой процесс: обнаружить новый идентификатор → физически определить
датчик → назначить зону через соответствующий канал → сохранить и
подтвердить привязку → разрешить использование в регулировании.
Замена датчика требует подтверждения нового идентификатора для прежней
зоны. Неподтверждённая привязка не должна давать допуск к регулированию
затронутой зоны. Новый непривязанный датчик не назначается автоматически
вместо пропавшего. Совпадение ID с таблицей не выявляет физическую перестановку
датчиков без изменения ROM; нужна проверка монтажа/обслуживания.

#### Открытые решения и переход

**Уточнение 01.10.2026 после реализации Thermo:** первые два вопроса списка
ниже закрыты. Пустая привязка F104 даёт ACK → NACK
CAN_ERR_THERMO_SENSOR_NOT_FOUND (0xE401), без DATA/DONE. Некорректный непустой
ROM даёт E400, недопустимый номер канала — 0002. Пользователь выбрал
последовательный рефакторинг Thermo, затем Studio/Дирижёра на единый новый
контракт без параллельной поддержки старого разбора и версионного ветвления.
Thermo реализован, чистая сборка после корректировки F101 подтверждена
пользователем (BUILD); стенд и интеграция не выполнены. Старые потребители
двух DATA ещё не адаптированы. Начальное указание «код не выполнен» выше
относится к моменту принятия решения; подробности — отчёт Thermo §33.16.
Первоначальные вопросы ниже сохранены как история, остальные задачи открыты.

- Представление пустой привязки F104: выбрать явный статус/ошибку или другой
  однозначный контракт. Шесть FF или шесть 00 нельзя объявлять пустым ID без
  обоснованного резервирования; исходные восемь FF в Flash — отдельный sentinel.
  Окончательный wire-ответ для пустого канала ещё не согласован.
- Выбрать способ явного определения редакции F102/F104 (версия/возможность
  либо отдельные команды) и поведение старых клиентов. Конкретные номера
  версий, capability и новых команд пока не назначены. DLC=8 одинаков у
  обеих редакций; угадывать формат по данным ROM недопустимо.
- Определить хранение утверждённой конфигурации в Дирижёре, процедуру её
  изменения, точки проверки, сообщения хосту и запрет конфликтующих
  сервисных изменений при работающем регулировании. Один F003 сохраняет
  таблицу Thermo, но сам по себе не подтверждает назначение зоны в Дирижёре.
- Обновить Thermo, парсеры Studio и сервисный приём Дирижёра согласованно.
  Studio должна читать одиночный ID, восстанавливать ROM для существующих
  F103/F105 и показывать отличие RAM-настройки от сохранённой/утверждённой.
- Проверить byte-exact round trip валидного ROM, CRC/family rejection,
  F102/F104 и selector/DONE, пустые и неверные каналы, совместимость редакций,
  обнаружение замены и запрет допуска до подтверждения. Испытания выполняются
  после реализации; текущая запись не является результатом тестирования.

### 3.3. Адреса узлов (Node Address)

*   `0x10`: Conductor (Дирижер)
*   `0x20`: Motion Controller (Моторы)
*   `0x30`: Pump/Valve Controller (Помпы/Клапаны)
*   `0x40`: Thermo Controller (Термодатчики)
*   `0x50`: Photometer Controller (Фотометр)
*   `0x60`: Scanner Controller (Сканер штрихкодов)
*   `0x70`: LLD Controller (Детектор уровня жидкости)
*   `0x80`: Heater/Cooler Controller (Плата нагрева/охлаждения)
*   `0x90`: Sensor Controller (Оптические датчики и герконы); семейство `0x90–0x9F`, назначено 13.10.2026.

> Полный перечень адресов и команд — канонический источник `dds240_global_config.h`.

### 3.4. Типы устройств в `GET_DEVICE_INFO`
Эти значения передаются в payload ответа `0xF001` и не являются CAN NodeID.
*   `0x01`: Motion Controller.
*   `0x02`: Thermo Controller.
*   `0x03`: Fluidic Controller.
*   `0x04`: Photometer Controller.
*   `0x05`: Scanner Controller.
*   `0x06`: LLD Controller.
*   `0x07`: Heater/Cooler Controller.
*   `0x08`: Sensor Controller (оптические датчики и герконы).

### 3.5. Перспективные common layers
Перспективная систематизация общих Executor-слоев вынесена в конец документа, раздел 7. Это сделано намеренно: раздел 3 фиксирует текущий обязательный service-layer baseline, а интеграционный roadmap не должен восприниматься как новое требование к одной плате посреди refactoring pass.

### 3.6. Инвентаризация системы (Board Inventory) и правило 100%

**Правило 100% (обязательное, промышленная эксплуатация):** прибор считается
инициализированным и готовым к работе **только** при наличии 100% штатного
состава плат-исполнителей. Если хотя бы одна плата, датчик или канал не
обнаружен — прибор неработоспособен (`HOST_ERR_NOT_INIT` / `HOST_ERR_NODE_LOST`).

**Уровни глубины проверки:**

*   **Уровень 1 — плата (текущая реализация):** узел прошёл service chain
    `F001 -> F004 -> F007` до `READY`, `device_type` из `F001` совпал с
    ожидаемым по §3.4, число каналов (`channel_count`) не меньше заявленного
    в манифесте.
*   **Уровень 2 — канал (следующий этап, поэтапно по мере готовности):**
    реальная валидность каждого канала с максимально возможной глубиной
    для типа платы:
    *   Thermo — все каналы отвечают валидной температурой (диапазон DS18B20);
    *   Photometer — АЦП-измерение по всем каналам;
    *   Fluidic — самотест инициализации GPIO-пинов (`SELF_TEST`), обратной
        связи от исполнительных механизмов нет;
    *   Scanner — проверка `SSI over UART`;
    *   Motion — по согласованию (статусы/инициализация).
    *   Heater/Cooler — канальный самотёст `0x0804 CHANNEL_SELF_TEST`:
        проверка safe-state полярности, диагностический PWM duty с проверкой
        ADC-фидбэка в ожидаемой полосе, `fault_flags`. **Контракт уровня 2
        подготовлен; реализация запланирована позже** — до внедрения плата
        участвует в инвентаризации только на Уровне 1.

**Манифест штатного состава (справочный состав прибора):**

| NodeID | Плата | device_type (F001) | channel_count (мин.) | Статус |
|:-------|:------|:--------------------|:----------------------|:-------|
| `0x20` | Motion Controller | `0x01` | 8 | в манифесте |
| `0x30` | Pump/Valve (Fluidic) | `0x03` | 16 (13 насосов + 3 клапана) | в манифесте |
| `0x40` | Thermo Controller | `0x02` | 4 | в манифесте |
| `0x50` | Photometer Controller | `0x04` | 8 | в манифесте |
| `0x60` | Scanner Controller | `0x05` | 1 | добавляется при интеграции |
| `0x70` | LLD Controller | `0x06` | — | добавляется при интеграции |
| `0x80` | Heater/Cooler Controller | `0x07` | 4 | добавляется при интеграции |

> Примечание: Thermo в `F001` сообщает `channel_count=8` (максимум DS18B20 на
> шине), при этом штатный состав прибора — 4 датчика. Требование манифеста для
> Thermo = 4; контроль фактического наличия каждого из 4 датчиков — уровень 2
> (валидные температуры по каналам).

**Требования к Дирижеру (инвентаризация):**

*   Дирижер хранит манифест штатного состава и проверяет его при `INIT`
    **безусловно**; `modules_mask` из команды `INIT` не влияет на комплектность
    (маска используется только для фильтрации шагов рецепта).
*   Авто-INIT при старте («boot INIT») выполняет ту же проверку: полный состав —
    автоматический переход в `READY`; неполный — прибор остаётся в
    `NOT_INIT`/ошибке с перечислением недостающего.
*   При неполном составе Дирижер возвращает список недостающих узлов/каналов
    (диагностика, `GET_STATUS`), например `REQUIRED NODES MISSING: 0x30 0x50`.
*   Манифест расширяется добавлением строки без изменения механики: после
    интеграции Scanner/LLD состав дополняется соответствующими записями.

**Согласованность `device_type`:** контракт типов — §3.4; отклонения реализации
исполнителей фиксируются в реестре §3.2.4. Остаточные локальные константы,
дублирующие NodeID как DeviceType (например `CAN_DEVICE_TYPE_MOTOR=0x20` в
`app_config.h` Motion), подлежат удалению — фактический `F001` платы уже
соответствует канону (`device_type=0x01`).

### 3.7. Runtime-надзор (Cyclic Health Supervision)

**Уточнение 06.10.2026:** общая система параметров фонового режима и
обсуждённые стартовые значения собраны в §3.7.1 ниже. Периоды 2 с,
критерии потери и окно 10 с в историческом описании этого раздела не являются
утверждёнными значениями нового общего профиля. Реализация и согласование
реакций на отказ остаются отдельными этапами.

Прибор в работе обязан непрерывно контролировать состав и исправность устройств
по правилу 100% (§3.6). Надзор действует всегда, в том числе между командами,
и опирается на **циклические проверки** узлов.

*   **Циклические проверки:** Дирижер периодически опрашивает узлы штатного
    состава. Эталон реализации — циклическая проверка термодатчиков
    (`0x9010 GET_ALL`, период 2 с): данные по каналам + валидность каждой
    температуры служат признаком исправности платы. Периодический `GET_STATUS`
    (метрики, дельты) — по правилам §3.2.2.
*   **Обнаружение потери:** узел считается потерянным, если
    `now - last_seen_ms > T_LOST` (термо — 3 промаха его 2-секундного опроса,
    остальные узлы — 3 с) либо канал 2 раза подряд невалиден. Одиночный сбой
    кадра не является потерей (анти-дребезг).
*   **Действия при потере во время исполнения рецепта:**
    1.  fail-safe остановка исполнителей: `MOTOR_STOP 0x0104` (0x20),
        `PUMP_STOP 0x0203` + `VALVE_CLOSE 0x0205` (0x30);
    2.  прерывание активного рецепта с инвалидацией результата (частичные
        данные не выдаются — целостность измерения);
    3.  установка `HOST_ERR_NODE_LOST`: система в состоянии ошибки, новые
        команды заблокированы до восстановления.
*   **Действия при потере в простое:** на второй подряд промах — `HOST_ERR_NODE_LOST`;
    `GET_STATUS` показывает код ошибки и список пропавших узлов.
*   **Восстановление:** только явное действие оператора — устранение
    неисправности, затем `EMERGENCY_STOP` (снятие latch) и `INIT` с полной
    проверкой манифеста и текущей глубиной проверки. Автозапуск в потенциально
    небезопасное состояние запрещён.
*   **Перспектива (унификация цикличных команд):** отдельный слой циклических
    команд всех типов с единым форматом (период, владелец TX, эксклюзивность
    узла/роутер-гейт, дедлайн ответа, признак валидности). Циклическая проверка
    термо станет его частным случаем; последующие платы (Photometer АЦП,
    Fluidic `SELF_TEST`, Scanner SSI) подключаются к слою без дублирования
    механики.

**Уточнение roadmap от 30.09.2026:** согласовано выделение единого фонового
контроля Дирижёра, независимого от поступления Host-команд, с расписанием
для каждого исполнителя и разнесением запросов по времени. Первым переносится
опрос Thermo. Общие транзакции, маршрутизация и транспортные CAN/USB задачи
сохраняются; повторная реализация запрета Host-команд при recovery не нужна.
Отдельная RTOS-задача/очередь событий остаётся вариантом для проектирования.
Это план оптимизации, не подтверждение готовности runtime-надзора.

Объём, найденные ограничения TX и уточнение сценария восстановления Thermo
записаны в [отчёте Дирижёра, §10](Conductor/Report_20260505_Conductor_Refactoring.md),
шаги — в [плане Дирижёра](Conductor/Implementation_Plan_20260505_Conductor_Refactoring.md).
До реализации требуется согласовать описанные выше правила потери узла и
операторского восстановления с предварительным окном восстановления измерений
10 с. Нельзя переносить прежнее требование отдельного отключения HC из §3.2.8
на уточнённый сценарий Thermo: в этом окне сохраняется последнее задание HC,
при неуспехе выполняется общий останов. Допустимость окна на силовом стенде
ещё не подтверждена; существующие аварийные защиты и latch не отменяются.

### 3.7.1. Общий фоновый режим исполнителей и Дирижёра — 06.10.2026

Область — вся экосистема и исполнители с похожим функционалом.
Каноническая запись обсуждения находится в этом разделе; документы отдельных
плат описывают профиль и реализацию. Порядок работы: общая система параметров
→ согласование значений → поэтапное применение к конкретным платам.

**Статусы:** AGREED — согласованный принцип; PROPOSED — предложенное стартовое
значение, требующее согласования и проверки. Наличие записи в стандарте не
означает CODE, BUILD или BENCH. Числа ниже не перенесены в firmware или
`dds240_global_config.h` этим документированием.

#### Согласованная основа (AGREED)

- Исполнитель с фоновыми измерениями самостоятельно обновляет кеш и
  проверяет пригодность результата по локальному времени. Дирижёр опрашивает
  его по независимому расписанию. GET кешированных данных не запускает
  измерение и не меняет его период; явные команды измерения/scan имеют свой контракт.
- Дирижёр контролирует ответы, состав ожидаемых каналов и недоступность данных.
  Частичный GET_ALL с DONE не подтверждает исправность всех требуемых каналов.
  Одинаковое численное значение температуры не означает отсутствие обновления;
  повтор GET до обновления кеша не равен новой попытке измерения.
- Фоновый контроль выполняется адресными запросами к платам с разнесением
  по времени. Ежесекундная широковещательная рассылка этим решением не вводится.
- Для похожего функционала унифицируются смысл параметров и механизм работы.
  **Период внутреннего обновления и допустимый возраст данных задаются профилем
  исполнителя**, исходя из особенностей измерения и требуемого времени реакции.
  Различие датчиков само по себе не заменяет обоснования периода.
- Общий период опроса Дирижёром — отдельный параметр. Он не требует одинаковых
  периодов измерения, совпадения фаз или общего внешнего источника времени.
- Фоновый контроль должен сосуществовать с командами управления анализатором;
  его нагрузка и задержки должны учитываться. Конкретные правила планирования
  и бюджет ниже пока предлагаются для реализации и проверки.

#### Предлагаемый общий стартовый профиль (PROPOSED)

| Параметр | Значение | Область и точка отсчёта |
|---|---:|---|
| Период основного фонового опроса | 1000 мс на плату | Целевой период адресного контроля; одинаковый default для плат |
| Период расширенной диагностики F007 | 10000 мс | На плату, дополнительно при проблеме; отдельный тип запроса |
| Таймаут ACK | 100 мс | От фактической отправки команды, не от постановки в очередь |
| Таймаут завершения фонового чтения | 1000 мс | От той же отправки, включая ожидание ACK; терминальный DONE/NACK |
| Интервал повторных проверок | 1000 мс | Между началами запросов; без наложения незавершённых повторов |
| Повторные проверки после первого отказа | 3 | Дополнительные проверки, не число физических измерений |
| Лимит перезапусков | 1 попытка F002 | На эпизод восстановления и только при допустимости reset |
| Ожидание готовности после перезапуска | До 5000 мс | Окно доступности и пригодных данных; точку начала связать с контрактом F002 при реализации |
| Общий бюджет восстановления | 15000 мс | От первого выявленного отказа; повторы и reboot не продлевают бюджет |
| Бюджет фонового CAN-трафика | До 5% пропускной способности | На весь фон системы, включая запросы, все ответы, повторы и восстановление |

1000 мс завершения относится к чтению кешированных данных/статуса.
Движение, scan, активное измерение и другие длительные команды имеют
собственные сроки. NACK завершает транзакцию, но означает неуспех запроса;
после NACK ожидание DONE не продолжается.

15000 мс — новое предложение общего бюджета вместо ранее обсуждавшихся
10 с, а не утверждённое безопасное время работы без данных. Оно предусматривает
место для повторных проверок, F002 и ожидания готовности; расчёт всей цепочки
и допустимость задержки реакции требуют проверки по профилям и состояниям
анализатора. Немедленные аварийные действия не ждут исчерпания этого бюджета.

#### Профили фоновых измерений

| Профиль | Период попыток | Допустимый возраст | Статус |
|---|---:|---:|---|
| HC, ADC | 100 мс | <300 мс | Существующая реализация; не общий норматив и не доказательство времени защиты |
| Thermo, DS18B20 | 3000 мс | <9000 мс | T14/T13 внесены пользователем, BUILD; BENCH pending. Уточнение 06.10.2026, отчёт Thermo §33.37 |
| Другие исполнители | По функциональному профилю | Если есть кеш измерений | Значения ещё не назначены |

Timeout преобразования Thermo остаётся 800 мс в текущем коде. В T14
реализованы первая попытка сразу, учёт неудачного запуска в расписании,
отсчёт от фактической попытки без серии catch-up после задержки и одна
команда между проверками срока. Пользователь подтвердил чистую сборку;
статическая сверка и модель рабочих helpers пройдены, аппаратная приёмка открыта.
Общие предложенные числа Дирижёра этим подтверждением не утверждаются.
Период контроля 1000 мс не задаёт частоту контуров регулирования или
синхронных измерительных операций: для них нужен отдельный профиль.

#### Планирование и совместимость с управлением (PROPOSED)

- Приоритет отправки: аварийные команды → команды текущих операций → фон.
  Это требование к планировщику, не утверждение о существующих CAN ID,
  аппаратном арбитраже или уже реализованном вытеснении.
- При занятом транспорте фоновый запрос откладывается; пропущенные опросы
  не накапливаются и не отправляются догоняющей серией.
- Не более одной активной фоновой транзакции на плату. Ожидание ответа
  не должно блокировать Дирижёр и другие разрешённые команды. Совместимость
  с управляющими транзакциями и корреляцию ответов проверить отдельно.
- Таймаут ответа начинается после отправки. Задержка локальной очереди
  учитывается как просрочка контроля, а не как отсутствие ответа исполнителя.
  Бесконечное откладывание недопустимо; предельная просрочка и реакция пока OPEN.
- Разнесение запросов не резервирует CAN: 125 мс при восьми платах — только
  пример равномерного распределения целевого секундного опроса.
- 5% учитывают весь обмен, а не только кадры запросов. Способ измерения,
  окно усреднения и допустимые всплески ещё OPEN; ограничение без этих
  определений не считается реализованным. Требуется проверка под нагрузкой.
- F007 раз в 10 с дополняет основной контроль. Команду основного контроля
  выбирают по профилю платы; если она совпадает с диагностикой, запросы
  не дублируют автоматически. Состав запросов по всем платам ещё OPEN.

#### Восстановление и следующие проверки

Общее направление: штатный контроль → ограниченные повторные проверки →
F002 при допустимости reset → проверка доступности и нужных данных →
окончательный отказ при неуспехе. Конкретная реакция определяется системной
политикой и состоянием анализатора; штатные защиты и latch сохраняются.
Для уточнённого сценария Thermo сохраняется описанная выше граница с HC;
предложение 15 с не расширяет автоматически допустимое окно сохранения мощности.

Перед реализацией нужны согласование предложенных чисел, таблица основных
запросов и критериев полноты по платам, правила допустимости reset, проверка
согласованности таймаутов/бюджета и порога просрочки. При проверке нужны
нагрузка от команд управления, отсутствие голодания фона, таймауты после TX,
частичные ответы, повторы и восстановление. Модель/сборка и аппаратная приёмка
фиксируются отдельно. Новая RTOS-задача или отдельный MCU не утверждены.

---

## 4. Энергонезависимая память (Flash)

### 4.1. Размещение
Использование **последней страницы** Flash-памяти МК (например, Page 63 для STM32F103C8).

Последняя страница Flash, используемая под конфигурацию, должна быть исключена из области приложения в linker script или зарезервирована отдельной секцией. `COMMIT` не должен иметь возможности стереть исполняемый код.

Для STM32F103C8 с 64K Flash и конфигурацией на `0x0800FC00` область приложения в linker script должна заканчиваться до последней страницы, например `FLASH LENGTH = 63K`. Аналогичное правило применяется ко всем Executor-платам: адрес конфигурации, erase page/sector и linker memory map должны быть согласованы в документации и в проекте.

### 4.2. Целостность данных
*   **Magic Key**: Проверка `0x55AAEEFF` в начале структуры.
*   **CRC16**: Обязательный расчет контрольной суммы всей структуры (Poly 0xA001). При несовпадении CRC устройство загружает «Заводские настройки» в RAM, но не перезаписывает Flash автоматически.
*   **Атомарность**: Стирание страницы перед записью новых данных.

---

## 5. Стандарты кодирования (Coding Style)

1.  **Запрет "Магических чисел"**: Все смещения, биты, команды и ошибки должны быть определены в `can_protocol.h` или `app_config.h`.
2.  **Префиксы функций**:
    *   `CAN_xxx`: Функции сетевого уровня.
    *   `AppConfig_xxx`: Функции работы с конфигурацией.
    *   `MotionDriver_xxx`: Функции работы с железом.
3.  **Безопасность**: Каждое обращение к периферии через HAL должно проверять возвращаемый статус (`HAL_OK`).
4.  **Читаемость функциональных блоков**: каждая логически законченная
    функциональная секция firmware должна иметь краткий смысловой комментарий.
    Комментарий фиксирует назначение блока, его границу ответственности,
    внешние эффекты и важные ограничения протокола, RTOS или безопасности.
5.  **Сопровождаемость**: комментарии должны помогать другому инженеру быстро
    восстановить архитектурный смысл кода. Они не должны превращаться в
    построчное описание очевидных операций; заголовочного комментария файла
    недостаточно для документирования внутренних функциональных блоков.

---

## 6. Регрессионная сверка протокола
Перед выпуском прошивки или обновлением документации необходимо сверять:

*   `can_protocol_*.h` каждой платы с `Conductor/CONDUCTOR_INTEGRATION_GUIDE.md`.
*   NodeID, `device_type`, command codes, NACK-коды и Magic Keys.
*   Форматы ACK/NACK/DONE/DATA с фактическими ответами прошивки.
*   SocketCAN-примеры с реальными кадрами на шине.
*   Границу уровней: `Host -> Conductor` может использовать динамический DLC, `Conductor <-> Executor` обязан использовать strict `DLC=8`.

---


### 6.1. Проверенный статус Thermo Executor на 13.05.2026

`STM32F103_temp_sensors` принят как соответствующий текущему industrial baseline DDS-240 для Executor-плат и закреплен как reference-проект для класса Sensor/Measurement Executor. Это не вводит новых требований к actuator-платам, а фиксирует факт прохождения Thermo по уже согласованному baseline.

Проверенный профиль:

- NodeID: `0x40`.
- DeviceType: `0x02` Thermo Controller.
- CAN: `1 Mbit/s`, 29-bit Extended ID, strict `DLC=8`.
- Service: `F001`, `F004`, `F007` -> `ACK -> DATA... -> DONE`.
- Diagnostics: финальный `F007` вернул metrics `0x0001..0x0012`; overflow/drop/CAN fault counters равны `0`.
- Thermo domain: `F101` scan нашел `7` DS18B20; `F102` ROM readout CRC8 OK; `F103/F105` mapping; `F104` readback; `F003` Flash commit; `F002` reboot; persistence confirmed.
- Runtime: `GET_TEMP 0x9011` PASS для mapped channels `0..6`; `GET_ALL_TEMPS 0x9010` -> `ACK -> 7 DATA -> DONE`.
- Negative temperature path: unmapped channel `7` -> `NACK SENSOR_FAILURE`; invalid id `8` -> `NACK INVALID_SENSOR_ID`; после `NACK` нет `DONE`.
- Safety/watchdog: idle-test PASS; fault-injection зависания Dispatcher -> `ACK without DONE`, IWDG reset/recovery, последующий `F001` discovery PASS.
- Production cleanup: временный watchdog test hook удален из source, production-прошивка перепрошита и прошла sanity-check.

Для Дирижера это означает: Thermo Executor готов к системной интеграции. Дирижер должен применять собственные policy для `TEMP_DATA.status`, freshness, порогов `normal/overheat/underheat`, operation timeout и recovery/discovery после `ACK` без `DONE`.

---

## Чек-лист соответствия (Compliance Checklist)
- [ ] Используется 29-битный ID?
- [ ] Принимается ли Broadcast (ID 0x00)?
- [ ] Отправляется ли ACK немедленно?
- [ ] Возвращается ли DONE после штатного завершения?
- [ ] Возвращается ли NACK на ошибочные команды?
- [ ] Все ли executor-кадры имеют DLC=8?
- [ ] Защищен ли доступ к конфигу через Mutex?
- [ ] Есть ли CRC16 во Flash?
- [ ] Поддерживается ли команда 0xF001 (Info)?
- [ ] Реализован ли единый формат `GET_DEVICE_INFO`?
- [ ] Определено ли safe state?
- [ ] Реализован ли доменный safe-state hook?
- [ ] Вызывается ли safe-state hook из `Error_Handler()` и fault handlers?
- [ ] Не зависит ли safe-state hook от FreeRTOS/CAN/динамической памяти?
- [ ] Реализован ли watchdog?
- [ ] Проверен ли watchdog в idle и при fault-injection зависания критической задачи?
- [ ] Есть ли диагностика CAN fault state?
- [ ] Исключена ли Flash config page из области приложения в linker script?
- [ ] Совпадает ли адрес config page в коде, linker script и документации?
- [ ] Синхронизированы ли общие константы с `dds240_global_config.h`?
- [ ] Отделены ли common transport/service/diagnostics границы от доменной логики так, чтобы в будущем вынести их в общие Executor-библиотеки?
- [ ] Проверяет ли Дирижер состав по манифесту (§3.6) безусловно при `INIT`?
- [ ] Перечисляет ли Дирижер недостающие узлы при неполном составе (§3.6)?
- [ ] Реализован ли runtime-надзор циклическими проверками (§3.7)?
- [ ] Выполняет ли Дирижер fail-safe остановку и прерывание рецепта при потере узла (§3.7)?
- [ ] Запрещён ли автозапуск после потери узла без явного `INIT` (§3.7)?

---

## 7. Перспективный блок общей интеграции Executor-плат
После стабилизации CAN transport и service-команд на нескольких Executor-платах экосистема должна перейти от копирования одинакового кода к общим библиотекам.

Этот раздел является перспективным направлением индустриализации, а не обязательным условием текущего доведения плат до промышленного стандарта. Motion, Fluidics, Thermo и новые Executor-платы могут закрывать текущий industrial checklist с локальной реализацией, если она соответствует этому стандарту, проходит сборку и физические CAN-тесты. При этом новый код нужно писать с такими границами, чтобы общий transport/service слой можно было вынести позже без изменения CAN-контракта.

Перспективный единый каркас Executor-платы:

```text
RTOS tasks:
- task_can_handler
- task_dispatcher
- task_<domain>_controller
- task_watchdog

Common/local modules:
- app_config
- app_queues
- can_protocol / can_transport
- app_watchdog
- app_flash
- device_mapping
- diagnostics / status
- safe_state
- <domain>_driver
```

Единым должен быть каркас: CAN transport, dispatcher, service-команды, watchdog-supervisor, diagnostics/status, Flash/config policy, device mapping и safe-state policy. Различаться должны только доменный контроллер, драйверы железа, конкретная карта устройств и физическая реализация safe-state.

Примеры доменной подстановки:

| Executor | Доменная задача | Драйверы/модули домена |
|----------|-----------------|------------------------|
| Motion | `task_motion_controller` | `motion_driver`, `tmc2209_driver`, motion mapping |
| Fluidics | `task_pump_controller` | `pumps_valves_gpio`, pump/valve mapping, finite timers |
| Thermo | `task_temp_monitor` | `ds18b20`, temperature mapping |
| Sensors | `task_sensor_controller` | `sensor_driver`, position sensor mapping |

Дополнительные задачи допускаются только при физической необходимости домена. Пример: отдельный manager для TMC2209 у Motion или будущий ADC/DMA service mode у Sensors. Такие задачи не меняют общий executor-каркас и должны быть явно обоснованы в ТЗ конкретной платы.

Перспективный набор common-модулей:

*   `dds240_can_codec` - чистый HAL-free слой разборки/сборки 29-bit CAN ID и payload ответов.
*   `dds240_can_transport` - общая transport policy для Executor: strict `DLC=8`, Extended ID, `COMMAND`, destination/broadcast, transport drops, TX ordering, mailbox guard.
*   `dds240_executor_service` - общий обработчик service-команд `0xF001..0xF007`.
*   `dds240_diagnostics` - common counters, snapshot API и packing `GET_STATUS`.
*   `dds240_engineering_diagnostics` - optional read-only layer для `GET_DIAG_CAPS (0xF020)`, `GET_DIAG_BLOCK (0xF021)` и advertised `CAN_DIAG_BLOCK_*` snapshots.
*   `dds240_board_port` - обязательный локальный адаптер конкретной платы к HAL, FreeRTOS, Flash, reset и safe-state.

### 7.1. Что можно выносить в common modules

После приёмки Heater/Cooler его проверенный CAN transport является исходной
моделью для common modules и остальных Executor. До приёмки из других плат
переносятся только отдельные блоки, перечисленные в
`CAN_TRANSPORT_AUDIT_MATRIX.md`; проектная копия без собственной регрессии не
считается соответствием стандарту.

Общим для всех STM32 Executor-плат считается:

*   `CAN_BUILD_ID`, `CAN_GET_PRIORITY`, `CAN_GET_MSG_TYPE`, `CAN_GET_DST`, `CAN_GET_SRC` и их DDS-240-эквиваленты;
*   константы message type, response subtype, service-команд `0xF001..0xF007`, Magic Keys, common NACK registry и `GET_STATUS` metric_id;
*   упаковка `ACK`, `NACK`, `DATA`, `DONE` с `DLC=8` и zero padding;
*   валидация transport envelope: Extended ID, `COMMAND`, destination/broadcast, strict `DLC=8`;
*   правило "нет `NACK` на невалидную транспортную оболочку";
*   общий обработчик `GET_DEVICE_INFO`, `GET_UID`, `REBOOT`, `COMMIT`, `SET_NODE_ID`, `FACTORY_RESET`, `GET_STATUS`;
*   структура и snapshot common diagnostics counters;
*   учет transport drops, RX/TX/dispatcher/application queue overflow, TX mailbox timeout, HAL CAN error и CAN error callback/status counters;
*   единая упаковка `GET_STATUS` metrics `0x0001..0x0012`.
*   future common packing для `GET_DIAG_CAPS`/`GET_DIAG_BLOCK`, при условии что доменный snapshot поставляется через board/domain adaptor и остается read-only.

### 7.2. Что должно оставаться в board port/adaptor

Common modules не должны владеть доменной логикой и аппаратной конкретикой платы. В них запрещено переносить:

*   управление моторами, насосами, клапанами, термоканалами и другими нагрузками;
*   конкретный `CAN_HandleTypeDef hcan`, имена FreeRTOS очередей, задач, mutex и thread flags;
*   CubeMX-generated `MX_CAN_Init()`, GPIO remap, CAN RX/TX пины и NVIC priority конкретного проекта;
*   имена IRQ handlers из startup/CubeMX, например `USB_LP_CAN1_RX0_IRQHandler()` и `CAN1_SCE_IRQHandler()`;
*   адрес Flash page, layout конфигурации и способ записи Flash без port/adaptor слоя;
*   `Error_Handler()`, watchdog policy, reset policy и safe-state конкретной платы;
*   доменные команды `0x010x`, `0x020x`, `0x901x` и будущие команды конкретных исполнителей.

### 7.3. CAN configuration и filters

Стандарт задает reference CAN profile и transport policy, но не требует переносить CubeMX/HAL init в common library.

Для STM32F103 bxCAN reference profile:

```text
APB1 = 32 MHz
bitrate = 1 Mbit/s
Prescaler = 2
BS1 = 11TQ
BS2 = 4TQ
SJW = 1TQ
sample point = 75%
Mode = NORMAL
TimeTriggeredMode = DISABLE
AutoBusOff = DISABLE
AutoWakeUp = DISABLE
AutoRetransmission = ENABLE
ReceiveFifoLocked = DISABLE
TransmitFifoPriority = ENABLE
```

Для STM32CubeIDE/CubeMX это требование проверяется в двух местах: `.ioc` должен содержать `CAN.Prescaler=2`, `CAN.BS1=CAN_BS1_11TQ`, `CAN.BS2=CAN_BS2_4TQ`, `CAN.TXFP=ENABLE`, а сгенерированный `MX_CAN_Init()` должен содержать тот же профиль HAL. Если CubeMX пересоздает `main.c`, профиль проверяется повторно перед коммитом.

Локально в проекте остаются:

*   выбор пинов CAN RX/TX и remap;
*   CubeMX-generated `MX_CAN_Init()`;
*   `hcan` handle;
*   NVIC priorities;
*   конкретная hardware filter configuration.

Общая policy фильтрации: Executor принимает кадры для своего `DstAddr` и `CAN_ADDR_BROADCAST`, а невалидную transport envelope игнорирует без ответа. С 17.08.2026 обязательна **двухблочная система фильтрации** (§2.2): аппаратный фильтр (2 банка mask-режим 32-bit) **и** программная перевалидация в `task_can_handler` с диагностическими счетчиками. Требование не зависит от архитектуры будущей common-библиотеки.

Если Standard ID отсекается аппаратным bxCAN-фильтром до firmware, счетчик `dropped_not_ext` может не расти. Это допустимый вариант реализации, если поведение зафиксировано в отчете: ответа нет, Дирижер видит `ACK timeout`, а `GET_STATUS` не обязан показывать `DROP_NOT_EXT` для кадра, который не дошел до software.

### 7.4. IRQ и HAL callbacks

IRQ handlers остаются локальным glue-кодом конкретного проекта, потому что их имена и подключение зависят от startup/CubeMX. Перспективная common-библиотека может предоставлять только callback API, который вызывается из локальных HAL callbacks.

Пример допустимой границы:

```c
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    DDS240_CAN_OnRxPending(hcan);
}

void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *hcan)
{
    DDS240_CAN_OnError(HAL_CAN_GetError(hcan), hcan->Instance->ESR);
}
```

Common transport layer может реализовать `DDS240_CAN_OnRxPending()`, `DDS240_CAN_OnError()` и счетчики, но локальный board port отвечает за очередь RX, task wakeup, `hcan`, IRQ enable/disable и связь с FreeRTOS objects.

### 7.5. Service layer через board port

Правильная граница service-библиотеки - common core + board port/adaptor:

```c
typedef struct {
    uint8_t device_type;
    uint8_t default_node_id;
    uint8_t channel_count;
    uint8_t fw_major;
    uint8_t fw_minor;
} Dds240ExecutorInfo_t;

typedef struct {
    void (*get_uid)(uint8_t uid[12]);
    uint8_t (*get_node_id)(void);
    void (*set_node_id_ram)(uint8_t node_id);
    bool (*commit_config)(void);
    void (*factory_reset)(void);
    void (*request_reboot)(void);
    void (*get_status)(Dds240StatusSnapshot_t *snapshot);
    bool (*send_frame)(const Dds240TxFrame_t *frame);
} Dds240ExecutorPort_t;
```

Диспетчер конкретной платы должен сначала дать common service layer шанс обработать `0xFxxx`, а затем передавать нераспознанные команды в доменный обработчик:

```c
if (DDS240_Service_TryHandle(&cmd, &executor_info, &executor_port)) {
    return;
}

/* Далее только доменные команды конкретной платы. */
Motion_DispatchCommand(&cmd);
```

### 7.6. Перспективная унификация RTOS startup staging

Текущий обязательный baseline экосистемы - проверять результат создания critical queues, critical task handles и domain safety timers, если они используются платой. Проверка mutex/semaphore относится к перспективному hardening. Порядок размещения RTOS object creation внутри CubeMX-generated `main()` пока не является отдельным обязательным правилом, потому что проверенные Motion и Fluidics исполнители исторически создают часть очередей в `USER CODE BEGIN 2`, до `osKernelInitialize()`, и этот pattern уже прошел стендовые проверки.

Перспективное направление для будущей общей Executor-библиотеки - унифицировать startup staging по CMSIS-RTOS2:

1. Инициализация HAL, clock, GPIO и доменного safe-state.
2. `osKernelInitialize()`.
3. Создание mutex/semaphore, очередей, software timers и задач в соответствующих CubeMX RTOS USER CODE блоках.
4. Проверка всех handles и переход в safe-state/`Error_Handler()` при отказе.
5. `osKernelStart()`.

Обоснование:

*   Такой порядок явно отделяет hardware init от RTOS object provisioning.
*   Common executor layer сможет иметь единый lifecycle: `board_init -> kernel_init -> rtos_resources_create -> rtos_resources_check -> start`.
*   Снижается зависимость от неявного поведения CMSIS-RTOS2 до вызова `osKernelInitialize()`.
*   Ошибки heap/resource provisioning легче диагностировать как единый startup fault до приема CAN-команд.

Ограничение применения: это roadmap-пункт, а не требование к текущим платам. Его нельзя точечно вводить в один Executor как новый стандарт, пока не выполнена плановая миграция Motion, Fluidics, Thermo и будущих исполнителей или пока минимум две платы не подтвердят новый порядок сборкой, CAN-регрессией и fault-injection проверкой. До такой миграции текущий industrial baseline остается прежним: critical queues, critical task handles и domain safety timers проверяются после создания, а при отказе Executor уходит в safe-state/`Error_Handler()`.

Текущая задача промышленного доведения плат - не создать эти библиотеки немедленно, а обеспечить одинаковое поведение и чистые границы. Вынос в common modules выполняется отдельным этапом после того, как поведение подтверждено минимум на двух типах Executor-плат и отражено в отчетах.

---

## 8. Внешняя визуальная индикация плат DDS-240

Визуальная индикация делится на две независимые составляющие: силовую и информационную.

Светодиоды не являются источником технологических решений и не заменяют CAN-диагностику `F007`. Их задача - дать оператору быстрый локальный ориентир: питание присутствует, прошивка исполняется, CAN-обмен логически идет.

### 8.1. Силовая индикация

Силовая индикация показывает наличие напряжения на выбранной линии питания. Она реализуется аппаратно, без участия MCU и без GPIO.

Базовые правила:

*   `LOGIC_POWER_LED` подключается к контролируемой линии логического питания (`+3V3` или `+5V`) через токоограничительный резистор.
*   `POWER_LED` не управляется прошивкой и должен загораться без старта MCU, RTOS или настройки GPIO.
*   Для силовых плат рекомендуется отдельный `FIELD_POWER_LED` на линию силового питания (`+24V`, `+12V` или другую field/load rail), если отсутствие этой линии делает доменную работу невозможной.
*   `POWER_LED` подтверждает только факт наличия напряжения на выбранной линии. Он не подтверждает качество питания, отсутствие просадки, корректный reset, старт MCU или работоспособность прошивки.

Допустимый принцип подключения:

```text
+3V3_LOGIC / +5V / +24V_FIELD -> resistor -> POWER_LED -> GND
```

`POWER_LED` допускается делать красным при явной маркировке `PWR`, потому что это аппаратная индикация наличия питания, а не операторский сигнал аварии.

### 8.2. Информационная индикация

Информационная индикация показывает состояние логики платы. Она реализуется только через отдельные GPIO MCU или через специально предусмотренный буфер/драйвер индикации.

Запрещено подключать информационные светодиоды напрямую к рабочим сигнальным линиям:

*   `CANH/CANL`;
*   `1-Wire`;
*   `I2C`, `SPI`, `UART`;
*   `STEP/DIR/EN`;
*   входы датчиков и концевиков;
*   PWM и другие управляющие линии домена.

Причина: светодиод, резистор, паразитная емкость и несимметричная нагрузка могут изменить уровни, фронты, согласование, помехоустойчивость и диагностику рабочей линии. Для CAN это особенно критично из-за дифференциальной линии, 1 Mbit/s профиля и требования корректной терминации.

### 8.3. `STATUS_LED` - базовый информационный модуль

`STATUS_LED` является базовым информационным индикатором платы. Для новых ревизий Executor/Conductor-плат должен быть предусмотрен минимум один MCU-controlled `STATUS_LED`, если это не невозможно из-за аппаратного дефицита GPIO. Если GPIO не выделен, ограничение фиксируется в hardware/report как осознанное исключение.

Назначение `STATUS_LED`:

```text
плата исполняет прошивку / RTOS жив / плата в fault или safe-state
```

Рекомендуемое поведение без сложной кодовой азбуки:

| Состояние | Индикация |
| --- | --- |
| `OK / READY / RUNNING` | медленное равномерное мигание |
| `FAULT / SAFE_STATE` | быстрое равномерное мигание |
| `NO EXECUTION` | нет штатного мигания |

`STATUS_LED` не должен кодировать множество детальных причин ошибки. Детальная диагностика выполняется через `F007 GET_STATUS`, CAN-логи и сервисный инструмент.

Правила реализации:

*   управление только неблокирующее;
*   без `HAL_Delay()` внутри доменных задач;
*   LED-задача или LED-service не кормит watchdog;
*   отсутствие мигания не является точной диагностикой причины, а только признаком отсутствия штатного исполнения или питания;
*   при входе в safe-state/fault firmware должен по возможности перевести `STATUS_LED` в fault-pattern.

### 8.4. `COMM_LED` - рекомендуемый CAN-индикатор

`COMM_LED` является рекомендуемым вторым MCU-controlled индикатором, если GPIO позволяют.

Назначение `COMM_LED`:

```text
плата видит валидный DDS-240 CAN-обмен на логическом уровне
```

Рекомендуемое поведение:

*   короткий импульс при принятии валидной DDS-240 команды после transport-фильтра;
*   допустим короткий импульс при отправке `ACK/DATA/DONE/NACK`;
*   отсутствие импульсов означает только отсутствие видимого валидного обмена, а не обязательно физическую аварию CAN;
*   CAN fault/error-passive/bus-off не кодируются сложной азбукой на `COMM_LED`, а отражаются через `F007` и при необходимости через `STATUS_LED` как fault/degraded policy.

`COMM_LED` косвенно подтверждает работоспособность физического CAN-канала, потому что валидный обмен возможен только при достаточной исправности transceiver, линии, bitrate, терминации и прошивки. Но точная диагностика физики CAN выполняется через CAN fault counters, SocketCAN statistics, осциллографию и `F007 GET_STATUS`.

### 8.5. Firmware-архитектура Visual Indication Layer

Информационная индикация реализуется как отдельный низкоприоритетный firmware-слой. Он отображает уже принятое состояние системы и не принимает технологических решений.

Архитектурная граница:

```text
Board LED Port      -> конкретные GPIO, active level, set/toggle
App Indication      -> state machine индикации и таймеры мигания
System/CAN/Safety   -> только сообщают события через event API
```

Рекомендуемый API общего слоя:

```c
typedef enum {
    APP_INDICATION_EVENT_SYSTEM_READY = 0,
    APP_INDICATION_EVENT_SYSTEM_FAULT,
    APP_INDICATION_EVENT_CAN_COMMAND_ACCEPTED
} AppIndicationEvent_t;

void AppIndication_ReportEvent(AppIndicationEvent_t event);
void AppIndication_Tick(uint32_t dt_ms);
void AppIndication_ReportFatalFaultNow(void);
```

Правила API:

*   `AppIndication_ReportEvent(event)` является единым входом обычных событий. Событие описывает системный факт, а не действие со светодиодом.
*   `AppIndication_Tick(dt_ms)` вызывается периодически и пересчитывает state machine мигания.
*   `AppIndication_ReportFatalFaultNow()` является аварийным входом для `Error_Handler()` и fault handlers, где RTOS/timer service может уже не работать.
*   CAN, watchdog, safety и domain-код не должны напрямую дергать GPIO светодиодов.

Рекомендуемый timebase:

*   `AppIndication_Tick()` вызывается из RTOS software timer с периодом `50..100 ms`.
*   Callback software timer должен быть коротким и неблокирующим.
*   В callback запрещены `osDelay`, ожидание mutex/queue/semaphore, CAN TX, Flash, датчики, длинные HAL-операции и refresh watchdog.
*   Допустимы только счетчики, простая state machine и GPIO set/toggle.

Пример распределения событий:

```text
APP_INDICATION_EVENT_SYSTEM_READY
- после успешного init, проверки critical RTOS objects и готовности платы.

APP_INDICATION_EVENT_SYSTEM_FAULT
- после решения safety/watchdog/domain layer о fault или safe-state.

APP_INDICATION_EVENT_CAN_COMMAND_ACCEPTED
- после прохождения transport-фильтра валидной DDS-240 COMMAND для этой платы.
```

`COMM_LED` рекомендуется запускать именно от события `CAN_COMMAND_ACCEPTED`, а не только после `DONE`, потому что `NACK`, `ACK without DONE` и длинные команды тоже являются важными признаками логического CAN-обмена.

Visual Indication Layer не является watchdog client и не кормит IWDG. Если индикация перестала работать, это не должно останавливать выполнение доменной логики. Если future-реализация требует RGB, адресные LED, I2C/SPI LED driver или дисплей, допускается отдельная `task_indication`, но она не входит в обязательный baseline для `STATUS_LED + COMM_LED`.

### 8.6. Доменные индикаторы

Доменные LED допускаются, но не входят в обязательный baseline:

*   `OUTPUT_ACTIVE_LED` для насосов/клапанов;
*   `MOTION_ACTIVE_LED` для шаговых двигателей;
*   `MEASURE_ACTIVE_LED` для Thermo/Sensor плат;
*   канальные LED, если они предусмотрены отдельным драйвером/расширителем и не мешают рабочим линиям.

При дефиците GPIO приоритет такой:

1. `STATUS_LED`.
2. `COMM_LED`.
3. Доменные/канальные LED.

`POWER_LED` в этот GPIO-бюджет не входит, потому что реализуется аппаратно от линии питания.

### 8.7. Применение к существующим платам

Уже принятые платы без визуальной индикации не считаются нарушающими текущий firmware baseline, если они прошли CAN, watchdog, safe-state и production smoke-test.

Для следующих аппаратных ревизий в отчете платы должно быть явно указано:

*   какие линии питания имеют аппаратный `POWER_LED`;
*   какой GPIO выделен под `STATUS_LED`;
*   есть ли GPIO под `COMM_LED`;
*   какие доменные LED предусмотрены или почему они не предусмотрены;
*   какие ограничения по свободным GPIO повлияли на решение.

Для плат с сильным дефицитом GPIO, например Motion Executor, допустим минимальный вариант: аппаратный `POWER_LED` плюс один GPIO-controlled `STATUS_LED`. `COMM_LED` и доменная индикация остаются опциональными.
