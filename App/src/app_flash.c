/*
 * app_flash.c
 *
 *  Created on: Oct 13, 2026
 *      Author: andrey
 *
 * Конфигурация адреса Sensor Executor.
 *
 */

// --- Зависимости ---
#include "app_flash.h"
#include "can_protocol.h"
#include "device_mapping.h"
#include "cmsis_os.h"
#include "main.h"

#include <stddef.h>
#include <string.h>

// --- Конфигурация и защита доступа ---

/*
 * Модуль владеет RAM-конфигурацией и mutex.
 * Init выполняется до запуска задач; дальнейший доступ
 * из задач сериализуется через configMutex.
 */
static AppConfig_t g_app_config;
static osMutexId_t configMutex;

static const osMutexAttr_t configMutex_attr = { .name = "configMutex",
		.attr_bits = osMutexRecursive | osMutexPrioInherit, .cb_mem = NULL,
		.cb_size = 0U };

// --- Контрольная сумма конфигурации ---

/*
 * CRC16 по байтам до checksum.
 * Начальное значение 0xFFFF, отражённый полином 0xA001.
 * Поле checksum в расчёт не входит.
 */
static uint16_t CalculateChecksum(const AppConfig_t *config) {
	uint16_t crc = 0xFFFFU;
	const uint8_t *bytes = (const uint8_t*) config;
	const size_t length = offsetof(AppConfig_t, checksum);

	for (size_t index = 0U; index < length; index++) {
		crc ^= bytes[index];

		for (uint8_t bit = 0U; bit < 8U; bit++) {
			if ((crc & 0x0001U) != 0U) {
				crc = (uint16_t) ((crc >> 1U) ^ 0xA001U);
			} else {
				crc >>= 1U;
			}
		}
	}

	return crc;
}

// --- Заводская конфигурация в RAM ---

/*
 * Вызывается из Init до запуска задач.
 * Обнуляет резерв, задаёт заводской NodeID,
 * пустую комплектацию и CRC.
 * Flash не изменяется.
 */
static void LoadDefaults(void) {
	memset(&g_app_config, 0, sizeof(g_app_config));

	g_app_config.magic = APP_CONFIG_MAGIC;
	g_app_config.installed_sensor_mask = APP_CONFIG_SENSOR_MASK_DEFAULT;
	g_app_config.performer_id = APP_CONFIG_DEFAULT_NODE_ID;
	g_app_config.checksum = CalculateChecksum(&g_app_config);
}

// --- Чтение UID микроконтроллера ---

/*
 * Адрес 96-битного UID соответствует STM32F103.
 * Вызывающий предоставляет буфер минимум на 12 байт.
 */
void AppConfig_GetMCU_UID(uint8_t *out_uid) {
	const uint8_t *uid_base = (const uint8_t*) 0x1FFFF7E8UL;

	if (out_uid == NULL) {
		return;
	}

	memcpy(out_uid, uid_base, 12U);
}

// --- Проверка комплектации датчиков ---

/*
 * Общая проверка для команды SET и загрузки из Flash.
 * Неполная пара отклоняется до применения конфигурации.
 */
bool AppConfig_IsInstalledSensorMaskValid(uint32_t mask) {
	const uint32_t mixer_pair =
			(1UL << (SENSOR_CHANNEL_MIXER_HORIZONTAL_1 - 1U))
					| (1UL << (SENSOR_CHANNEL_MIXER_HORIZONTAL_2 - 1U));

	const uint32_t dispenser_pair = (1UL
			<< (SENSOR_CHANNEL_DISPENSER_HORIZONTAL_1 - 1U))
			| (1UL << (SENSOR_CHANNEL_DISPENSER_HORIZONTAL_2 - 1U));

	if ((mask & ~APP_CONFIG_SENSOR_MASK_ALLOWED) != 0U) {
		return false;
	}

	const uint32_t mixer = mask & mixer_pair;
	const uint32_t dispenser = mask & dispenser_pair;

	if ((mixer != 0U) && (mixer != mixer_pair)) {
		return false;
	}

	if ((dispenser != 0U) && (dispenser != dispenser_pair)) {
		return false;
	}

	return true;
}

// --- Инициализация и загрузка конфигурации ---

/*
 * Вызывается однократно после osKernelInitialize(),
 * до запуска прикладных задач.
 *
 * Создаёт mutex, проверяет magic, CRC, семейство NodeID
 * и допустимость битов маски комплектации.
 * Недостоверная запись заменяется defaults только в RAM.
 * При невозможности создать mutex запуск прекращается.
 */
void AppConfig_Init(void) {
	const AppConfig_t *flash_config;

	configMutex = osMutexNew(&configMutex_attr);

	if (configMutex == NULL) {
		Error_Handler();
		return;
	}

	flash_config = (const AppConfig_t*) APP_CONFIG_FLASH_ADDR;

	if ((flash_config->magic == APP_CONFIG_MAGIC)
			&& (flash_config->checksum == CalculateChecksum(flash_config))
			&& (flash_config->performer_id >= CAN_ADDR_SENSOR_BOARD_BASE)
			&& (flash_config->performer_id <= CAN_ADDR_SENSOR_BOARD_LAST)
			&& AppConfig_IsInstalledSensorMaskValid(
					flash_config->installed_sensor_mask)) {
		memcpy(&g_app_config, flash_config, sizeof(g_app_config));
	} else {
		LoadDefaults();
	}
}

// --- Чтение рабочего NodeID ---

/*
 * Используется из задач, не из ISR.
 * При отсутствии mutex или отказе
 * его получения возвращается заводской адрес.
 */
