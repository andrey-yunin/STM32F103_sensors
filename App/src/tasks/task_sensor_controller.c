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
#include "tasks/task_watchdog.h"
#include "can_protocol.h"
#include "app_safety.h"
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

// --- Занятость поисковым заданием ---

/*
 * Изменяется только задачей Sensor.
 * EXTI фиксирует обнаружение, но не освобождает задание:
 * результат ещё требуется передать Дирижёру.
 * Другие задачи могут читать признак занятости.
 */
static volatile bool sensor_search_busy = false;

bool SensorController_IsBusy(void) {
	return sensor_search_busy;
}

/*
 * Завершает поисковое задание, не меняя состояние журнала.
 * В DETECTED обработчик EXTI продолжает сохранять переходы.
 */
void SensorController_CompleteSearch(void) {
	sensor_search_busy = false;
}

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

// --- Получение результата обнаружения ---

/*
 * Копирует initial для формирования ответа задачей Sensor.
 * Проверка действительности и копирование защищены от EXTI.
 * Чтение не потребляет результат и не очищает историю.
 */
bool SensorController_GetDetection(SensorExtiSample_t *out_sample) {
	if (out_sample == NULL) {
		return false;
	}

	SensorExtiSample_t sample;
	const uint32_t primask = __get_PRIMASK();
	__disable_irq();

	const bool valid = sensor_observation.initial_valid;
	if (valid) {
		sample = sensor_observation.initial;
	}

	__set_PRIMASK(primask);

	if (!valid) {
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
bool SensorController_BeginObservation(uint8_t both_light_state,
		SensorExtiSample_t *out_initial) {
	if ((out_initial == NULL) || (both_light_state > 0x03U)
			|| (task_sensorHandle == NULL)
			|| (osThreadGetId() != task_sensorHandle) || sensor_search_busy) {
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
	sensor_search_busy = true;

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

	*out_initial = sample;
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
	sensor_search_busy = false;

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

// --- Применение комплектации ---

/*
 * Выполняется задачей Sensor после ACK от Dispatcher.
 * Проверка BUSY и изменение маски принадлежат одной задаче.
 * При отказе конфигурация сохраняется.
 */
static void SensorController_HandleSetMask(const SensorCommand_t *command) {
	if (command->data_len < 4U) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
		return;
	}

	const uint32_t mask = (uint32_t) command->data[0]
			| ((uint32_t) command->data[1] << 8U)
			| ((uint32_t) command->data[2] << 16U)
			| ((uint32_t) command->data[3] << 24U);

	if (!AppConfig_IsInstalledSensorMaskValid(mask)) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
		return;
	}

	if (SensorController_IsBusy()) {
		CAN_SendNack(command->cmd_code, CAN_ERR_DEVICE_BUSY);
		return;
	}

	if (!AppConfig_SetInstalledSensorMask(mask)) {
		Error_Handler();
		return;
	}

	CAN_SendDone(command->cmd_code, 0U);
}

// --- Ответ поиска старта дозатора ---

/* Контекст принадлежит задаче Sensor и действителен, пока установлен BUSY. */
static SensorCommand_t sensor_search_command;

/*
 * Единый payload: ресурс, тип, номер, сырые GPIO, found, резерв.
 * Для START дозатора свет на обоих датчиках соответствует GPIO 00.
 */
static void SensorController_SendStartData(const SensorCommand_t *command,
		uint8_t sequence, const SensorExtiSample_t *sample) {
	const uint8_t data[CAN_DATA_PAYLOAD_MAX] = { command->device_id,
			command->data[0], command->data[1], sample->pair_state,
					(sample->pair_state == 0U) ? 1U : 0U, 0U };
	CAN_SendData(command->cmd_code, sequence, data, sizeof(data));
}

/*
 * Этот блок реализует START дозатора; WORK и другие механизмы
 * пока не исполняются. Проверки предшествуют изменению наблюдения.
 */
static void SensorController_HandleSearch(const SensorCommand_t *command) {
	if (command->device_id != CAN_SENSOR_RESOURCE_DISPENSER_DISC) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_DEVICE_ID);
		return;
	}
	if ((command->data_len != sizeof(command->data))
			|| (command->data[0] != CAN_SENSOR_POSITION_START)
			|| (command->data[1] != 0U) || (command->data[2] != 0U)
			|| (command->data[3] != 0U) || (command->data[4] != 0U)) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
		return;
	}
	if (SensorController_IsBusy()) {
		CAN_SendNack(command->cmd_code, CAN_ERR_DEVICE_BUSY);
		return;
	}

	const uint32_t required = (1UL
			<< (SENSOR_CHANNEL_DISPENSER_HORIZONTAL_1 - 1U))
			| (1UL << (SENSOR_CHANNEL_DISPENSER_HORIZONTAL_2 - 1U));
	if ((AppConfig_GetInstalledSensorMask() & required) != required) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_DEVICE_ID);
		return;
	}

	SensorExtiSample_t initial;
	sensor_search_command = *command;
	if (!SensorController_BeginObservation(0U, &initial)) {
		Error_Handler();
		return;
	}

	if (initial.pair_state == 0U) {
		SensorController_SendStartData(command, CAN_DATA_SEQ_EOT_MASK,
				&initial);
		SensorController_CompleteSearch();
		CAN_SendDone(command->cmd_code, command->device_id);
	} else {
		SensorController_SendStartData(command, 0U, &initial);
	}
}

// --- Свежее состояние START дозатора ---

