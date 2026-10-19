/*
 * task_dispatcher.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Dispatcher Sensor Executor.
 *
 * Получает разобранные команды от CAN Handler.
 * Подтверждает приём через ACK, исполняет общие сервисы F001..F007.
 * Физическая передача ответов принадлежит CAN Handler.
 *
 * Доменная маршрутизация Sensor будет добавлена отдельно.
 *
 */

#include "tasks/task_dispatcher.h"
#include "tasks/task_sensor_controller.h"
#include "tasks/task_watchdog.h"
#include "tasks/task_can_handler.h"

#include "app_config.h"
#include "app_flash.h"
#include "app_queues.h"
#include "app_safety.h"
#include "can_protocol.h"
#include "cmsis_os.h"
#include "main.h"

#include <string.h>

// --- Проверка адреса и чтение параметров ---

/*
 * F005 разрешает адрес только внутри семейства Sensor.
 * Занятость адреса другой платой здесь не проверяется.
 */
static bool Dispatcher_IsValidNodeId(uint8_t node_id) {
	return (node_id >= CAN_ADDR_SENSOR_BOARD_BASE)
			&& (node_id <= CAN_ADDR_SENSOR_BOARD_LAST);
}

/* Magic Key передаётся младшим байтом вперёд. */
static uint16_t Dispatcher_ReadLe16(const uint8_t *data) {
	return (uint16_t) data[0] | ((uint16_t) data[1] << 8U);
}

// --- Формирование метрики F007 ---

/*
 * Одна метрика занимает самостоятельный DATA-элемент:
 * metric_id uint16 LE, затем value uint32 LE.
 * EOT установлен для каждой метрики.
 */
static void Dispatcher_SendStatusMetric(uint16_t cmd_code, uint16_t metric_id,
		uint32_t value) {
	uint8_t data[CAN_DATA_PAYLOAD_MAX];

	data[0] = (uint8_t) (metric_id & 0xFFU);
	data[1] = (uint8_t) ((metric_id >> 8U) & 0xFFU);
	data[2] = (uint8_t) (value & 0xFFU);
	data[3] = (uint8_t) ((value >> 8U) & 0xFFU);
	data[4] = (uint8_t) ((value >> 16U) & 0xFFU);
	data[5] = (uint8_t) ((value >> 24U) & 0xFFU);

	CAN_SendData(cmd_code, CAN_DATA_SEQ_EOT_MASK, data, sizeof(data));
}

// --- F001: информация о плате ---

/*
 * Ответ: device_type, fw_major, fw_minor, channel_count, UID[12].
 * Фрагменты DATA: 0x00, 0x01, 0x82; затем DONE.
 * channel_count сообщает ёмкость платы, а не готовность датчиков.
 */
static void Dispatcher_HandleGetDeviceInfo(void) {
	uint8_t uid[12];
	uint8_t data[CAN_DATA_PAYLOAD_MAX];

	AppConfig_GetMCU_UID(uid);

	data[0] = CAN_DEVICE_TYPE_SENSOR;
	data[1] = FW_REV_MAJOR;
	data[2] = FW_REV_MINOR;
	data[3] = CAN_SENSOR_CHANNELS_DEFAULT;
	data[4] = uid[0];
	data[5] = uid[1];

	CAN_SendData(CAN_CMD_SRV_GET_DEVICE_INFO, 0x00U, data, sizeof(data));

	memcpy(data, &uid[2], 6U);

	CAN_SendData(CAN_CMD_SRV_GET_DEVICE_INFO, 0x01U, data, sizeof(data));

	memset(data, 0, sizeof(data));
	memcpy(data, &uid[8], 4U);

	CAN_SendData(CAN_CMD_SRV_GET_DEVICE_INFO,
			(uint8_t) (CAN_DATA_SEQ_EOT_MASK | 0x02U), data, sizeof(data));

	CAN_SendDone(CAN_CMD_SRV_GET_DEVICE_INFO, 0U);
}

// --- F004: UID микроконтроллера ---

/* 12 байт UID передаются двумя DATA-фрагментами, затем DONE. */
static void Dispatcher_HandleGetUid(void) {
	uint8_t uid[12];

	AppConfig_GetMCU_UID(uid);

	CAN_SendData(CAN_CMD_SRV_GET_UID, 0x00U, &uid[0], 6U);
	CAN_SendData(CAN_CMD_SRV_GET_UID, (uint8_t) (CAN_DATA_SEQ_EOT_MASK | 0x01U),
			&uid[6], 6U);

	CAN_SendDone(CAN_CMD_SRV_GET_UID, 0U);
}

// --- F007: общая диагностика транспорта ---

/*
 * Все 18 метрик берутся из одного снимка CAN Handler.
 * Здесь нет показаний датчиков или оценки готовности анализатора.
 */