uint32_t AppConfig_GetPerformerID(void) {
	uint32_t performer_id = APP_CONFIG_DEFAULT_NODE_ID;

	if (configMutex == NULL) {
		return performer_id;
	}

	if (osMutexAcquire(configMutex, osWaitForever) == osOK) {
		performer_id = g_app_config.performer_id;
		(void) osMutexRelease(configMutex);
	}

	return performer_id;
}

// --- Изменение рабочего NodeID в RAM ---

/*
 * Вызывающий сервис предварительно проверяет диапазон Sensor.
 * Изменяется только адрес в RAM.
 * Обновление CAN-фильтра и сохранение во Flash выполняются отдельно.
 */
void AppConfig_SetPerformerID(uint32_t id) {
	if (configMutex == NULL) {
		return;
	}

	if (osMutexAcquire(configMutex, osWaitForever) == osOK) {
		g_app_config.performer_id = (uint8_t) id;
		(void) osMutexRelease(configMutex);
	}
}

// --- Чтение маски комплектации ---

/*
 * Используется из задач, не из ISR.
 * Доступ к RAM-конфигурации защищён существующим configMutex.
 * Поведение при недоступном mutex соответствует GetPerformerID:
 * возвращается заводское значение.
 */
uint32_t AppConfig_GetInstalledSensorMask(void) {
	uint32_t mask = APP_CONFIG_SENSOR_MASK_DEFAULT;

	if (configMutex == NULL) {
		return mask;
	}

	if (osMutexAcquire(configMutex, osWaitForever) == osOK) {
		mask = g_app_config.installed_sensor_mask;
		(void) osMutexRelease(configMutex);
	}

	return mask;
}

// --- Изменение маски комплектации в RAM ---

/*
 * Модуль принимает только биты каналов 1..20.
 * Недопустимое значение отклоняется целиком до изменения RAM.
 * Доступ сериализуется тем же mutex, что NodeID и Commit.
 * GPIO и Flash функция не изменяет.
 */
bool AppConfig_SetInstalledSensorMask(uint32_t mask) {
	if (!AppConfig_IsInstalledSensorMaskValid(mask)) {
		return false;
	}

	if (configMutex == NULL) {
		return false;
	}

	if (osMutexAcquire(configMutex, osWaitForever) != osOK) {
		return false;
	}

	g_app_config.installed_sensor_mask = mask;

	(void) osMutexRelease(configMutex);

	return true;
}

// --- Стирание конфигурации для заводского сброса ---

/*
 * Стирается только выделенная конфигурационная страница.
 * RAM-конфигурация сохраняется для ответа прежним адресом до reset.
 * После перезапуска Init загрузит defaults.
 *
 * Отказ Unlock запрещает стирание. Результат Lock также учитывается.
 * Сам reset выполняет сервис F006.
 */
bool AppConfig_FactoryReset(void) {
	FLASH_EraseInitTypeDef erase_config = { 0 };
	uint32_t page_error = 0U;
	HAL_StatusTypeDef status;

	if (configMutex == NULL) {
		return false;
	}

	if (osMutexAcquire(configMutex, osWaitForever) != osOK) {
		return false;
	}

	erase_config.TypeErase = FLASH_TYPEERASE_PAGES;
	erase_config.PageAddress = APP_CONFIG_FLASH_ADDR;
	erase_config.NbPages = 1U;

	status = HAL_FLASH_Unlock();

	if (status == HAL_OK) {
		status = HAL_FLASHEx_Erase(&erase_config, &page_error);
	}

	if (HAL_FLASH_Lock() != HAL_OK) {
		status = HAL_ERROR;
	}

	if (osMutexRelease(configMutex) != osOK) {
		Error_Handler();
		return false;
	}

	return (status == HAL_OK);
}

// --- Сохранение RAM-конфигурации во Flash ---

/*
 * Под mutex обновляется CRC, стирается страница и записывается структура.
 * Структура занимает 16 байт и записывается четырьмя словами.
 * Unlock, Erase, Program и Lock участвуют в результате.
 * После ошибки прежняя запись может быть утрачена.
 * Независимый readback и атомарная замена записи здесь не реализованы.
 */
bool AppConfig_Commit(void) {
	FLASH_EraseInitTypeDef erase_config = { 0 };
	HAL_StatusTypeDef status = HAL_ERROR;
	uint32_t page_error = 0U;
	uint32_t flash_address = APP_CONFIG_FLASH_ADDR;
	const uint32_t *config_words;

	if (configMutex == NULL) {
		return false;
	}

	if (osMutexAcquire(configMutex, osWaitForever) != osOK) {
		return false;
	}

	g_app_config.checksum = CalculateChecksum(&g_app_config);

	erase_config.TypeErase = FLASH_TYPEERASE_PAGES;
	erase_config.PageAddress = APP_CONFIG_FLASH_ADDR;
	erase_config.NbPages = 1U;

	status = HAL_FLASH_Unlock();

	if (status == HAL_OK) {
		status = HAL_FLASHEx_Erase(&erase_config, &page_error);
	}

	if (status == HAL_OK) {
		config_words = (const uint32_t*) &g_app_config;

		for (uint32_t offset = 0U; offset < sizeof(g_app_config); offset +=
				sizeof(uint32_t)) {
			status = HAL_FLASH_Program(
			FLASH_TYPEPROGRAM_WORD, flash_address, *config_words);

			if (status != HAL_OK) {
				break;
			}

			flash_address += sizeof(uint32_t);
			config_words++;
		}
	}

	if (HAL_FLASH_Lock() != HAL_OK) {
		status = HAL_ERROR;
	}

	(void) osMutexRelease(configMutex);

	return (status == HAL_OK);
}
