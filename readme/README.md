# STM32F103_sensors Внутренняя документация

Актуальное продолжение на27.10.2026 — в существующем
[QUICK_START.md](QUICK_START.md) и общей
[точке Sensor](../../DDS-240_readme/DDS-240_eko_system/Sensor/NEXT_SESSION_PROMPT.md).
Следующий блок R01: запрет EXTI-регистрации после PrepareReset;
кандидат HOST PASS, но guard в firmware ещё не внесён. Проверенный образ26.10:
Debug35028/16/15808, секции MCU совпали с ELF. E900/READ при overflow реализован
и проверен на плате; закрытые проверки не повторять без основания.
[Действующий план с чекбоксами](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_TEST_PLAN.md)
и [основной отчёт](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_REPORT.md)
ведутся в общей документации. NodeID90/маска30 восстановлены.

## Исторические checkpoint21.10 и более ранние

Текущий checkpoint на конец 21.10.2026:
[точка продолжения](checkpoint_20261021/Sensor/NEXT_SESSION_PROMPT.md),
[отчёт](checkpoint_20261021/Sensor/SENSOR_EXECUTOR_REPORT.md),
[manifest и сборка](checkpoint_20261021/manifest.json).
READ_STATE START реализован; полная Debug-сборка PASS, 0 errors/warnings.
Оптические проверки отложены пользователем до завтра. Записи ниже исторические.

Программа испытаний от 21.10.2026:
[полный план](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_TEST_PLAN.md)
и [реестр 66 проверок](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_VERIFICATION_REGISTER.csv).
READ_STATE START дозатора внесён и собран пользователем; F007 имеет
частичное подтверждение обмена. Историческое описание ниже сохранено.

Актуальное состояние на конец 19.10.2026: SEARCH_POSITION реализован для
START дозатора, сырые GPIO 00 означают обнаружение. Все четыре задачи
подключены; Debug собирается без ошибок и предупреждений. READ_STATE
зарегистрирован, но обработчик ещё не реализован. BENCH NOT RUN.
[Точка остановки в коммите](checkpoint_20261019/Sensor/NEXT_SESSION_PROMPT.md),
[отчёт](checkpoint_20261019/Sensor/SENSOR_EXECUTOR_REPORT.md),
[результат сборки и контрольные суммы](checkpoint_20261019/manifest.json).

Уточнение 16.10.2026: точные рабочие позиции иглы обязательно калибруются
вручную для каждой позиции каждого прибора. Оптическая метка задаёт опору;
Дирижёр сохраняет индивидуальное смещение и рабочую координату.
Актуальная модель отражена в общих требованиях и документе рабочих позиций.

Проект использует общую документацию DDS-240, как плата насосов.
Требования, отчёты и схемы хранятся в общем каталоге; здесь находятся
правила работы, быстрый старт и ссылки на первоисточники.
Публичное описание проекта — в [корневом README](../README.md).

Исторические ссылки и уточнения 16.10.2026:
[Рабочие позиции дозатора](../../DDS-240_readme/DDS-240_eko_system/Sensor/DISPENSER_WORK_POSITION_CALIBRATION.md)
описаны отдельно: обнаружение узкой метки, ветки после STOP, измерение
середины, доводка и сохранение координат относительно рабочего нуля.
[Полная цепочка старта дозатора](../../DDS-240_readme/DDS-240_eko_system/Sensor/DISPENSER_START_CALIBRATION.md)
описывает запрос Дирижёра, поиск, STOP, повторное чтение, измерительный
проход, расчёт `(2*a+w)/2-K` и установку рабочего нуля.
Прямой журнал EXTI на 32 записи реализован, промежуточной EXTI-очереди нет.
На 19.10.2026 задачи подключены; следующий блок — READ_STATE для START дозатора.
Подробности: [быстрый вход](QUICK_START.md).

## Расположение документов

Корень документации экосистемы:

```text
/home/andrey/STM32CubeIDE/workspace_1.19.0/DDS-240_readme/DDS-240_eko_system
```

