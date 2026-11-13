/*
 * task_can_handler.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

// --- Зависимости ---
#include "tasks/task_can_handler.h"
#include "tasks/task_watchdog.h"
#include "app_config.h"
#include "app_flash.h"
#include "app_queues.h"
#include "can_protocol.h"
#include "cmsis_os.h"
#include "main.h"

#include <stdbool.h>
#include <string.h>

/* Периферия настроена CubeMX в main.c. */
extern CAN_HandleTypeDef hcan;

// --- Параметры transport и диагностическое хранилище ---

/*
 * Ограничение ожидания свободного TX mailbox.
 * В задаче переводится из миллисекунд в тики RTOS.
 */
#define CAN_TX_MAILBOX_TIMEOUT_MS 10U

/*
 * Общее хранилище transport-показателей.
 * Внешние модули получают копию через GetSnapshot().
 */
static volatile CanDiagnostics_t g_can_diag;
	// --- Восстановление после bus-off (DDS-240 §2.6) ---
	static uint32_t s_busoff_window_tick;
	static uint8_t s_busoff_restarts;


// --- Аппаратные фильтры bxCAN ---

/*
 * Маска задана в координатах регистра фильтра bxCAN:
 * биты 19..26 — destination, 27..28 — message type, бит 2 — IDE.
 *
 * Source, priority и RTR аппаратной маской не проверяются.
 * Source и RTR проверяются программно; priority этой проверкой
 * не ограничивается.
 */
#define CAN_FILTER_MSGTYPE_DST_MASK (0x03FFUL << 19)
#define CAN_FILTER_IDE              (1UL << 2)

/*
 * Настраивает один 32-битный mask bank на COMMAND указанному адресату.
 * Оба банка направляют принятые кадры в FIFO0.
 * При отказе HAL запуск прекращается через Error_Handler().
 */
static void CAN_ConfigureFilterBank(uint8_t bank, uint8_t destination, uint8_t msg_type) {
	CAN_FilterTypeDef filter_config;
	uint32_t filter_id;
	uint32_t filter_mask;
	uint32_t filter_reg;

	memset(&filter_config, 0, sizeof(filter_config));

	filter_id = CAN_BUILD_ID(0U, msg_type, destination, 0U);
	filter_reg = (filter_id << 3) | CAN_FILTER_IDE;
	filter_mask = CAN_FILTER_MSGTYPE_DST_MASK | CAN_FILTER_IDE;

	filter_config.FilterBank = bank;
	filter_config.FilterMode = CAN_FILTERMODE_IDMASK;
	filter_config.FilterScale = CAN_FILTERSCALE_32BIT;
	filter_config.FilterIdHigh = (uint16_t) (filter_reg >> 16);
	filter_config.FilterIdLow = (uint16_t) (filter_reg & 0xFFFFU);
	filter_config.FilterMaskIdHigh = (uint16_t) (filter_mask >> 16);
	filter_config.FilterMaskIdLow = (uint16_t) (filter_mask & 0xFFFFU);
	filter_config.FilterFIFOAssignment = CAN_RX_FIFO0;
	filter_config.FilterActivation = ENABLE;
	filter_config.SlaveStartFilterBank = 14U;

	if (HAL_CAN_ConfigFilter(&hcan, &filter_config) != HAL_OK) {
		Error_Handler();
	}
}

/*
 * Вызывается сервисом F005 после изменения рабочего NodeID.
 * Допустимость адреса проверяет Dispatcher.
 * Broadcast bank 0 сохраняется.
 */
void CAN_UpdateDirectFilter(uint8_t destination) {
	CAN_ConfigureFilterBank(1U, destination, CAN_MSG_TYPE_COMMAND);
}

// --- Постановка ответа в TX-очередь ---

/*
 * Используется функциями CAN_Send* из контекста задач.
 * После успешной постановки пробуждает CAN Handler.
 * При отказе учитывает потерю; напрямую в mailbox не пишет.
 */
