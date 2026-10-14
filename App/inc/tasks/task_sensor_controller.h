/*
 * task_sensor_controller.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#ifndef INC_TASKS_TASK_SENSOR_CONTROLLER_H_
#define INC_TASKS_TASK_SENSOR_CONTROLLER_H_

#include <stdbool.h>
#include <stdint.h>

// --- Снимок физических уровней ---

/*
 * Бит (канал - 1) соответствует логическому каналу 1..20.
 *
 * installed_mask — комплектация, взятая перед проходом.
 * high_mask — HIGH на установленных входах; остальные биты нулевые.
 *
 * Снимок не подтверждает исправность или физическое наличие датчика.
 */
typedef struct {
    uint32_t installed_mask;
    uint32_t high_mask;
} SensorRawSnapshot_t;

// --- Чтение установленных входов ---

/*
 * Вызывается из задачи после инициализации GPIO и AppConfig.
 * Получает маску комплектации и последовательно читает её каналы.
 *
 * true — весь проход завершён, результат записан в out_snapshot.
 * false — неверный указатель либо ошибка карты/драйвера;
 *         выходной снимок не изменяется.
 *
 * Пустая комплектация даёт успешный снимок с двумя нулевыми масками.
 * Функция не фильтрует уровни, не отправляет CAN и не изменяет конфигурацию.
 */
bool SensorController_ReadRaw(SensorRawSnapshot_t *out_snapshot);

#endif /* INC_TASKS_TASK_SENSOR_CONTROLLER_H_ */
