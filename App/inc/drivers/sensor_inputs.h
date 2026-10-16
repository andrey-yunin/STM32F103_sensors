/*
 * sensor_inputs.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#ifndef INC_DRIVERS_SENSOR_INPUTS_H_
#define INC_DRIVERS_SENSOR_INPUTS_H_

#include <stdbool.h>
#include <stdint.h>

// --- Физические входы платы ---

/*
 * Идентификаторы соответствуют разъёмам платы.
 * Это внутренние индексы драйвера, не логические номера датчиков,
 * не CAN device_id.
 *
 * XS1..XS18 — оптические входы.
 * XS19 — геркон воды, XS20 — геркон отходов.
 */
typedef enum {
    SENSOR_INPUT_XS1 = 0,
    SENSOR_INPUT_XS2,
    SENSOR_INPUT_XS3,
    SENSOR_INPUT_XS4,
    SENSOR_INPUT_XS5,
    SENSOR_INPUT_XS6,
    SENSOR_INPUT_XS7,
    SENSOR_INPUT_XS8,
    SENSOR_INPUT_XS9,
    SENSOR_INPUT_XS10,
    SENSOR_INPUT_XS11,
    SENSOR_INPUT_XS12,
    SENSOR_INPUT_XS13,
    SENSOR_INPUT_XS14,
    SENSOR_INPUT_XS15,
    SENSOR_INPUT_XS16,
    SENSOR_INPUT_XS17,
    SENSOR_INPUT_XS18,
    SENSOR_INPUT_XS19,
    SENSOR_INPUT_XS20,
    SENSOR_INPUT_COUNT
} SensorInput_t;

// --- Чтение физического уровня ---

/*
 * Вызывается после MX_GPIO_Init().
 *
 * При успехе записывает:
 *   false — LOW на выводе MCU;
 *   true  — HIGH на выводе MCU.
 *
 * Возвращает false при неверном input или out_high == NULL.
 * При ошибке выходное значение не изменяется.
 *
 * Успешное чтение не подтверждает наличие или исправность датчика.
 * Драйвер не выполняет фильтрацию, не хранит состояние и не отправляет CAN.
 */
bool SensorInputs_ReadRaw(SensorInput_t input, bool *out_high);

// --- Чтение пары физических входов ---

/*
 * Драйвер читает уровни двух разных входов после инициализации GPIO.
 * Допускается вызов из задачи или ISR.
 *
 * Один порт читается общим снимком IDR.
 * Разные порты читаются последовательно.
 *
 * out_pair_state:
 *   бит 0 — HIGH на first;
 *   бит 1 — HIGH на second.
 * Остальные биты нулевые; полярность свет/темнота не назначается.
 *
 * Функция не меняет GPIO, не использует RTOS и не хранит историю.
 * При неверных аргументах возвращает false, результат не изменяет.
 */
bool SensorInputs_ReadRawPair(SensorInput_t first,
                             SensorInput_t second,
                             uint8_t *out_pair_state);

#endif /* INC_DRIVERS_SENSOR_INPUTS_H_ */