static void CAN_RecoverFromBusOff(void) {
	const uint32_t now = osKernelGetTickCount();

	if ((now - s_busoff_window_tick) > pdMS_TO_TICKS(10000U)) {
		s_busoff_window_tick = now;
		s_busoff_restarts = 0U;
	}

	// Лимит 3 рестарта за 10 с: далее отказ считается неустранимым.
	if (++s_busoff_restarts > 3U) {
		Error_Handler();
	}

	osDelay(100U);
	AppWatchdog_Heartbeat(APP_WDG_CLIENT_CAN);

	if (HAL_CAN_Stop(&hcan) != HAL_OK) {
		Error_Handler();
	}

	CAN_ConfigureFilterBank(0U, CAN_ADDR_BROADCAST, CAN_MSG_TYPE_COMMAND);
	CAN_ConfigureFilterBank(1U, (uint8_t) AppConfig_GetPerformerID(),
			CAN_MSG_TYPE_COMMAND);

	if (HAL_CAN_Start(&hcan) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_CAN_ActivateNotification(&hcan,
	CAN_IT_RX_FIFO0_MSG_PENDING |
	CAN_IT_RX_FIFO0_FULL |
	CAN_IT_RX_FIFO0_OVERRUN |
	CAN_IT_ERROR_WARNING |
	CAN_IT_ERROR_PASSIVE |
	CAN_IT_BUSOFF |
	CAN_IT_LAST_ERROR_CODE |
	CAN_IT_ERROR) != HAL_OK) {
		Error_Handler();
	}
}

static void CAN_QueueTxFrame(const CanTxFrame_t *tx_frame) {
	if (tx_frame == NULL) {
		return;
	}

	if (osMessageQueuePut(can_tx_queueHandle, tx_frame, 0U, 0U) == osOK) {
		(void) osThreadFlagsSet(task_can_handleHandle, FLAG_CAN_TX);
	} else {
		g_can_diag.tx_queue_overflow++;
	}
}

// --- Снимок диагностики ---

/*
 * Копирует показатели без сброса.
 * Сохраняет исходное состояние IRQ, включая уже запрещённые IRQ.
 */
void CAN_Diagnostics_GetSnapshot(CanDiagnostics_t *out) {
	uint32_t primask;

	if (out == NULL) {
		return;
	}

	primask = __get_PRIMASK();
	__disable_irq();

	memcpy(out, (const void*) &g_can_diag, sizeof(CanDiagnostics_t));

	__set_PRIMASK(primask);
}

// --- Регистрация ошибок внешними обработчиками ---

/* RX callback сообщает об отказе постановки в программную RX-очередь. */
void CAN_Diagnostics_RecordRxQueueOverflow(void) {
	g_can_diag.rx_queue_overflow++;
}

/* Dispatcher сообщает об отказе постановки в доменную очередь. */
void CAN_Diagnostics_RecordAppQueueOverflow(void) {
	g_can_diag.app_queue_overflow++;
}

/*
 * HAL error callback передаёт текущие HAL error и ESR.
 * Учитываются наблюдения установленных флагов; восстановления CAN здесь нет.
 */
void CAN_Diagnostics_RecordCanError(uint32_t hal_error, uint32_t esr) {
	g_can_diag.can_error_callback_count++;
	g_can_diag.last_hal_error = hal_error;
	g_can_diag.last_esr = esr;

	if ((esr & CAN_ESR_EWGF) != 0U) {
		g_can_diag.error_warning_count++;
	}

	if ((esr & CAN_ESR_EPVF) != 0U) {
		g_can_diag.error_passive_count++;
	}

	if ((esr & CAN_ESR_BOFF) != 0U) {
		g_can_diag.bus_off_count++;
	}
}

// --- Проверка входного transport-кадра ---

/*
 * Выполняется до разбора payload:
 * IDE -> RTR -> DLC -> type -> source -> destination.
 *
 * Неприемлемый кадр отбрасывается без ACK/NACK.
 * Новые счётчики для RTR/source не вводятся.
 */
