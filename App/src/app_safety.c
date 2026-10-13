/*
 * app_safety.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#include "app_safety.h"
#include "main.h"

// --- Состояние подготовки к сбросу ---

/*
 * Владелец состояния — app_safety.
 * Dispatcher устанавливает его перед перезагрузкой.
 * Программного снятия признака нет.
 */
static volatile bool app_safety_reset_pending = false;

// --- Чтение состояния ---

bool AppSafety_IsResetPending(void) {
	return app_safety_reset_pending;
}

// --- Подготовка к сбросу ---

/*
 * Механизм перенесён из HC AppSafety_PrepareReset().
 * Для Sensor аппаратного отключения выходов не требуется.
 * GPIO входов и состояние CAN-трансивера сохраняются.
 *
 * Здесь нет RTOS-ожиданий, Flash, CAN-ответов и самого сброса.
 */
void AppSafety_PrepareReset(void) {
	const uint32_t saved_primask = __get_PRIMASK();
	__disable_irq();

	app_safety_reset_pending = true;
	__DSB();

	__set_PRIMASK(saved_primask);
}

