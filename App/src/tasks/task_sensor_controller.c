/*
 * task_sensor_controller.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */


#include "tasks/task_sensor_controller.h"

#include "app_flash.h"
#include "device_mapping.h"

#include <stddef.h>

// --- Чтение установленных входов ---

/*
 * Комплектация фиксируется один раз на проход.
 * Изменение настройки во время чтения применяется в следующем проходе.
 *
 * Результат собирается локально и передаётся вызывающему только целиком.
 * Общего изменяемого снимка между задачами здесь нет.
 */
bool SensorController_ReadRaw(SensorRawSnapshot_t *out_snapshot) {
    if (out_snapshot == NULL) {
        return false;
    }

    SensorRawSnapshot_t snapshot = {
        .installed_mask = AppConfig_GetInstalledSensorMask(),
        .high_mask = 0U
    };

    for (uint8_t channel = SENSOR_CHANNEL_WASH_STATION;
            channel <= SENSOR_CHANNEL_WASTE; channel++) {
        uint32_t bit = 1UL << (channel - 1U);

        if ((snapshot.installed_mask & bit) == 0U) {
            continue;
        }

        SensorInput_t input;
        bool high;

        if (!DeviceMapping_GetInput(channel, &input)) {
            return false;
        }

        if (!SensorInputs_ReadRaw(input, &high)) {
            return false;
        }

        if (high) {
            snapshot.high_mask |= bit;
        }
    }

    *out_snapshot = snapshot;
    return true;
}