static bool CAN_IsAcceptedCommand(const CanRxFrame_t *rx_frame) {
	uint8_t destination;
	uint8_t source;
	uint8_t node_id;

	if (rx_frame == NULL) {
		return false;
	}

	if (rx_frame->header.IDE != CAN_ID_EXT) {
		g_can_diag.dropped_not_ext++;
		return false;
	}

	if (rx_frame->header.RTR != CAN_RTR_DATA) {
		return false;
	}

	if (rx_frame->header.DLC != CAN_FRAME_DLC) {
		g_can_diag.dropped_wrong_dlc++;
		return false;
	}

	if (CAN_GET_MSG_TYPE(rx_frame->header.ExtId) != CAN_MSG_TYPE_COMMAND) {
		g_can_diag.dropped_wrong_type++;
		return false;
	}

	source = CAN_GET_SRC_ADDR(rx_frame->header.ExtId);

	if (source != CAN_ADDR_CONDUCTOR) {
		return false;
	}

	destination = CAN_GET_DST_ADDR(rx_frame->header.ExtId);
	node_id = (uint8_t) AppConfig_GetPerformerID();

	if ((destination != node_id) && (destination != CAN_ADDR_BROADCAST)) {
		g_can_diag.dropped_wrong_dst++;
		return false;
	}

	/*
	 * По протоколу DDS-240 биты 7..0 Extended CAN ID
	 * зарезервированы и должны быть нулевыми.
	 * Невалидный заголовок отбрасывается без ACK/NACK
	 * и без отдельного диагностического счётчика.
	 */
	if ((rx_frame->header.ExtId & 0xFFU) != 0U) {
		return false;
	}

	return true;
}

// --- Разбор принятой команды ---

/*
 * Вызывается только после transport-проверки.
 * cmd_code — little-endian, device_id — байт 2, data — байты 3..7.
 * Прикладной смысл параметров проверяет Dispatcher/домен.
 */
static void CAN_ParseCommand(const CanRxFrame_t *rx_frame,
		ParsedCanCommand_t *parsed_command) {
	memset(parsed_command, 0, sizeof(*parsed_command));

	parsed_command->cmd_code = (uint16_t) rx_frame->data[0]
			| ((uint16_t) rx_frame->data[1] << 8);

	parsed_command->device_id = rx_frame->data[2];

	memcpy(parsed_command->data, &rx_frame->data[3],
			sizeof(parsed_command->data));

	parsed_command->data_len = sizeof(parsed_command->data);
}

// --- Формирование ACK ---

/*
 * Вызывается Dispatcher при принятии команды к обработке.
 * Полное обнуление обеспечивает нулевые неиспользуемые байты.
 */
void CAN_SendAck(uint16_t cmd_code) {
	CanTxFrame_t tx_frame;

	memset(&tx_frame, 0, sizeof(tx_frame));

	tx_frame.header.ExtId = CAN_BUILD_ID(CAN_PRIORITY_NORMAL, CAN_MSG_TYPE_ACK,
			CAN_ADDR_CONDUCTOR, (uint8_t )AppConfig_GetPerformerID());

	tx_frame.header.IDE = CAN_ID_EXT;
	tx_frame.header.RTR = CAN_RTR_DATA;
	tx_frame.header.DLC = CAN_FRAME_DLC;

	tx_frame.data[0] = (uint8_t) (cmd_code & 0xFFU);
	tx_frame.data[1] = (uint8_t) ((cmd_code >> 8) & 0xFFU);

	CAN_QueueTxFrame(&tx_frame);
}

// --- Формирование NACK ---

