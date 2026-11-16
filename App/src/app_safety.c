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

// --- Безопасное состояние ---

/*
 * Исполнительных выходов у платы нет, поэтому физически отключать нечего.
 * Домен приводится в состояние «не реагирует»: EXTI по Opt_sens_5/Opt_sens_6
 * снимаются, новых событий датчиков после отказа быть не должно.
 *
 * LED не трогаем: это диагностический выход, его состояние должно отражать
 * работу прошивки (стандарт §2.5, критерий safe-state). STB не трогаем:
 * CAN-трансивер остаётся активным для диагностики.
 */
void AppSafety_AllOff(void) {
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();

	HAL_NVIC_DisableIRQ(EXTI4_IRQn);
	HAL_NVIC_DisableIRQ(EXTI9_5_IRQn);
}

// --- Чтение состояния ---

bool AppSafety_IsResetPending(void) {
	return app_safety_reset_pending;
}

// --- Подготовка к сбросу ---

/*
 * Для Sensor аппаратного отключения выходов не требуется.
 * GPIO входов и состояние CAN-трансивера сохраняются.
 *
 * Здесь нет RTOS-ожиданий, Flash, CAN-ответов и самого сброса.
 */
void AppSafety_PrepareReset(void) {
	const uint32_t saved_primask = __get_PRIMASK();
	__disable_irq();

	app_safety_reset_pending = true;
	AppSafety_AllOff();
	__DSB();

	__set_PRIMASK(saved_primask);
}

