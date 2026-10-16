/*
 * task_sensor_controller.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#include "tasks/task_sensor_controller.h"
#include "app_flash.h"
#include "device_mapping.h"
#include "app_config.h"
#include "app_queues.h"
#include "main.h"

#include <stddef.h>

// --- Состояния наблюдения ---

/*
 * Задача начинает и завершает наблюдение.
 * EXTI переводит SEARCHING в DETECTED при обнаружении.
 * IDLE запрещает регистрацию новых переходов.
 */
typedef enum {
	SENSOR_OBSERVATION_IDLE = 0,
	SENSOR_OBSERVATION_SEARCHING,
	SENSOR_OBSERVATION_DETECTED
} SensorObservationState_t;

// --- История одного наблюдения ---

#define SENSOR_HISTORY_CAPACITY 32U

/*
 * initial — снимок обнаружения; действителен при initial_valid.
 * latest  — последний зарегистрированный снимок.
 * history — изменения после обнаружения.
 *
 * Состояние операции и сохранённые данные разделены:
 * переход в IDLE не удаляет историю и начальный снимок.
 * Новое наблюдение сбрасывает признаки действительности
 * и счётчик записей.
 */
typedef struct {
	SensorObservationState_t state;

	SensorExtiSample_t initial;
	SensorExtiSample_t latest;
	SensorExtiSample_t history[SENSOR_HISTORY_CAPACITY];

	uint8_t history_count;
	bool initial_valid;
	bool latest_valid;
	bool history_overflow;
} SensorObservation_t;

/*
 * EXTI записывает структуры непосредственно в хранилище.
 * Счётчик увеличивается после заполнения элемента.
 * Чтение составных данных задачей и сброс наблюдения
 * требуют короткой критической секции.
 */
static volatile SensorObservation_t sensor_observation = { .state =
		SENSOR_OBSERVATION_IDLE };

// --- Ошибка регистрации ---

/*
 * Ошибка чтения или уведомления хранится отдельно
 * от состояния операции и переполнения истории.
 */
static volatile bool sensor_exti_capture_fault = false;

bool SensorController_HasExtiCaptureFault(void) {
	return sensor_exti_capture_fault;
}

/*
 * Электрическое состояние пары при свете на обоих датчиках.
 * Задаётся до включения регистрации и не меняется во время неё.
 */
static uint8_t sensor_both_light_state;

// --- Чтение установленных входов ---

/*
 * Контроллер получает комплектацию один раз на проход.
 * Результат собирается локально и возвращается только целиком.
 */
bool SensorController_ReadRaw(SensorRawSnapshot_t *out_snapshot) {
	if (out_snapshot == NULL) {
		return false;
	}

	SensorRawSnapshot_t snapshot = { .installed_mask =
			AppConfig_GetInstalledSensorMask(), .input_state = 0U };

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
			snapshot.input_state |= bit;
		}
	}

	*out_snapshot = snapshot;
	return true;
}

// --- Формирование снимка пары ---

/*
 * Используется обработчиком EXTI и задачей Sensor.
 * Читает входы и заполняет структуру без изменения истории.
 */
bool SensorController_ReadDispenserPair(SensorExtiSample_t *out_sample) {
	if (out_sample == NULL) {
		return false;
	}

	SensorExtiSample_t sample = { .timestamp_ms = HAL_GetTick(),
			.first_channel = SENSOR_CHANNEL_DISPENSER_HORIZONTAL_1,
			.second_channel = SENSOR_CHANNEL_DISPENSER_HORIZONTAL_2,
			.pair_state = 0U };

	if (!SensorInputs_ReadRawPair(SENSOR_INPUT_XS5, SENSOR_INPUT_XS6,
			&sample.pair_state)) {
		return false;
	}

	*out_sample = sample;
	return true;
}

// --- Уведомление задачи об обнаружении ---

/*
 * Пробуждает задачу Sensor для подготовки сообщения Дирижёру.
 * Снимок обнаружения уже сохранён в initial.
 * Сам CAN-кадр здесь не формируется.
 */
static bool SensorController_NotifyDetected(void) {
	uint32_t result = osThreadFlagsSet(task_sensorHandle,
	FLAG_SENSOR_DETECTED);

	if ((result & osFlagsError) != 0U) {
		sensor_exti_capture_fault = true;
		return false;
	}

	return true;
}