/* Код команды и код ошибки передаются little-endian. */
void CAN_SendNack(uint16_t cmd_code, uint16_t error_code) {
	CanTxFrame_t tx_frame;

	memset(&tx_frame, 0, sizeof(tx_frame));

	tx_frame.header.ExtId = CAN_BUILD_ID(CAN_PRIORITY_NORMAL, CAN_MSG_TYPE_NACK,
			CAN_ADDR_CONDUCTOR, (uint8_t )AppConfig_GetPerformerID());

	tx_frame.header.IDE = CAN_ID_EXT;
	tx_frame.header.RTR = CAN_RTR_DATA;
	tx_frame.header.DLC = CAN_FRAME_DLC;

	tx_frame.data[0] = (uint8_t) (cmd_code & 0xFFU);
	tx_frame.data[1] = (uint8_t) ((cmd_code >> 8) & 0xFFU);
	tx_frame.data[2] = (uint8_t) (error_code & 0xFFU);
	tx_frame.data[3] = (uint8_t) ((error_code >> 8) & 0xFFU);

	CAN_QueueTxFrame(&tx_frame);
}

// --- Формирование DATA ---

/*
 * cmd_code сохранён в API, но в DATA payload не кодируется.
 * sequence_info задаёт вызывающий обработчик команды.
 * Длина ограничивается шестью байтами.
 */
void CAN_SendData(uint16_t cmd_code, uint8_t sequence_info, const uint8_t *data,
		uint8_t len) {
	CanTxFrame_t tx_frame;
	uint8_t copy_len = len;

	(void) cmd_code;

	memset(&tx_frame, 0, sizeof(tx_frame));

	if (copy_len > CAN_DATA_PAYLOAD_MAX) {
		copy_len = CAN_DATA_PAYLOAD_MAX;
	}

	tx_frame.header.ExtId = CAN_BUILD_ID(CAN_PRIORITY_NORMAL,
			CAN_MSG_TYPE_DATA_DONE_LOG, CAN_ADDR_CONDUCTOR,
			(uint8_t )AppConfig_GetPerformerID());

	tx_frame.header.IDE = CAN_ID_EXT;
	tx_frame.header.RTR = CAN_RTR_DATA;
	tx_frame.header.DLC = CAN_FRAME_DLC;

	tx_frame.data[0] = CAN_SUB_TYPE_DATA;
	tx_frame.data[1] = sequence_info;

	if ((data != NULL) && (copy_len > 0U)) {
		memcpy(&tx_frame.data[2], data, copy_len);
	}

	CAN_QueueTxFrame(&tx_frame);
}

// --- Формирование DONE ---

/* Подтверждает успешное завершение; смысл target_id задаёт команда. */
void CAN_SendDone(uint16_t cmd_code, uint8_t target_id) {
	CanTxFrame_t tx_frame;

	memset(&tx_frame, 0, sizeof(tx_frame));

	tx_frame.header.ExtId = CAN_BUILD_ID(CAN_PRIORITY_NORMAL,
			CAN_MSG_TYPE_DATA_DONE_LOG, CAN_ADDR_CONDUCTOR,
			(uint8_t )AppConfig_GetPerformerID());

	tx_frame.header.IDE = CAN_ID_EXT;
	tx_frame.header.RTR = CAN_RTR_DATA;
	tx_frame.header.DLC = CAN_FRAME_DLC;

	tx_frame.data[0] = CAN_SUB_TYPE_DONE;
	tx_frame.data[1] = (uint8_t) (cmd_code & 0xFFU);
	tx_frame.data[2] = (uint8_t) ((cmd_code >> 8) & 0xFFU);
	tx_frame.data[3] = target_id;

	CAN_QueueTxFrame(&tx_frame);
}

// --- Запуск и основной цикл CAN Handler ---

/*
 * До входа должны быть созданы очереди и загружена RAM-конфигурация.
 * RX/error callbacks подключаются в Core отдельным шагом.
 *
 * Только эта задача выполняет физическую передачу через TX mailbox.
 * Принятые команды передаются Dispatcher без формирования ACK.
 */
