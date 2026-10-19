/*
 * task_sensor_controller.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 */

#ifndef INC_TASKS_TASK_SENSOR_CONTROLLER_H_
#define INC_TASKS_TASK_SENSOR_CONTROLLER_H_

#include "app_config.h"

#include <stdbool.h>
#include <stdint.h>

// --- Снимок физических уровней ---

/*
 * Бит (канал - 1) соответствует логическому каналу 1..20.
 *
 * installed_mask — комплектация, взятая перед проходом.
 * input_state — HIGH на установленных входах; остальные биты нулевые.
 *
 * Снимок не подтверждает исправность или физическое наличие датчика.
 */
typedef struct {
	uint32_t installed_mask;
	uint32_t input_state;
} SensorRawSnapshot_t;

// --- Чтение установленных входов ---

/*
 * Вызывается из задачи после инициализации GPIO и AppConfig.
 * Получает маску комплектации и последовательно читает её каналы.
 *
 * true — весь проход завершён, результат записан в out_snapshot.
 * false — неверный указатель либо ошибка карты/драйвера;
 *         выходной снимок не изменяется.
 *
 * Пустая комплектация даёт успешный снимок с двумя нулевыми масками.
 * Функция не фильтрует уровни, не отправляет CAN и не изменяет конфигурацию.
 */
bool SensorController_ReadRaw(SensorRawSnapshot_t *out_snapshot);

// --- Снимок пары горизонтального привода дозатора ---

/*
 * Читает каналы 5/6 и формирует полный снимок.
 * Вызывается из задачи или EXTI, общего буфера не использует.
 * pair_state содержит электрические уровни, не свет/темноту.
 * При ошибке выходной снимок не изменяется.
 */
bool SensorController_ReadDispenserPair(SensorExtiSample_t *out_sample);

// --- Вход из обработчика EXTI ---

/*
 * Вызывается из HAL_GPIO_EXTI_Callback(), в контексте прерывания.
 */
void SensorController_OnExti(uint16_t gpio_pin);

// --- Управление наблюдением ---

#define FLAG_SENSOR_DETECTED 0x01U
#define FLAG_SENSOR_COMMAND  0x02U

/*
 * Вызывается задачей Sensor.
 * both_light_state — электрические уровни пары при свете
 * на обоих датчиках, в формате pair_state (значение 0..3).
 *
 * out_initial получает снимок GPIO в момент начала регистрации.
 * При отказе выходной снимок не изменяется.
 * Начало нового наблюдения сбрасывает историю.
 * Если оба датчика уже в свете, обнаружение фиксируется сразу.
 * Новое задание разрешено только после освобождения BUSY.
 * Регистрация оставшейся истории предыдущего поиска
 * заменяется новым наблюдением.
 */
bool SensorController_BeginObservation(uint8_t both_light_state,
        SensorExtiSample_t *out_initial);

/*
 * Прекращает регистрацию и освобождает задание,
 * сохраняя накопленные данные. CAN-ответ не формирует.
 * При успешном поиске используется CompleteSearch(),
 * чтобы продолжить запись переходов после обнаружения.
 */
void SensorController_EndObservation(void);

/* Ошибка чтения входов или уведомления задачи. */
bool SensorController_HasExtiCaptureFault(void);

// --- Получение результата обнаружения ---
/*
 * Задача Sensor получает сохранённый снимок первого обнаружения.
 * GPIO повторно не читаются; история и состояние поиска не меняются.
 * true — снимок скопирован.
 * false — обнаружения ещё нет либо указатель неверен;
 *         выходной снимок не изменяется.
 */
bool SensorController_GetDetection(SensorExtiSample_t *out_sample);

// --- Занятость поисковым заданием ---

/*
 * true — принятое задание поиска ещё не завершено.
 * Регистрация истории после обнаружения сама по себе
 * не означает занятость поисковым заданием.
 */
bool SensorController_IsBusy(void);

/*
 * Вызывается только задачей Sensor при успешном завершении поиска,
 * в обработчике формирования DATA/DONE.
 * Освобождает задание, сохраняя снимок и регистрацию истории.
 * CAN самостоятельно не отправляет.
 */
void SensorController_CompleteSearch(void);

// --- Основной цикл Sensor ---
/*
 * Обрабатывает очередь команд Sensor и публикует heartbeat.
 * Вызывается из Cube-задачи start_task_sensor().
 */
void app_start_task_sensor(void *argument);

#endif /* INC_TASKS_TASK_SENSOR_CONTROLLER_H_ */
