/*
 * task_can_handler.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Интерфейс CAN transport Sensor Executor.
 *
 * CAN Handler владеет запуском bxCAN, проверкой принятых кадров,
 * передачей через TX mailbox и общей транспортной диагностикой.
 * Формат структуры и API перенесены из Heater/Cooler.
 *
 */

#ifndef INC_TASKS_TASK_CAN_HANDLER_H_
#define INC_TASKS_TASK_CAN_HANDLER_H_

#include <stdint.h>

// --- Снимок общей диагностики CAN ---

/*
 * Хранилище показателей находится в task_can_handler.c.
 * Dispatcher получает копию через CAN_Diagnostics_GetSnapshot()
 * и формирует ответы F007 по явному соответствию полей metric_id.
 *
 * Структура не передаётся по CAN целиком и не является wire-payload.
 * Все поля uint32_t; размер структуры — 72 байта.
 */
typedef struct {
	/*
	 * RX: команды, успешно помещённые в очередь Dispatcher.
	 * TX: кадры, принятые HAL_CAN_AddTxMessage().
	 * TX не является подтверждением доставки получателю.
	 */
	uint32_t rx_total;
	uint32_t tx_total;

	/* Отказы постановки сообщений в очереди. */
	uint32_t rx_queue_overflow;
	uint32_t tx_queue_overflow;
	uint32_t dispatcher_queue_overflow;
	uint32_t app_queue_overflow;

	/* Отбрасывание кадров при программной проверке transport. */
	uint32_t dropped_not_ext;
	uint32_t dropped_wrong_dst;
	uint32_t dropped_wrong_type;
	uint32_t dropped_wrong_dlc;

	/* Ошибки передачи через bxCAN. */
	uint32_t tx_mailbox_timeout;
	uint32_t tx_hal_error;

	/*
	 * Вызовы error callback и наблюдения флагов ESR в этих вызовах.
	 * Это счётчики наблюдений, а не уникальных эпизодов неисправности.
	 */
	uint32_t can_error_callback_count;
	uint32_t error_warning_count;
	uint32_t error_passive_count;
	uint32_t bus_off_count;

	/* Последние сохранённые значения HAL error и регистра ESR. */
	uint32_t last_hal_error;
	uint32_t last_esr;
} CanDiagnostics_t;

// --- Точка входа прикладной CAN-задачи ---

/*
 * Настраивает фильтры, запускает CAN и обслуживает RX/TX-очереди.
 * Cube-точка start_task_can_handler() вызовет эту функцию
 * из своего USER CODE при подключении прикладного слоя.
 */
void app_start_task_can_handler(void *argument);

// --- Получение диагностического снимка ---

/*
 * Копирует общий снимок в *out без сброса показателей.
 * Реализация сохраняет исходный PRIMASK на время копирования
 * и восстанавливает его после. При out == NULL ничего не делает.
 */
void CAN_Diagnostics_GetSnapshot(CanDiagnostics_t *out);

// --- Регистрация ошибок из внешних обработчиков ---

/*
 * Вызывается из RX callback при отказе постановки кадра
 * в can_rx_queue. Увеличивает rx_queue_overflow.
 */
void CAN_Diagnostics_RecordRxQueueOverflow(void);

/*
 * Вызывается Dispatcher при отказе постановки прикладного запроса
 * в очередь контроллера. Увеличивает app_queue_overflow.
 */
void CAN_Diagnostics_RecordAppQueueOverflow(void);

/*
 * Вызывается из HAL CAN error callback.
 * Сохраняет hal_error и esr, учитывает вызов callback
 * и установленные флаги warning / passive / bus-off.
 * Восстановление CAN эта функция не выполняет.
 */
void CAN_Diagnostics_RecordCanError(uint32_t hal_error, uint32_t esr);

// --- Обновление адресного фильтра CAN ---

/*
 * Перенастраивает direct-фильтр на destination.
 * Broadcast-фильтр сохраняется.
 *
 * Допустимость NodeID проверяет вызывающий сервис F005.
 * Эта функция не изменяет RAM-конфигурацию и не записывает Flash.
 * Ошибка настройки HAL направляется в Error_Handler(), как в HC.
 */
void CAN_UpdateDirectFilter(uint8_t destination);

#endif /* INC_TASKS_TASK_CAN_HANDLER_H_ */
