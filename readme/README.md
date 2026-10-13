# STM32F103_sensors Внутренняя документация

Проект использует общую документацию DDS-240, как плата насосов.
Требования, отчёты и схемы хранятся в общем каталоге; здесь находятся
правила работы, быстрый старт и ссылки на первоисточники.
Публичное описание проекта — в [корневом README](../README.md).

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

На 13.10.2026 подключены CAN Handler, конфигурация и Dispatcher F001–F007;
реализованы драйвер входов, маппинг 20 каналов и watchdog-модуль.
Маска комплектации отложена, незавершённые добавления удалены.
Sensor Controller и supervisor ещё не подключены; BENCH NOT RUN.
Актуальное продолжение — в общей точке остановки и отчёте.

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
