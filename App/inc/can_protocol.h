/*
 * can_protocol.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Локальный контракт CAN для Sensor Executor.
 *
 * Константы соответствуют dds240_global_config.h.
 * Заголовок не запускает CAN и не реализует обработчики команд.
 *
 */

#ifndef INC_CAN_PROTOCOL_H_
#define INC_CAN_PROTOCOL_H_

#include <stdint.h>

// --- Профиль CAN-кадра ---

/*
 * Обмен Conductor <-> Executor: Classic CAN, Extended ID, DLC=8.
 * DATA использует два байта для subtype/sequence и до шести для данных.
 */
#define CAN_FRAME_DLC                  8U
#define CAN_DATA_PAYLOAD_MAX           6U

// --- Поля Extended CAN ID ---

/*
 * Приоритет занимает биты 28..26, тип сообщения — биты 25..24.
 * Подтипы DATA/DONE/LOG различаются байтом 0 payload.
 */
#define CAN_PRIORITY_HIGH              0U
#define CAN_PRIORITY_NORMAL            1U

#define CAN_MSG_TYPE_COMMAND           0U
#define CAN_MSG_TYPE_ACK               1U
#define CAN_MSG_TYPE_NACK              2U
#define CAN_MSG_TYPE_DATA_DONE_LOG     3U

#define CAN_SUB_TYPE_DONE              0x01U
#define CAN_SUB_TYPE_DATA              0x02U
#define CAN_SUB_TYPE_LOG               0x03U

// --- Последовательность DATA ---

/*
 * Байт 1 DATA содержит индекс фрагмента и признак последнего фрагмента.
 * Конкретная последовательность определяется контрактом команды.
 */
#define CAN_DATA_SEQ_EOT_MASK          0x80U
#define CAN_DATA_SEQ_INDEX_MASK        0x7FU

// --- Адреса и тип платы ---

/*
 * Sensor получает команды от Дирижёра.
 * Заводской адрес первой платы — 0x90.
 * F005 и проверка конфигурации Flash используют диапазон Sensor.
 */
#define CAN_ADDR_BROADCAST             0x00U
#define CAN_ADDR_CONDUCTOR             0x10U

#define CAN_ADDR_SENSOR_BOARD_BASE    0x90U
#define CAN_ADDR_SENSOR_BOARD_LAST    0x9FU
#define CAN_ADDR_SENSOR_BOARD         CAN_ADDR_SENSOR_BOARD_BASE

/*
 * Общие границы адресов исполнителей.
 * Они не заменяют проверку собственного семейства Sensor.
 */
#define CAN_DYNAMIC_NODE_ID_MIN       0x20U
#define CAN_DYNAMIC_NODE_ID_MAX       0x9FU

/*
 * Тип платы в ответе F001. Не является NodeID или номером канала.
 */
#define CAN_DEVICE_TYPE_SENSOR        0x08U

/*
 * Физическая ёмкость платы: 18 оптических входов и 2 геркона.
 * Не означает количество установленных или исправных датчиков.
 * Соответствует dds240_global_config.h.
 */
#define CAN_SENSOR_CHANNELS_DEFAULT   20U

// --- Общие сервисные команды ---

/*
 * Dispatcher обрабатывает сервисы согласно стандарту DDS-240.
 * Наличие констант здесь ещё не означает реализацию обработчиков.
 */
#define CAN_CMD_SRV_GET_DEVICE_INFO    0xF001U
#define CAN_CMD_SRV_REBOOT             0xF002U
#define CAN_CMD_SRV_FLASH_COMMIT       0xF003U
#define CAN_CMD_SRV_GET_UID            0xF004U
#define CAN_CMD_SRV_SET_NODE_ID        0xF005U
#define CAN_CMD_SRV_FACTORY_RESET      0xF006U
#define CAN_CMD_SRV_GET_STATUS         0xF007U

/*
 * Ключи защищённых сервисов проверяются до выполнения действия.
 */
#define SRV_MAGIC_REBOOT              0x55AAU
#define SRV_MAGIC_FACTORY_RESET       0xDEADU

