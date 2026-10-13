/*
 * app_safety.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#ifndef INC_APP_SAFETY_H_
#define INC_APP_SAFETY_H_

#include <stdbool.h>

// --- Подготовка к перезагрузке ---

/*
 * Dispatcher устанавливает признак перед сервисным сбросом.
 * Признак сохраняется до перезапуска MCU.
 *
 * Функция не выполняет сброс, запись Flash или отправку CAN.
 */
void AppSafety_PrepareReset(void);

/*
 * Позволяет прикладному слою проверить подготовку к сбросу.
 * Сам по себе признак не останавливает задачи.
 */
bool AppSafety_IsResetPending(void);

#endif /* INC_APP_SAFETY_H_ */
