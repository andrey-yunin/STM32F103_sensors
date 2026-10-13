/*
 * task_watchdog.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

// --- Зависимости ---
#include "tasks/task_watchdog.h"
#include "cmsis_os.h"
#include "main.h"

#include <stdbool.h>
#include <stdint.h>

/*
 * Handle определён CubeMX в main.c.
 * IWDG инициализируется до запуска планировщика.
 */
extern IWDG_HandleTypeDef hiwdg;

// --- Счётчики прогресса ---

/*
 * Каждый клиент изменяет только свой счётчик.
 * Supervisor читает значения, но не обнуляет их.
 * Счётчики имеют статическое время жизни и начальное значение 0.
 */
static volatile uint32_t app_watchdog_heartbeats[APP_WDG_CLIENT_COUNT];

// --- Публикация прогресса ---

/*
 * Отметка означает прохождение контрольной точки задачей.
 * Она не подтверждает успех физической операции.
 * Единственный писатель каждого счётчика — соответствующая задача.
 */
void AppWatchdog_Heartbeat(AppWatchdogClient_t client) {
	if ((uint32_t) client < (uint32_t) APP_WDG_CLIENT_COUNT) {
		app_watchdog_heartbeats[client]++;
	}
}

// --- Проверка прогресса клиентов ---

/*
 * Изменение счётчика сбрасывает пропуски своего клиента.
 * При отсутствии изменения число пропусков растёт до порога.
 * Достижение порога любым клиентом означает общий отказ.
 *
 * previous и missed принадлежат только supervisor.
 */
static bool AppWatchdog_AllClientsHealthy(
		uint32_t previous[APP_WDG_CLIENT_COUNT],
		uint8_t missed[APP_WDG_CLIENT_COUNT]) {
	bool all_healthy = true;

	for (uint32_t i = 0U; i < (uint32_t) APP_WDG_CLIENT_COUNT; i++) {
		uint32_t current = app_watchdog_heartbeats[i];

		if (current != previous[i]) {
			missed[i] = 0U;
		} else if (missed[i] < APP_WATCHDOG_MAX_MISSED_CHECKS) {
			missed[i]++;
		}

		if (missed[i] >= APP_WATCHDOG_MAX_MISSED_CHECKS) {
			all_healthy = false;
		}

		previous[i] = current;
	}

	return all_healthy;
}

// --- Основной цикл supervisor ---

/*
 * Первое ожидание даёт клиентам возможность начать работу.
 * Порог пропусков действует и при старте.
 *
 * При отказе вызывается терминальный Error_Handler().
 * Он не возвращается и не обслуживает IWDG.
 */
void app_start_task_watchdog(void *argument) {
	uint32_t previous[APP_WDG_CLIENT_COUNT] = { 0 };
	uint8_t missed[APP_WDG_CLIENT_COUNT] = { 0 };

	(void) argument;

	const uint32_t period_ticks = (APP_WATCHDOG_SUPERVISOR_PERIOD_MS
			* osKernelGetTickFreq()) / 1000U;

	if (period_ticks == 0U) {
		Error_Handler();
	}

	/*
	 * Однократный refresh перед первым окном проверки.
	 * Прогресс клиентов на этом этапе ещё не проверен.
	 */
	HAL_IWDG_Refresh(&hiwdg);

	for (;;) {
		/*
		 * Supervisor освобождает процессор, чтобы клиенты
		 * могли выполнять работу и публиковать heartbeat.
		 */
		if (osDelay(period_ticks) != osOK) {
			Error_Handler();
		}

		if (!AppWatchdog_AllClientsHealthy(previous, missed)) {
			Error_Handler();
		}

		/*
		 * Порог отказа не достигнут.
		 * Один пропуск допускается; два подряд прекращают обслуживание.
		 */
		HAL_IWDG_Refresh(&hiwdg);
	}
}