// --- Конфигурация комплектации Sensor ---

/*
 * Команды платы оптических входов и герконов.
 * DLC=8; код команды и маска передаются little-endian.
 *
 * GET: bytes 2..7 не используются.
 * Ответ: ACK -> DATA -> DONE.
 * DATA: 02 80, затем uint32 маски, затем два нулевых байта.
 *
 * SET: bytes 3..6 — uint32 маски; bytes 2 и 7 не используются.
 * Допустимы только биты 0..19.
 * Ответ: ACK -> DONE после изменения RAM.
 * Сохранение во Flash — отдельной командой F003.
 *
 * Биты 20..31 маски должны быть нулевыми.
 * Недопустимая маска: CAN_ERR_INVALID_PARAM.
 */
#define CAN_CMD_SENSOR_GET_INSTALLED_MASK  0x9022U
#define CAN_CMD_SENSOR_SET_INSTALLED_MASK  0x9023U

// --- Поиск позиции и свежее состояние ---

/*
 * Коды соответствуют dds240_global_config.h.
 * SEARCH: ACK -> DATA(00, готов, метки нет) -> DATA(81, найдена) -> DONE.
 * При начальном обнаружении: ACK -> DATA(80, найдена) -> DONE.
 * READ_STATE: ACK -> DATA(80, свежее чтение GPIO) -> DONE.
 *
 * DATA: [02, sequence, resource, position_type, position_number,
 *        pair_state, found, 00].
 * Дирижёр запускает Motion по DATA готовности, отправляет STOP по DATA
 * обнаружения, не ожидая DONE. DONE поиска подтверждает снятие BUSY.
 * SEARCH и READ_STATE реализованы для START дозатора.
 * При переполнении истории READ_STATE: ACK -> NACK HISTORY_OVERFLOW,
 * без DATA/DONE; история и признак отказа сохраняются до нового SEARCH.
 */
#define CAN_CMD_SENSOR_SEARCH_POSITION  0x9024U
#define CAN_CMD_SENSOR_READ_STATE       0x9025U

// --- Ресурсы позиционирования Sensor ---

/*
 * device_id команды адресует логический ресурс платы.
 * Это не номер входа датчика и не номер GPIO.
 * Соответствие ресурса датчикам определяется внутри Sensor.
 */
#define CAN_SENSOR_RESOURCE_DISPENSER_DISC  0U
#define CAN_SENSOR_RESOURCE_MIXER_DISC      1U
#define CAN_SENSOR_RESOURCE_REAGENT_ROTOR   2U
#define CAN_SENSOR_RESOURCE_REACTION_ROTOR  3U

/*
 * Параметры команды поиска:
 * data[0] — тип позиции: START или WORK.
 * data[1] — 0 для START; номер позиции с 1 для WORK.
 * data[2..4] — резерв, нули.
 *
 * START — стартовая позиция выбранного ресурса.
 * WORK — рабочая позиция выбранного ресурса.
 */
#define CAN_SENSOR_POSITION_START  0U
#define CAN_SENSOR_POSITION_WORK   1U

// --- Общие коды NACK ---

/*
 * Причины отказа команды или её исполнения.
 * Доменные ошибки Sensor определяются отдельно.
 */
#define CAN_ERR_NONE                  0x0000U
#define CAN_ERR_UNKNOWN_CMD           0x0001U
#define CAN_ERR_INVALID_DEVICE_ID     0x0002U
#define CAN_ERR_DEVICE_BUSY           0x0003U
#define CAN_ERR_INVALID_KEY           0x0004U
#define CAN_ERR_FLASH_WRITE           0x0005U
#define CAN_ERR_INVALID_PARAM         0x0006U

// --- Доменные ошибки Sensor ---

/*
 * Уникальный код зарегистрирован в dds240_global_config.h.
 * История одной метки переполнена и непригодна для выбора коррекции.
 * Ошибка возвращается в NACK активного READ_STATE, не вне транзакции.
 */
#define CAN_ERR_SENSOR_HISTORY_OVERFLOW 0xE900U