static void Dispatcher_HandleGetStatus(void) {
	CanDiagnostics_t diagnostics;

	CAN_Diagnostics_GetSnapshot(&diagnostics);

	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_RX_TOTAL, diagnostics.rx_total);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_TX_TOTAL, diagnostics.tx_total);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_RX_QUEUE_OVERFLOW, diagnostics.rx_queue_overflow);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_TX_QUEUE_OVERFLOW, diagnostics.tx_queue_overflow);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_DISPATCHER_OVERFLOW, diagnostics.dispatcher_queue_overflow);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_DROP_NOT_EXT, diagnostics.dropped_not_ext);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_DROP_WRONG_DST, diagnostics.dropped_wrong_dst);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_DROP_WRONG_TYPE, diagnostics.dropped_wrong_type);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_DROP_WRONG_DLC, diagnostics.dropped_wrong_dlc);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_TX_MAILBOX_TIMEOUT, diagnostics.tx_mailbox_timeout);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_TX_HAL_ERROR, diagnostics.tx_hal_error);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_ERROR_CALLBACK, diagnostics.can_error_callback_count);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_ERROR_WARNING, diagnostics.error_warning_count);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_ERROR_PASSIVE, diagnostics.error_passive_count);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_BUS_OFF, diagnostics.bus_off_count);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_LAST_HAL_ERROR, diagnostics.last_hal_error);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_LAST_ESR, diagnostics.last_esr);
	Dispatcher_SendStatusMetric(CAN_CMD_SRV_GET_STATUS,
	CAN_STATUS_APP_QUEUE_OVERFLOW, diagnostics.app_queue_overflow);

	CAN_SendDone(CAN_CMD_SRV_GET_STATUS, 0U);
}

// --- Обработка общих сервисов ---

/*
 * ACK уже отправлен основным циклом.
 * Проверка параметров и окончательный ответ принадлежат обработчику.
 * Magic Key расположен в command->data[0..1].
 */
static void Dispatcher_HandleServiceCommand(const ParsedCanCommand_t *command) {
	switch (command->cmd_code) {
	case CAN_CMD_SRV_GET_DEVICE_INFO:
		Dispatcher_HandleGetDeviceInfo();
		break;

	case CAN_CMD_SRV_REBOOT:
		if ((command->data_len < 2U)
				|| (Dispatcher_ReadLe16(command->data) != SRV_MAGIC_REBOOT)) {
			CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_KEY);
			break;
		}

		AppSafety_PrepareReset();
		CAN_SendDone(command->cmd_code, 0U);

		/*
		 * Окно отправки: 100 тиков, сейчас 100 мс.
		 * Ожидание не гарантирует доставку CAN-ответа.
		 */
		if (osDelay(100U) != osOK) {
			Error_Handler();
		}

		NVIC_SystemReset();
		break;

	case CAN_CMD_SRV_FLASH_COMMIT:
		if (AppConfig_Commit()) {
			CAN_SendDone(command->cmd_code, 0U);
		} else {
			CAN_SendNack(command->cmd_code, CAN_ERR_FLASH_WRITE);
		}
		break;

	case CAN_CMD_SRV_GET_UID:
		Dispatcher_HandleGetUid();
		break;

	case CAN_CMD_SRV_SET_NODE_ID:
		if (!Dispatcher_IsValidNodeId(command->device_id)) {
			CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
			break;
		}

		/*
		 * ACK сформирован со старым адресом.
		 * Новый адрес применяется в RAM и direct-фильтре до DONE.
		 * Для сохранения во Flash требуется отдельная F003.
		 */
		AppConfig_SetPerformerID(command->device_id);
		CAN_UpdateDirectFilter(command->device_id);
		CAN_SendDone(command->cmd_code, command->device_id);
		break;

	case CAN_CMD_SRV_FACTORY_RESET:
		if ((command->data_len < 2U)
				|| (Dispatcher_ReadLe16(command->data)
						!= SRV_MAGIC_FACTORY_RESET)) {
			CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_KEY);
			break;
		}

		AppSafety_PrepareReset();

		if (AppConfig_FactoryReset()) {
			CAN_SendDone(command->cmd_code, 0U);
		} else {
			CAN_SendNack(command->cmd_code, CAN_ERR_FLASH_WRITE);
		}

		/*
		 * После результата стирания выполняем reset,
		 * в том числе при ошибке. Текущий RAM-адрес до сброса
		 * сохраняется для отправки результата.
		 */
		if (osDelay(100U) != osOK) {
			Error_Handler();
		}

		NVIC_SystemReset();
		break;

	case CAN_CMD_SRV_GET_STATUS:
		Dispatcher_HandleGetStatus();
		break;

	default:
		CAN_SendNack(command->cmd_code, CAN_ERR_UNKNOWN_CMD);
		break;
	}
}

// --- Передача команды задаче Sensor ---

/*
 * Dispatcher уже отправил ACK.
 * В очередь передаётся копия команды.
 * Окончательный ответ формирует задача Sensor.
 * При отказе очереди используется общий DEVICE_BUSY.
 */
