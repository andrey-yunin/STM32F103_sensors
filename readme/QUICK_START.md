# Sensor Быстрый старт

1. Открыть проект `STM32F103_sensors` в текущем workspace CubeIDE.
   Если проект отсутствует в IDE, импортировать эту папку через Existing Projects
   into Workspace. Старое имя `STM32F103_Sensors` не использовать.
2. Прочитать [правила работы](WORK_RULES.md), затем
   [актуальную точку остановки](../../DDS-240_readme/DDS-240_eko_system/Sensor/NEXT_SESSION_PROMPT.md).
3. Сверить [план](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_IMPLEMENTATION_PLAN.md)
   и [требования](../../DDS-240_readme/DDS-240_eko_system/Sensor/SENSOR_EXECUTOR_REQUIREMENTS.md).
4. Проверить текущие файлы перед правками. CAN Handler, app_flash и Dispatcher
   подключены; raw-драйвер и маппинг 20 каналов реализованы.
   Sensor Controller и supervisor ещё не подключены. IWDG уже запускается.
5. Продолжить работу с маской комплектации: её незавершённая реализация
   удалена по запросу пользователя. Циклы Cube в обёртках сохранять.

## Проверка сборки

В CubeIDE выбрать Debug и Build Project. Сборка не прошивает плату.
Последний снимок файлов и существующего образа — в
[манифесте 13.10](../../DDS-240_readme/DDS-240_eko_system/Sensor/test_artifacts/checkpoint_20261013_evening/manifest.json).
Debug после удаления маски собран ассистентом без ошибок/предупреждений.
При необходимости из терминала, находясь в корне workspace:

```bash
export PATH="/home/andrey/st/stm32cubeide_1.19.0/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.rel1.linux64_1.0.0.202410170706/tools/bin:$PATH"
make -C STM32F103_sensors/Debug -j4 all
```

Makefile создаётся CubeIDE; после изменения состава файлов его обновляет IDE.
Сборку повторять по изменению, а не автоматически при каждом возобновлении.
Прошивка и аппаратные проверки — отдельный согласованный блок.
