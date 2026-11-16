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

// --- Идентификация на шине CAN ---
// NodeID по умолчанию — младший адрес семейства (dds240_global_config.h).
#define CAN_NODE_ID                 0x90
// Семейство Sensors на шине: 0x90..0x9F (CAN_ADDR_*_BOARD_BASE/LAST в dds240_global_config.h).
#define CAN_NODE_ID_MIN             0x90
#define CAN_NODE_ID_MAX             0x9F

// --- Локальные параметры CAN ---

/*
 * Заводской NodeID Sensor, согласованный с dds240_global_config.h.
 * После реализации конфигурации рабочий адрес берётся из RAM-конфигурации;
 * CAN_NODE_ID остаётся значением по умолчанию.
 *
 * Classic CAN использует 8 байт данных. Размер полезных данных ответа DATA
 * меньше и определяется отдельно в can_protocol.h.
 */
#define CAN_DATA_MAX_LEN 8U

// --- Размеры очередей общего каркаса ---

/*
 * Размеры заданы в элементах очереди.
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
#define SENSOR_QUEUE_LEN 8U

// --- Флаги уведомления CAN Handler ---

/*
 * Биты RTOS thread flags пробуждают CAN Handler для обслуживания очередей.
 * Сами кадры хранятся в очередях; флаги не являются счётчиками кадров.
 */
#define FLAG_CAN_RX 0x01U
#define FLAG_CAN_TX 0x02U
#define FLAG_CAN_BUSOFF 0x04U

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

// --- Снимок входов при обработке EXTI ---

/*
 * Сообщение от обработчика прерывания задаче Sensor.
 * Содержит копию считанных уровней, а не указатель на GPIO.
 *
 * first_channel / second_channel — логические каналы 1..20.
 *
 * pair_state:
 *   бит 0 — HIGH на first_channel;
 *   бит 1 — HIGH на second_channel.
 *
 * timestamp_ms — HAL_GetTick() при регистрации в ISR.
 * Разрешение 1 мс; одинаковые отметки у разных записей допустимы.
 * Это не аппаратно захваченное время фронта.
 *
 * Структура внутренняя, её расположение в памяти не задаёт
 * формат CAN-пакета. Время циклически переполняется как uint32_t.
 */
typedef struct {
	uint32_t timestamp_ms;
	uint8_t first_channel;
	uint8_t second_channel;
	uint8_t pair_state;
} SensorExtiSample_t;

// --- Команда контроллеру Sensor ---
/*
 * Dispatcher передаёт задаче Sensor разобранную команду.
 *
 * cmd_code  — код операции, байты 0..1 CAN payload.
 * device_id — локальный ресурс платы, байт 2.
 * data      — параметры операции, байты 3..7.
 * data_len  — число переданных байтов параметров.
 *
 * Значение параметров определяется кодом команды.
 * Привязка ресурса к входам и электрическая полярность
 * принадлежат Sensor и не задаются этой структурой.
 *
 * Структура внутренняя, по CAN целиком не передаётся.
 */
typedef struct {
	uint16_t cmd_code;
	uint8_t device_id;
	uint8_t data[5];
	uint8_t data_len;
} SensorCommand_t;

#endif /* INC_APP_CONFIG_H_ */
