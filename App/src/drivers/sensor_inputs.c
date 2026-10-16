/*
 * sensor_inputs.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#include "drivers/sensor_inputs.h"
#include "main.h"

#include <stddef.h>

// --- Аппаратная карта входов ---

/*
 * Драйвер владеет привязкой физических разъёмов к GPIO.
 * Используются имена выводов из Cube-generated main.h.
 * Назначения механизмам задаются отдельно в device_mapping.
 */
typedef struct {
	GPIO_TypeDef *port;
	uint16_t pin;
} SensorInputGpio_t;

static const SensorInputGpio_t sensor_inputs[SENSOR_INPUT_COUNT] = {
		[SENSOR_INPUT_XS1] = { .port = Opt_sens_1_GPIO_Port, .pin =
				Opt_sens_1_Pin }, [SENSOR_INPUT_XS2] = { .port =
				Opt_sens_2_GPIO_Port, .pin = Opt_sens_2_Pin }, [SENSOR_INPUT_XS3
				] = { .port = Opt_sens_3_GPIO_Port, .pin = Opt_sens_3_Pin },
		[SENSOR_INPUT_XS4] = { .port = Opt_sens_4_GPIO_Port, .pin =
				Opt_sens_4_Pin }, [SENSOR_INPUT_XS5] = { .port =
				Opt_sens_5_GPIO_Port, .pin = Opt_sens_5_Pin }, [SENSOR_INPUT_XS6
				] = { .port = Opt_sens_6_GPIO_Port, .pin = Opt_sens_6_Pin },
		[SENSOR_INPUT_XS7] = { .port = Opt_sens_7_GPIO_Port, .pin =
				Opt_sens_7_Pin }, [SENSOR_INPUT_XS8] = { .port =
				Opt_sens_8_GPIO_Port, .pin = Opt_sens_8_Pin }, [SENSOR_INPUT_XS9
				] = { .port = Opt_sens_9_GPIO_Port, .pin = Opt_sens_9_Pin },
		[SENSOR_INPUT_XS10] = { .port = Opt_sens_10_GPIO_Port, .pin =
				Opt_sens_10_Pin }, [SENSOR_INPUT_XS11] = { .port =
				Opt_sens_11_GPIO_Port, .pin = Opt_sens_11_Pin },
		[SENSOR_INPUT_XS12] = { .port = Opt_sens_12_GPIO_Port, .pin =
				Opt_sens_12_Pin }, [SENSOR_INPUT_XS13] = { .port =
				Opt_sens_13_GPIO_Port, .pin = Opt_sens_13_Pin },
		[SENSOR_INPUT_XS14] = { .port = Opt_sens_14_GPIO_Port, .pin =
				Opt_sens_14_Pin }, [SENSOR_INPUT_XS15] = { .port =
				Opt_sens_15_GPIO_Port, .pin = Opt_sens_15_Pin },
		[SENSOR_INPUT_XS16] = { .port = Opt_sens_16_GPIO_Port, .pin =
				Opt_sens_16_Pin }, [SENSOR_INPUT_XS17] = { .port =
				Opt_sens_17_GPIO_Port, .pin = Opt_sens_17_Pin },
		[SENSOR_INPUT_XS18] = { .port = Opt_sens_18_GPIO_Port, .pin =
				Opt_sens_18_Pin }, [SENSOR_INPUT_XS19] = { .port =
				Sens_water_GPIO_Port, .pin = Sens_water_Pin },
		[SENSOR_INPUT_XS20] = { .port = Sens_drain_GPIO_Port, .pin =
				Sens_drain_Pin } };

// --- Чтение сырого уровня ---

/*
 * Проверяем аргументы до обращения к аппаратной таблице.
 * Приведение к unsigned исключает также отрицательные значения enum.
 *
 * HAL читает уровень на входе MCU. Для оптопар это уровень
 * после 74HC14; инверсию свет/темнота здесь пока не назначаем.
 * GPIO и настройки периферии функция не изменяет.
 */
bool SensorInputs_ReadRaw(SensorInput_t input, bool *out_high) {
	if ((out_high == NULL)
			|| ((unsigned int) input >= (unsigned int) SENSOR_INPUT_COUNT)) {
		return false;
	}

	*out_high = (HAL_GPIO_ReadPin(sensor_inputs[input].port,
			sensor_inputs[input].pin) == GPIO_PIN_SET);

	return true;
}
// --- Чтение пары входов ---

/*
 * Аппаратная привязка остаётся внутри драйвера.
 * Для одного порта используется один снимок IDR,
 * для разных портов — последовательные чтения.
 * Результат относится к моментам чтения, а не аппаратных фронтов.
 */
bool SensorInputs_ReadRawPair(SensorInput_t first, SensorInput_t second,
		uint8_t *out_pair_state) {
	if ((out_pair_state == NULL)
			|| ((unsigned int) first >= (unsigned int) SENSOR_INPUT_COUNT)
			|| ((unsigned int) second >= (unsigned int) SENSOR_INPUT_COUNT)
			|| (first == second)) {
		return false;
	}

	const SensorInputGpio_t *first_gpio = &sensor_inputs[first];
	const SensorInputGpio_t *second_gpio = &sensor_inputs[second];

	/*
	 * Для одного порта используем общий снимок.
	 * Разные порты читаются последовательно; между чтениями
	 * возможно изменение входов.
	 */
	uint32_t first_state = first_gpio->port->IDR;
	uint32_t second_state;

	if (first_gpio->port == second_gpio->port) {
		second_state = first_state;
	} else {
		second_state = second_gpio->port->IDR;
	}

	uint8_t pair_state = 0U;

	if ((first_state & first_gpio->pin) != 0U) {
		pair_state |= 0x01U;
	}

	if ((second_state & second_gpio->pin) != 0U) {
		pair_state |= 0x02U;
	}

	*out_pair_state = pair_state;

	return true;
}

