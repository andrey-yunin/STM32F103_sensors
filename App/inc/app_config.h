/*
 * app_config.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Общие параметры приложения Sensor Executor.
 *
 * Файл задаёт локальные настройки и типы сообщений общего каркаса.
 * Очереди и задачи здесь не создаются, периферия не настраивается.
 */

#ifndef INC_APP_CONFIG_H_
#define INC_APP_CONFIG_H_

#include "main.h"
#include <stdint.h>

// --- Версия firmware ---

/*
 * Версия приложения Sensor.
 * Общий сервис F001 использует поля версии согласно своему wire-контракту.
 */
#define FW_REV_MAJOR 0x01U
#define FW_REV_MINOR 0x00U
#define FW_REV_PATCH 0x00U

// --- Локальные параметры CAN ---

/*
 * Заводской NodeID Sensor, согласованный с dds240_global_config.h.
 * После реализации конфигурации рабочий адрес берётся из RAM-конфигурации;
 * CAN_NODE_ID остаётся значением по умолчанию.
 *
 * Classic CAN использует 8 байт данных. Размер полезных данных ответа DATA
 * меньше и определяется отдельно в can_protocol.h.
 */
#define CAN_NODE_ID      0x90U
#define CAN_DATA_MAX_LEN 8U

// --- Размеры очередей общего каркаса ---

/*
 * Начальные размеры перенесены из HC, единица — элемент очереди.
 * RX: CAN IRQ -> CAN Handler.
 * TX: Dispatcher/домен -> CAN Handler.
 * Dispatcher: CAN Handler -> Dispatcher.
 *
 * Память выделяется при создании очередей, а не этим заголовком.
 * Доменная очередь Sensor определяется отдельным блоком.
 */
#define CAN_RX_QUEUE_LEN     16U
#define CAN_TX_QUEUE_LEN     32U
#define DISPATCHER_QUEUE_LEN  8U

// --- Флаги уведомления CAN Handler ---

/*
 * Биты RTOS thread flags пробуждают CAN Handler для обслуживания очередей.
 * Сами кадры хранятся в очередях; флаги не являются счётчиками кадров.
 */
#define FLAG_CAN_RX 0x01U
#define FLAG_CAN_TX 0x02U

// --- Сообщения очередей сырых CAN-кадров ---

/*
 * RX сохраняет HAL-заголовок и данные принятого кадра для проверки
 * в CAN Handler. Наличие кадра в очереди ещё не означает принятие команды.
 *
 * TX содержит подготовленный HAL-заголовок и данные исходящего кадра.
 * Постановка в очередь не подтверждает физическую передачу по CAN.
 */
typedef struct {
	CAN_RxHeaderTypeDef header;
	uint8_t data[CAN_DATA_MAX_LEN];
} CanRxFrame_t;

typedef struct {
	CAN_TxHeaderTypeDef header;
	uint8_t data[CAN_DATA_MAX_LEN];
} CanTxFrame_t;

// --- Разобранная команда для Dispatcher ---

/*
 * CAN Handler формирует это сообщение после проверки transport-заголовка.
 * cmd_code соответствует байтам 0..1 payload, device_id — байту 2,
 * data — байтам 3..7. data_len задаёт число переданных байт в data.
 *
 * ACK, проверка прикладных параметров и маршрутизация принадлежат
 * Dispatcher. Source/destination и дополнительные envelope-поля
 * в согласованную структуру не входят.
 */
typedef struct {
	uint16_t cmd_code;
	uint8_t device_id;
	uint8_t data[5];
	uint8_t data_len;
} ParsedCanCommand_t;

#endif /* INC_APP_CONFIG_H_ */
