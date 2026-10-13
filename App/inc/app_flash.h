/*
 * app_flash.h
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 *
 * Конфигурация адреса Sensor Executor в RAM и Flash.
 *
 * Формат и API перенесены из Heater/Cooler.
 * Модуль владеет RAM-конфигурацией и сериализует доступ через mutex.
 * Настройкой CAN-фильтров и порядком сервисных ответов владеет Dispatcher.
 *
 */

#ifndef INC_APP_FLASH_H_
#define INC_APP_FLASH_H_


#include "app_config.h"

#include <stdbool.h>
#include <stdint.h>

// --- Размещение и заводские значения ---

/*
 * Последняя страница Flash STM32F103C8T6:
 * 0x0800FC00..0x0800FFFF, размер 1024 байта.
 *
 * До использования записи область приложения в linker script
 * должна быть ограничена 63 КБ.
 */
#define APP_CONFIG_FLASH_ADDR      0x0800FC00UL
#define APP_CONFIG_MAGIC           0x55AAEEFFUL
#define APP_CONFIG_DEFAULT_NODE_ID CAN_NODE_ID

// --- Формат конфигурации ---

/*
 * Начальная конфигурация содержит только адрес платы.
 * reserved_bytes обнуляются при формировании defaults.
 *
 * CRC16: начальное значение 0xFFFF, полином 0xA001.
 * Рассчитывается по байтам от начала структуры до checksum,
 * само поле checksum в расчёт не входит.
 *
 * Для текущего ABI STM32 размер структуры — 12 байт,
 * смещение checksum — 10 байт, как в HC.
 * Изменение состава требует пересмотра формата хранения.
 */
typedef struct {
    uint32_t magic;
    uint8_t performer_id;
    uint8_t reserved_bytes[5];
    uint16_t checksum;
} AppConfig_t;

// --- Идентификатор MCU ---

/*
 * Копирует 96-битный UID в буфер размером не менее 12 байт.
 * При out_uid == NULL ничего не делает.
 */
void AppConfig_GetMCU_UID(uint8_t *out_uid);

// --- Инициализация конфигурации ---

/*
 * Вызывается однократно после osKernelInitialize(),
 * до запуска прикладных задач.
 *
 * Создаёт mutex, проверяет magic, CRC и семейство NodeID.
 * При недостоверной записи загружает defaults только в RAM.
 * Автоматической записи или стирания Flash нет.
 */
void AppConfig_Init(void);

// --- Доступ к рабочему NodeID ---

/*
 * Читает NodeID из RAM под mutex; используется из задач.
 * По контракту HC до создания mutex возвращает default NodeID.
 */
uint32_t AppConfig_GetPerformerID(void);

/*
 * Изменяет только RAM-конфигурацию под mutex.
 * Вызывающий сервис предварительно проверяет диапазон Sensor.
 * Фильтр CAN и Flash эта функция не изменяет.
 */
void AppConfig_SetPerformerID(uint32_t id);

// --- Сохранение конфигурации ---

/*
 * Обновляет CRC и сохраняет RAM-конфигурацию во Flash под mutex.
 * true — HAL-операции завершились успешно; false — ошибка.
 * После ошибки прежняя запись может быть утрачена.
 * Атомарная замена записи и независимый readback не заявляются.
 */
bool AppConfig_Commit(void);

// --- Заводской сброс ---

/*
 * Стирает конфигурационную страницу под mutex.
 * Текущий RAM-адрес сохраняется для ответа до перезапуска.
 * После reset AppConfig_Init() загрузит defaults.
 *
 * true — стирание и завершение операции успешны; false — ошибка.
 * Перезапуск организует сервис F006, а не эта функция.
 */
bool AppConfig_FactoryReset(void);

#endif /* INC_APP_FLASH_H_ */
