/*
 * device_mapping.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#include "device_mapping.h"

#include <stddef.h>

// --- Карта логических каналов ---

/*
 * Владелец назначений — device_mapping.
 * Индексы таблицы совпадают с логическими номерами каналов.
 *
 * Нулевой канал не используется и отклоняется до чтения таблицы.
 * Каналы 12..18 соответствуют резервным входам XS12..XS18.
 * Каналы 19 и 20 — герконы воды и отходов на XS19 и XS20.
 * Наличие записи не означает, что датчик установлен.
 */
static const SensorInput_t channel_inputs[] = { [0] = SENSOR_INPUT_COUNT,

[SENSOR_CHANNEL_WASH_STATION] =
SENSOR_INPUT_XS1,

[SENSOR_CHANNEL_MIXER_HORIZONTAL_1] =
SENSOR_INPUT_XS2,

[SENSOR_CHANNEL_MIXER_HORIZONTAL_2] =
SENSOR_INPUT_XS3,

[SENSOR_CHANNEL_MIXER_VERTICAL] =
SENSOR_INPUT_XS4,

[SENSOR_CHANNEL_DISPENSER_HORIZONTAL_1] =
SENSOR_INPUT_XS5,

[SENSOR_CHANNEL_DISPENSER_HORIZONTAL_2] =
SENSOR_INPUT_XS6,

[SENSOR_CHANNEL_DISPENSER_VERTICAL] =
SENSOR_INPUT_XS7,

[SENSOR_CHANNEL_SAMPLE_REAGENT_ROTOR] =
SENSOR_INPUT_XS8,

[SENSOR_CHANNEL_REACTION_ROTOR_1] =
SENSOR_INPUT_XS9,

[SENSOR_CHANNEL_REACTION_ROTOR_2] =
SENSOR_INPUT_XS10,

[SENSOR_CHANNEL_DISPENSER_OPTICAL] =
SENSOR_INPUT_XS11,

[SENSOR_CHANNEL_RESERVE_1] =
SENSOR_INPUT_XS12,

[SENSOR_CHANNEL_RESERVE_2] =
SENSOR_INPUT_XS13,

[SENSOR_CHANNEL_RESERVE_3] =
SENSOR_INPUT_XS14,

[SENSOR_CHANNEL_RESERVE_4] =
SENSOR_INPUT_XS15,

[SENSOR_CHANNEL_RESERVE_5] =
SENSOR_INPUT_XS16,

[SENSOR_CHANNEL_RESERVE_6] =
SENSOR_INPUT_XS17,

[SENSOR_CHANNEL_RESERVE_7] =
SENSOR_INPUT_XS18,

[SENSOR_CHANNEL_WATER] =
SENSOR_INPUT_XS19,

[SENSOR_CHANNEL_WASTE] =
SENSOR_INPUT_XS20 };

// --- Получение соответствия ---

/*
 * Текущая карта содержит непрерывный диапазон каналов 1..20.
 * Проверяем номер до обращения к таблице.
 * Состояние периферии и конфигурацию функция не изменяет.
 */
bool DeviceMapping_GetInput(uint8_t channel, SensorInput_t *out_input) {
	if ((out_input == NULL) || (channel == 0U)
			|| (channel >= (sizeof(channel_inputs) / sizeof(channel_inputs[0])))) {
		return false;
	}

	*out_input = channel_inputs[channel];
	return true;
}

