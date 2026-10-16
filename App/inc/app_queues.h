/*
 * app_queues.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#ifndef INC_APP_QUEUES_H_
#define INC_APP_QUEUES_H_

#include "cmsis_os.h"

// --- Очереди общего каркаса ---

/*
 * CAN IRQ -> CAN Handler.
 * Элемент очереди: CanRxFrame_t из app_config.h.
 */
extern osMessageQueueId_t can_rx_queueHandle;

/*
 * Dispatcher/домен -> CAN Handler.
 * Элемент очереди: CanTxFrame_t из app_config.h.
 */
extern osMessageQueueId_t can_tx_queueHandle;

/*
 * CAN Handler -> Dispatcher.
 * Элемент очереди: ParsedCanCommand_t из app_config.h.
 */
extern osMessageQueueId_t dispatcher_queueHandle;


/*
 * Dispatcher -> Sensor Controller.
 * Элемент очереди: SensorCommand_t из app_config.h.
 * Передаёт команды Дирижёра; снимков EXTI здесь нет.
 */
extern osMessageQueueId_t sensor_queueHandle;

// --- Handles задач общего каркаса ---

/*
 * Имена соответствуют переменным, созданным CubeMX в main.c.
 * CAN Handler получает уведомления FLAG_CAN_RX / FLAG_CAN_TX.
 * Объявления не создают задачи и не передают владение их ресурсами.
 */
extern osThreadId_t task_can_handleHandle;
extern osThreadId_t task_dispatcherHandle;
extern osThreadId_t task_sensorHandle;

#endif /* INC_APP_QUEUES_H_ */
