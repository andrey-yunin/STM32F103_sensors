/*
 * task_watchdog.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Контроль прогресса критических задач Sensor Executor.
 * Задачи публикуют heartbeat; аппаратный IWDG обслуживает supervisor.
 *
 */

#ifndef INC_TASKS_TASK_WATCHDOG_H_
#define INC_TASKS_TASK_WATCHDOG_H_

// --- Штатное ожидание событий ---

/*
 * Интервал пробуждения CAN и Dispatcher при отсутствии команд.
 * Перед использованием в CMSIS-RTOS переводится из миллисекунд в тики.
 * Не является аппаратным таймаутом IWDG.
 */
#define APP_WATCHDOG_TASK_IDLE_TIMEOUT_MS 500U

// --- Профиль supervisor ---

/*
 * Начальный профиль из HC:
 * проверка каждые 500 мс, отказ после двух последовательных
 * проверок без прогресса одного клиента.
 */
#define APP_WATCHDOG_SUPERVISOR_PERIOD_MS 500U
#define APP_WATCHDOG_MAX_MISSED_CHECKS    2U

// --- Клиенты watchdog ---

/*
 * Каждый клиент имеет ровно одну задачу-писателя.
 * Supervisor не контролирует себя через heartbeat:
 * его остановку обнаруживает аппаратный IWDG.
 */
typedef enum {
    APP_WDG_CLIENT_CAN = 0,
    APP_WDG_CLIENT_DISPATCHER,
    APP_WDG_CLIENT_SENSOR,
    APP_WDG_CLIENT_COUNT
} AppWatchdogClient_t;

// --- Публикация прогресса ---

/*
 * Вызывается соответствующей задачей в контрольной точке.
 * Не вызывать от имени другой задачи или из ISR.
 * Функция не обслуживает IWDG и не обращается к RTOS.
 */
void AppWatchdog_Heartbeat(AppWatchdogClient_t client);

// --- Точка входа supervisor ---

/*
 * Контролирует прогресс клиентов и обслуживает IWDG,
 * пока не достигнут порог отказа.
 */
void app_start_task_watchdog(void *argument);

#endif /* INC_TASKS_TASK_WATCHDOG_H_ */