Документация платы датчиков:

```text
/home/andrey/STM32CubeIDE/workspace_1.19.0/DDS-240_readme/DDS-240_eko_system/Sensor
```

Относительные ссылки ниже рассчитаны на соседние каталоги
`STM32F103_sensors` и `DDS-240_readme` в одном workspace. В отдельном
GitHub checkout общая документация отсутствует.

## Начало работы

- [Правила работы](WORK_RULES.md) — перенесены из насосов, адаптированы к Sensor.
- [Быстрый старт](QUICK_START.md) — открытие проекта и сборка.
- [Точка остановки](../../DDS-240_readme/DDS-240_eko_system/Sensor/NEXT_SESSION_PROMPT.md) — состояние, ограничения и ближайший блок.
- [Общая документация Sensor](../../DDS-240_readme/DDS-240_eko_system/Sensor/README.md).

На 16.10.2026 подключены CAN Handler, конфигурация и Dispatcher F001–F007;
маска комплектации, драйвер входов, маппинг и прямой журнал реализованы.
Sensor Controller и supervisor ещё не подключены; BENCH NOT RUN.
Актуальная документация сохранена в [снимке сессии](checkpoint_20261016/Sensor/NEXT_SESSION_PROMPT.md).

[Манифест фиксации](session_20261012.json) хранит в репозитории хеши
проверенной сборки, её исходников и общих документов на момент первого коммита.

## Требования и результаты

| Документ | Назначение |
|---|---|
| [Требования](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_REQUIREMENTS.md) | Схема входов, диски, поиск центра, владельцы данных и архитектура |
| [План разработки](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_IMPLEMENTATION_PLAN.md) | Выполненные и оставшиеся блоки |
| [Отчёт проекта](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_REPORT.md) | Подтверждённые работы, решения и история уточнений |
| [Манифест сборки](../../DDS-240_readme/DDS-240_eko_system/Sensor/test_artifacts/configuration_20261012/manifest.json) | Результат Debug и SHA256 исходников, ELF и PDF |
| [Лог сборки](../../DDS-240_readme/DDS-240_eko_system/Sensor/test_artifacts/configuration_20261012/build.log) | Полная сборка каркаса от 12.10.2026 |
| [Историческое ТЗ](../../DDS-240_readme/DDS-240_eko_system/Sensor/Technical_Assignment_20260507_Sensor_Position_Executor.md) | Предварительные решения; применять с уточнениями актуальных требований |

## Аппаратные материалы

- [Схема платы датчиков](<../../DDS-240_readme/DDS-240_eko_system/Sensor/docs/Плата датчиков.pdf>)
- [Диск дозатора](<../../DDS-240_readme/DDS-240_eko_system/Sensor/docs/Диск позиционирования (дозатора) - описание.pdf>)
- [Диск миксера](<../../DDS-240_readme/DDS-240_eko_system/Sensor/docs/Диск позиционирования (миксер) - описание.pdf>)

## Общие контракты экосистемы

- [Стандарт DDS-240](../../DDS-240_readme/DDS-240_eko_system/DDS-240_ECOSYSTEM_STANDARD.md)
- [Глобальная конфигурация](../../DDS-240_readme/DDS-240_eko_system/dds240_global_config.h)
- [Инструкция единых слоёв Executor](../../DDS-240_readme/DDS-240_eko_system/EXECUTOR_COMMON_LAYERS_GUIDE.md)
- [Руководство по приёмке Executor](../../DDS-240_readme/DDS-240_eko_system/EXECUTOR_INDUSTRIALIZATION_PLAYBOOK.md)
- [Интеграция с Дирижёром](../../DDS-240_readme/DDS-240_eko_system/Conductor/CONDUCTOR_INTEGRATION_GUIDE.md)
- [Общая точка продолжения](../../DDS-240_readme/DDS-240_eko_system/NEXT_SESSION_PROMPT.md)