void app_start_task_can_handler(void *argument) {
	CanRxFrame_t rx_frame;
	CanTxFrame_t tx_frame;
	ParsedCanCommand_t parsed_command;
	uint32_t tx_mailbox;

	(void) argument;

	CAN_ConfigureFilterBank(0U, CAN_ADDR_BROADCAST, CAN_MSG_TYPE_COMMAND);
	CAN_ConfigureFilterBank(1U, (uint8_t) AppConfig_GetPerformerID(), CAN_MSG_TYPE_COMMAND);

	if (HAL_CAN_Start(&hcan) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_CAN_ActivateNotification(&hcan,
	CAN_IT_RX_FIFO0_MSG_PENDING |
	CAN_IT_RX_FIFO0_FULL |
	CAN_IT_RX_FIFO0_OVERRUN |
	CAN_IT_ERROR_WARNING |
	CAN_IT_ERROR_PASSIVE |
	CAN_IT_BUSOFF |
	CAN_IT_LAST_ERROR_CODE |
	CAN_IT_ERROR) != HAL_OK) {
		Error_Handler();
	}

	// --- Интервалы ожидания в тиках RTOS ---

	/*
	 * В текущем проекте частота RTOS — 1000 Гц:
	 * idle_wait_ticks = 500, mailbox_wait_ticks = 10.
	 */
	const uint32_t idle_wait_ticks = (APP_WATCHDOG_TASK_IDLE_TIMEOUT_MS
			* osKernelGetTickFreq()) / 1000U;

	const uint32_t mailbox_wait_ticks = (CAN_TX_MAILBOX_TIMEOUT_MS
			* osKernelGetTickFreq()) / 1000U;

	for (;;) {
		uint32_t flags;

		// --- Ожидание события и публикация прогресса ---

		/*
		 * Штатный timeout означает отсутствие трафика, а не отказ.
		 * Ошибки ожидания heartbeat не обновляют.
		 */
		flags = osThreadFlagsWait(
		FLAG_CAN_RX | FLAG_CAN_TX | FLAG_CAN_BUSOFF,
		osFlagsWaitAny, idle_wait_ticks);

		if (flags == osFlagsErrorTimeout) {
			AppWatchdog_Heartbeat(APP_WDG_CLIENT_CAN);
			continue;
		}

		if ((flags & osFlagsError) != 0U) {
			continue;
		}

		AppWatchdog_Heartbeat(APP_WDG_CLIENT_CAN);

		// --- RX: проверка и передача команды Dispatcher ---

		if ((flags & FLAG_CAN_BUSOFF) != 0U) {
			CAN_RecoverFromBusOff();
		}

		if ((flags & FLAG_CAN_RX) != 0U) {
			while (osMessageQueueGet(can_rx_queueHandle, &rx_frame, NULL, 0U)
					== osOK) {
				if (!CAN_IsAcceptedCommand(&rx_frame)) {
					continue;
				}

				CAN_ParseCommand(&rx_frame, &parsed_command);

				if (osMessageQueuePut(dispatcher_queueHandle, &parsed_command,
						0U, 0U) == osOK) {
					g_can_diag.rx_total++;
				} else {
					g_can_diag.dispatcher_queue_overflow++;
				}
			}
		}

		// --- TX: ограниченное ожидание mailbox и передача ---

		if ((flags & FLAG_CAN_TX) != 0U) {
			while (osMessageQueueGet(can_tx_queueHandle, &tx_frame, NULL, 0U)
					== osOK) {
				uint32_t start_tick = osKernelGetTickCount();

				while (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0U) {
					if ((osKernelGetTickCount() - start_tick)
							>= mailbox_wait_ticks) {
						break;
					}

					osDelay(1U);
				}

				if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0U) {
					g_can_diag.tx_mailbox_timeout++;
					continue;
				}

				if (HAL_CAN_AddTxMessage(&hcan, &tx_frame.header, tx_frame.data,
						&tx_mailbox) == HAL_OK) {
					g_can_diag.tx_total++;
				} else {
					g_can_diag.tx_hal_error++;
					g_can_diag.last_hal_error = HAL_CAN_GetError(&hcan);
					g_can_diag.last_esr = hcan.Instance->ESR;
				}
			}
		}
	}
}

