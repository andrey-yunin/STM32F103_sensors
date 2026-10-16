/*
 * task_sensor_controller.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#ifndef INC_TASKS_TASK_SENSOR_CONTROLLER_H_
#define INC_TASKS_TASK_SENSOR_CONTROLLER_H_

#include "app_config.h"

#include <stdbool.h>
#include <stdint.h>

// --- Снимок физических уровней ---

/*
 * Бит (канал - 1) соответствует логическому каналу 1..20.
 *
 * installed_mask — комплектация, взятая перед проходом.
 * input_state — HIGH на установленных входах; остальные биты нулевые.
 *
 * Снимок не подтверждает исправность или физическое наличие датчика.
 */
typedef struct {
    uint32_t installed_mask;
    uint32_t input_state;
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

// --- Снимок пары горизонтального привода дозатора ---

/*
 * Читает каналы 5/6 и формирует полный снимок.
 * Вызывается из задачи или EXTI, общего буфера не использует.
 * pair_state содержит электрические уровни, не свет/темноту.
 * При ошибке выходной снимок не изменяется.
 */
bool SensorController_ReadDispenserPair(SensorExtiSample_t *out_sample);

// --- Вход из обработчика EXTI ---

/*
 * Вызывается из HAL_GPIO_EXTI_Callback(), в контексте прерывания.
 */
void SensorController_OnExti(uint16_t gpio_pin);

// --- Управление наблюдением ---

#define FLAG_SENSOR_DETECTED 0x01U

/*
 * Вызывается задачей Sensor.
 * both_light_state — электрические уровни пары при свете
 * на обоих датчиках, в формате pair_state (значение 0..3).
 *
 * Начало нового наблюдения сбрасывает историю.
 * Если оба датчика уже в свете, обнаружение фиксируется сразу.
 * Активное наблюдение сначала требуется завершить.
 */
bool SensorController_BeginObservation(uint8_t both_light_state);

/* Прекращает регистрацию, сохраняя накопленные данные. */
void SensorController_EndObservation(void);

/* Ошибка чтения входов или уведомления задачи. */
bool SensorController_HasExtiCaptureFault(void);

#endif /* INC_TASKS_TASK_SENSOR_CONTROLLER_H_ */
