#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "can_protocol.h"
typedef struct {
	uint16_t cmd_code;
	uint8_t device_id;
	uint8_t data[5];
	uint8_t data_len;
} ParsedCanCommand_t;
typedef struct {
    uint32_t magic;
    uint32_t installed_sensor_mask;
    uint8_t performer_id;
    uint8_t reserved_bytes[5];
    uint16_t checksum;
} AppConfig_t;
#define APP_CONFIG_SENSOR_MASK_ALLOWED  0x000FFFFFUL

#define APP_CONFIG_DEFAULT_NODE_ID 0x90U
#define APP_CONFIG_SENSOR_MASK_DEFAULT 0U
#define osWaitForever 0xffffffffU
#define osOK 0
static AppConfig_t g_app_config;
static void *configMutex=(void*)1;
static int injected_acquire;
static int osMutexAcquire(void *m,uint32_t t){(void)m;(void)t;return injected_acquire;}
static int osMutexRelease(void *m){(void)m;return 0;}
uint32_t AppConfig_GetPerformerID(void)
{
    uint32_t performer_id = APP_CONFIG_DEFAULT_NODE_ID;

    if (configMutex == NULL) {
        return performer_id;
    }

    if (osMutexAcquire(configMutex, osWaitForever) == osOK) {
        performer_id = g_app_config.performer_id;
        (void)osMutexRelease(configMutex);
    }

    return performer_id;
}
void AppConfig_SetPerformerID(uint32_t id)
{
    if (configMutex == NULL) {
        return;
    }

    if (osMutexAcquire(configMutex, osWaitForever) == osOK) {
        g_app_config.performer_id = (uint8_t)id;
        (void)osMutexRelease(configMutex);
    }
}
uint32_t AppConfig_GetInstalledSensorMask(void)
{
    uint32_t mask = APP_CONFIG_SENSOR_MASK_DEFAULT;

    if (configMutex == NULL) {
        return mask;
    }

    if (osMutexAcquire(configMutex, osWaitForever) == osOK) {
        mask = g_app_config.installed_sensor_mask;
        (void)osMutexRelease(configMutex);
    }

    return mask;
}
bool AppConfig_SetInstalledSensorMask(uint32_t mask)
{
    if ((mask & ~APP_CONFIG_SENSOR_MASK_ALLOWED) != 0U) {
        return false;
    }

    if (configMutex == NULL) {
        return false;
    }

    if (osMutexAcquire(configMutex, osWaitForever) != osOK) {
        return false;
    }

    g_app_config.installed_sensor_mask = mask;

    (void)osMutexRelease(configMutex);

    return true;
}
int main(void){
 g_app_config.performer_id=0x91;g_app_config.installed_sensor_mask=0x36;
 injected_acquire=0;
 assert(AppConfig_GetPerformerID()==0x91);assert(AppConfig_GetInstalledSensorMask()==0x36);
 assert(!AppConfig_SetInstalledSensorMask(0x100000));assert(g_app_config.installed_sensor_mask==0x36);
 injected_acquire=-1;
 assert(AppConfig_GetInstalledSensorMask()==0);assert(g_app_config.installed_sensor_mask==0x36);
 assert(AppConfig_GetPerformerID()==0x90);assert(g_app_config.performer_id==0x91);
 AppConfig_SetPerformerID(0x92);assert(g_app_config.performer_id==0x91);
 assert(!AppConfig_SetInstalledSensorMask(0));assert(g_app_config.installed_sensor_mask==0x36);
 puts("REPRODUCED: failed mutex acquire -> mask getter returns 0 instead of stored 0x36; NodeID getter returns 0x90 instead of stored 0x91; void NodeID setter leaves RAM unchanged without reporting failure. Mask setter reports false. Injected API-return behavior only, not real RTOS failure evidence.");
}