// --- Начало наблюдения ---

/*
 * Выполняется только задачей Sensor после запуска RTOS.
 * Сброс счётчиков и начальное чтение неделимы относительно EXTI.
 * Память массива не обнуляется: действительны только записи
 * с индексами меньше history_count.
 */
bool SensorController_BeginObservation(uint8_t both_light_state) {
	if ((both_light_state > 0x03U) || (task_sensorHandle == NULL)
			|| (osThreadGetId() != task_sensorHandle)
			|| (sensor_observation.state != SENSOR_OBSERVATION_IDLE)) {
		return false;
	}

	uint32_t result = osThreadFlagsClear(FLAG_SENSOR_DETECTED);
	if ((result & osFlagsError) != 0U) {
		return false;
	}

	SensorExtiSample_t sample;
	uint32_t primask = __get_PRIMASK();
	__disable_irq();

	if (!SensorController_ReadDispenserPair(&sample)) {
		sensor_exti_capture_fault = true;
		__set_PRIMASK(primask);
		return false;
	}

	sensor_both_light_state = both_light_state;
	sensor_exti_capture_fault = false;

	sensor_observation.history_count = 0U;
	sensor_observation.history_overflow = false;
	sensor_observation.initial_valid = false;
	sensor_observation.latest = sample;
	sensor_observation.latest_valid = true;

	bool detected = (sample.pair_state == sensor_both_light_state);

	if (detected) {
		sensor_observation.initial = sample;
		sensor_observation.initial_valid = true;
		sensor_observation.state = SENSOR_OBSERVATION_DETECTED;
	} else {
		sensor_observation.state = SENSOR_OBSERVATION_SEARCHING;
	}

	__set_PRIMASK(primask);

	if (detected && !SensorController_NotifyDetected()) {
		SensorController_EndObservation();
		return false;
	}

	return true;
}

// --- Завершение наблюдения ---

/*
 * Задача выключает регистрацию, не удаляя историю.
 * Следующее BeginObservation начинает новую историю.
 */
void SensorController_EndObservation(void) {
	uint32_t primask = __get_PRIMASK();
	__disable_irq();

	sensor_observation.state = SENSOR_OBSERVATION_IDLE;

	__set_PRIMASK(primask);
}

// --- Регистрация из EXTI ---

/*
 * Вызывается по прерыванию любого входа пары.
 *
 * Читает пару, заполняет экземпляр структуры и сравнивает
 * состояние с предыдущим зарегистрированным снимком.
 *
 * При первом обнаружении сохраняет initial и сразу
 * уведомляет задачу. Предварительные переходы в массив
 * не записываются.
 *
 * После обнаружения структуры записываются прямо в history.
 * Повторного уведомления об обнаружении нет.
 */
void SensorController_OnExti(uint16_t gpio_pin) {
	if (sensor_observation.state == SENSOR_OBSERVATION_IDLE) {
		return;
	}

	if ((gpio_pin != Opt_sens_5_Pin) && (gpio_pin != Opt_sens_6_Pin)) {
		return;
	}

	SensorExtiSample_t sample;

	if (!SensorController_ReadDispenserPair(&sample)) {
		sensor_exti_capture_fault = true;
		return;
	}

	if (sensor_observation.latest_valid
			&& (sample.pair_state == sensor_observation.latest.pair_state)) {
		return;
	}

	sensor_observation.latest = sample;
	sensor_observation.latest_valid = true;

	if (sensor_observation.state == SENSOR_OBSERVATION_SEARCHING) {
		if (sample.pair_state == sensor_both_light_state) {
			sensor_observation.initial = sample;
			sensor_observation.initial_valid = true;
			sensor_observation.state = SENSOR_OBSERVATION_DETECTED;

			(void) SensorController_NotifyDetected();
		}

		return;
	}

	uint8_t index = sensor_observation.history_count;

	if (index < SENSOR_HISTORY_CAPACITY) {
		sensor_observation.history[index] = sample;
		sensor_observation.history_count = (uint8_t) (index + 1U);
	} else {
		sensor_observation.history_overflow = true;
	}
}