/*
 * Выполняется задачей Sensor после ACK от Dispatcher.
 * Проверяет запрос и комплектацию, читает GPIO заново.
 * Возвращает состояние пары и признак выполнения условия START.
 * Переполнение истории наблюдения завершает READ_STATE доменным NACK,
 * без успешного DATA/DONE. Проверки параметров и комплектации приоритетны.
 *
 * Поиск, BUSY и сохранённую историю не изменяет.
 * Текущий блок поддерживает только START дозатора.
 */
static void SensorController_HandleReadState(const SensorCommand_t *command) {
	if (command->device_id != CAN_SENSOR_RESOURCE_DISPENSER_DISC) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_DEVICE_ID);
		return;
	}

	if ((command->data_len != sizeof(command->data))
			|| (command->data[0] != CAN_SENSOR_POSITION_START)
			|| (command->data[1] != 0U) || (command->data[2] != 0U)
			|| (command->data[3] != 0U) || (command->data[4] != 0U)) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
		return;
	}

	const uint32_t required = (1UL
			<< (SENSOR_CHANNEL_DISPENSER_HORIZONTAL_1 - 1U))
			| (1UL << (SENSOR_CHANNEL_DISPENSER_HORIZONTAL_2 - 1U));

	if ((AppConfig_GetInstalledSensorMask() & required) != required) {
		CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_DEVICE_ID);
		return;
	}

	SensorExtiSample_t current;

	/*
	 * Состояние GPIO и признак неисправности относятся к одному чтению:
	 * EXTI не может изменить журнал между проверкой overflow и снимком.
	 * CAN вызывается после восстановления исходного PRIMASK.
	 * Чтение не снимает отказ и не очищает сохранённую историю.
	 */
	const uint32_t primask = __get_PRIMASK();
	__disable_irq();
	const bool history_overflow = sensor_observation.history_overflow;
	const bool read_ok = SensorController_ReadDispenserPair(&current);
	__set_PRIMASK(primask);

	if (history_overflow) {
		CAN_SendNack(command->cmd_code, CAN_ERR_SENSOR_HISTORY_OVERFLOW);
		return;
	}

	if (!read_ok) {
		Error_Handler();
		return;
	}

	SensorController_SendStartData(command, CAN_DATA_SEQ_EOT_MASK, &current);
	CAN_SendDone(command->cmd_code, command->device_id);
}

/*
 * Обслуживается до следующей команды. EXTI уже сохранил снимок.
 * После снятия BUSY повторного ответа нет, журнал продолжает регистрацию.
 */
static void SensorController_ServiceDetection(void) {
	if (!SensorController_IsBusy()) {
		return;
	}
	SensorExtiSample_t detected;
	if (!SensorController_GetDetection(&detected)) {
		return;
	}
	SensorController_SendStartData(&sensor_search_command,
			(uint8_t) (CAN_DATA_SEQ_EOT_MASK | 1U), &detected);
	SensorController_CompleteSearch();
	CAN_SendDone(sensor_search_command.cmd_code,
			sensor_search_command.device_id);
}

// --- Основной цикл Sensor ---

/*
 * Очередь хранит команды; флаги пробуждают по команде или обнаружению.
 * Между командами приоритет имеет сохранённое обнаружение.
 * Timeout используется для heartbeat, не для опроса GPIO.
 */
void app_start_task_sensor(void *argument) {
	SensorCommand_t command;
	(void) argument;
	const uint32_t idle_wait_ticks = (APP_WATCHDOG_TASK_IDLE_TIMEOUT_MS
			* osKernelGetTickFreq()) / 1000U;
	if ((sensor_queueHandle == NULL) || (idle_wait_ticks == 0U)) {
		Error_Handler();
		return;
	}
	AppWatchdog_Heartbeat(APP_WDG_CLIENT_SENSOR);

	for (;;) {
		if (AppSafety_IsResetPending()) {
			SensorController_EndObservation();
			if (osDelay(idle_wait_ticks) != osOK) {
				Error_Handler();
				return;
			}
			AppWatchdog_Heartbeat(APP_WDG_CLIENT_SENSOR);
			continue;
		}
		if (SensorController_HasExtiCaptureFault()) {
			Error_Handler();
			return;
		}
		SensorController_ServiceDetection();

		const osStatus_t status = osMessageQueueGet(sensor_queueHandle,
				&command, NULL, 0U);
		if (status == osOK) {
			switch (command.cmd_code) {
			case CAN_CMD_SENSOR_SET_INSTALLED_MASK:
				SensorController_HandleSetMask(&command);
				break;

			case CAN_CMD_SENSOR_SEARCH_POSITION:
				SensorController_HandleSearch(&command);
				break;

			case CAN_CMD_SENSOR_READ_STATE:
				SensorController_HandleReadState(&command);
				break;

			default:
				CAN_SendNack(command.cmd_code, CAN_ERR_UNKNOWN_CMD);
				break;
			}

			AppWatchdog_Heartbeat(APP_WDG_CLIENT_SENSOR);
			continue;
		}
		if (status != osErrorResource) {
			Error_Handler();
			return;
		}

		const uint32_t flags = osThreadFlagsWait(
		FLAG_SENSOR_COMMAND | FLAG_SENSOR_DETECTED,
		osFlagsWaitAny, idle_wait_ticks);
		if ((flags != osFlagsErrorTimeout) && ((flags & osFlagsError) != 0U)) {
			Error_Handler();
			return;
		}
		AppWatchdog_Heartbeat(APP_WDG_CLIENT_SENSOR);
	}
}

