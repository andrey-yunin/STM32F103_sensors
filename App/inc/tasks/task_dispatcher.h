/*
 * task_dispatcher.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Интерфейс Dispatcher Sensor Executor.
 * Общий каркас перенесён из Heater/Cooler.
 *
 */

#ifndef INC_TASKS_TASK_DISPATCHER_H_
#define INC_TASKS_TASK_DISPATCHER_H_

// --- Точка входа Dispatcher ---

/*
 * Получает ParsedCanCommand_t из dispatcher_queue.
 * Отправляет ACK перед прикладной обработкой, обрабатывает
 * общие сервисы и маршрутизирует согласованные доменные команды.
 *
 * Физическая передача CAN принадлежит CAN Handler.
 * Исполнение операций датчиков принадлежит Sensor Controller.
 */
void app_start_task_dispatcher(void *argument);


#endif /* INC_TASKS_TASK_DISPATCHER_H_ */