// --- Общие метрики F007 GET_STATUS ---

/*
 * Идентификаторы общего transport/queue health.
 * Счётчики принадлежат CAN transport; Dispatcher выдаёт их снимок.
 * Состояния оптопар и герконов в эти метрики не помещаются.
 */
#define CAN_STATUS_RX_TOTAL            0x0001U
#define CAN_STATUS_TX_TOTAL            0x0002U
#define CAN_STATUS_RX_QUEUE_OVERFLOW   0x0003U
#define CAN_STATUS_TX_QUEUE_OVERFLOW   0x0004U
#define CAN_STATUS_DISPATCHER_OVERFLOW 0x0005U
#define CAN_STATUS_DROP_NOT_EXT        0x0006U
#define CAN_STATUS_DROP_WRONG_DST      0x0007U
#define CAN_STATUS_DROP_WRONG_TYPE     0x0008U
#define CAN_STATUS_DROP_WRONG_DLC      0x0009U
#define CAN_STATUS_TX_MAILBOX_TIMEOUT  0x000AU
#define CAN_STATUS_TX_HAL_ERROR        0x000BU
#define CAN_STATUS_ERROR_CALLBACK      0x000CU
#define CAN_STATUS_ERROR_WARNING       0x000DU
#define CAN_STATUS_ERROR_PASSIVE       0x000EU
#define CAN_STATUS_BUS_OFF             0x000FU
#define CAN_STATUS_LAST_HAL_ERROR      0x0010U
#define CAN_STATUS_LAST_ESR            0x0011U
#define CAN_STATUS_APP_QUEUE_OVERFLOW  0x0012U

// --- Формирование и разбор Extended CAN ID ---

/*
 * Destination: биты 23..16, source: биты 15..8.
 * Зарезервированные биты 7..0 при формировании всегда равны нулю.
 * Макросы извлекают поля; проверку допустимости выполняет CAN Handler.
 */
#define CAN_BUILD_ID(priority, msg_type, dst_addr, src_addr) \
    ((uint32_t)((((uint32_t)(priority) & 0x07UL) << 26) | \
                (((uint32_t)(msg_type) & 0x03UL) << 24) | \
                (((uint32_t)(dst_addr) & 0xFFUL) << 16) | \
                (((uint32_t)(src_addr) & 0xFFUL) << 8)))

#define CAN_GET_PRIORITY(id) \
    ((uint8_t)(((id) >> 26) & 0x07U))

#define CAN_GET_MSG_TYPE(id) \
    ((uint8_t)(((id) >> 24) & 0x03U))

#define CAN_GET_DST_ADDR(id) \
    ((uint8_t)(((id) >> 16) & 0xFFU))

#define CAN_GET_SRC_ADDR(id) \
    ((uint8_t)(((id) >> 8) & 0xFFU))

// --- API ответов CAN ---

/*
 * Реализация будет находиться в task_can_handler.c.
 * Вызовы выполняются из задач и передают ответы в TX-очередь.
 * Возврат из функции не подтверждает доставку кадра.
 */

/*
 * Dispatcher подтверждает принятие команды к обработке.
 * ACK не означает успешное завершение или допустимость всех параметров.
 */
void CAN_SendAck(uint16_t cmd_code);

/*
 * Сообщает об ошибке команды или исполнения.
 * После терминального NACK успешный DONE этой команды не отправляется.
 */
void CAN_SendNack(uint16_t cmd_code, uint16_t error_code);

/*
 * Передаёт фрагмент данных: len <= CAN_DATA_PAYLOAD_MAX.
 * sequence_info содержит индекс и признак EOT.
 * cmd_code сохранён в API, но в payload DATA не кодируется.
 */
void CAN_SendData(uint16_t cmd_code, uint8_t sequence_info, const uint8_t *data,
		uint8_t len);

/*
 * Подтверждает успешное завершение команды.
 * Смысл target_id задаётся контрактом команды; для F001 это 0.
 */
void CAN_SendDone(uint16_t cmd_code, uint8_t target_id);

#endif /* INC_CAN_PROTOCOL_H_ */