static void Dispatcher_QueueSensorCommand(const ParsedCanCommand_t *command) {
	SensorCommand_t sensor_command = { 0 };

	sensor_command.cmd_code = command->cmd_code;
	sensor_command.device_id = command->device_id;
	sensor_command.data_len = command->data_len;
	memcpy(sensor_command.data, command->data, sizeof(sensor_command.data));

	if (osMessageQueuePut(sensor_queueHandle, &sensor_command, 0U, 0U)
			!= osOK) {
		CAN_Diagnostics_RecordAppQueueOverflow();
		CAN_SendNack(command->cmd_code, CAN_ERR_DEVICE_BUSY);
        return;
    }
    if ((osThreadFlagsSet(task_sensorHandle, FLAG_SENSOR_COMMAND)
            & osFlagsError) != 0U) {
        Error_Handler();
    }
}

// --- Настройка комплектации Sensor ---

/*
 * Вызывается после ACK при маршрутизации команды маски.
 * Dispatcher формирует ответы; RAM-конфигурацией и mutex
 * владеет app_flash.
 *
 * Физические входы не читаются, запись Flash не выполняется.
 * Допустимый диапазон маски проверяется перед изменением конфигурации.
 */
static void Dispatcher_HandleSensorConfig(const ParsedCanCommand_t *command) {
	uint32_t mask;

	switch (command->cmd_code) {
	case CAN_CMD_SENSOR_GET_INSTALLED_MASK: {
		uint8_t data[4];

		mask = AppConfig_GetInstalledSensorMask();

		data[0] = (uint8_t) (mask & 0xFFU);
		data[1] = (uint8_t) ((mask >> 8U) & 0xFFU);
		data[2] = (uint8_t) ((mask >> 16U) & 0xFFU);
		data[3] = (uint8_t) ((mask >> 24U) & 0xFFU);

		CAN_SendData(command->cmd_code,
		CAN_DATA_SEQ_EOT_MASK, data, sizeof(data));
		CAN_SendDone(command->cmd_code, 0U);
		break;
	}

	case CAN_CMD_SENSOR_SET_INSTALLED_MASK: {
		/*
		 * Проверяем параметры до передачи в доменную очередь.
		 * BUSY и применение маски проверит сама задача Sensor.
		 */
		if (command->data_len < 4U) {
			CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
			return;
		}

		mask = (uint32_t) command->data[0] | ((uint32_t) command->data[1] << 8U)
				| ((uint32_t) command->data[2] << 16U)
				| ((uint32_t) command->data[3] << 24U);

		if (!AppConfig_IsInstalledSensorMaskValid(mask)) {
			CAN_SendNack(command->cmd_code, CAN_ERR_INVALID_PARAM);
			return;
		}

		Dispatcher_QueueSensorCommand(command);
		break;
	}

	default:
		CAN_SendNack(command->cmd_code, CAN_ERR_UNKNOWN_CMD);
		break;
	}
}

// --- Основной цикл Dispatcher ---

/*
 * Ожидает команды из dispatcher_queue.
 * Heartbeat подтверждает продвижение задачи, но не успех команды.
 * При пустой очереди периодическое пробуждение является штатным.
 */
void app_start_task_dispatcher(void *argument) {
	ParsedCanCommand_t command;
	(void) argument;

	const uint32_t idle_wait_ticks = (APP_WATCHDOG_TASK_IDLE_TIMEOUT_MS
			* osKernelGetTickFreq()) / 1000U;

	for (;;) {
		osStatus_t queue_status = osMessageQueueGet(dispatcher_queueHandle,
				&command, NULL, idle_wait_ticks);

		if (queue_status == osErrorTimeout) {
			AppWatchdog_Heartbeat(APP_WDG_CLIENT_DISPATCHER);
			continue;
		}

		/* Ошибка очереди не является подтверждением прогресса. */
		if (queue_status != osOK) {
			continue;
		}
		AppWatchdog_Heartbeat(APP_WDG_CLIENT_DISPATCHER);
		CAN_SendAck(command.cmd_code);

		// --- Маршрутизация команды ---

		if ((command.cmd_code >= CAN_CMD_SRV_GET_DEVICE_INFO)
				&& (command.cmd_code <= CAN_CMD_SRV_GET_STATUS)) {
			Dispatcher_HandleServiceCommand(&command);
		} else if ((command.cmd_code == CAN_CMD_SENSOR_GET_INSTALLED_MASK)
				|| (command.cmd_code == CAN_CMD_SENSOR_SET_INSTALLED_MASK)) {
			Dispatcher_HandleSensorConfig(&command);
		} else if ((command.cmd_code == CAN_CMD_SENSOR_SEARCH_POSITION)
				|| (command.cmd_code == CAN_CMD_SENSOR_READ_STATE)) {
			Dispatcher_QueueSensorCommand(&command);
		} else {
			CAN_SendNack(command.cmd_code, CAN_ERR_UNKNOWN_CMD);
		}
	}
}

