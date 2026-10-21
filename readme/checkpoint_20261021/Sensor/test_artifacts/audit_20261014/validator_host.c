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
static uint16_t Dispatcher_ValidateCommandFormat(
		const ParsedCanCommand_t *command) {
	uint8_t first_unused_data;
	bool unused_selector = true;

	/*
	 * Для текущих команд неиспользуемые байты data[]
	 * образуют непрерывный хвост после значащих параметров.
	 */
	switch (command->cmd_code) {
	case CAN_CMD_SRV_GET_DEVICE_INFO:
	case CAN_CMD_SRV_FLASH_COMMIT:
	case CAN_CMD_SRV_GET_UID:
	case CAN_CMD_SRV_GET_STATUS:
	case CAN_CMD_SENSOR_GET_INSTALLED_MASK:
		first_unused_data = 0U;
		break;

	case CAN_CMD_SRV_REBOOT:
	case CAN_CMD_SRV_FACTORY_RESET:
		/* data[0..1] содержат защитный ключ. */
		first_unused_data = 2U;
		break;

	case CAN_CMD_SRV_SET_NODE_ID:
		/* device_id содержит новый NodeID. */
		unused_selector = false;
		first_unused_data = 0U;
		break;

	case CAN_CMD_SENSOR_SET_INSTALLED_MASK:
		/* data[0..3] содержат маску комплектации. */
		first_unused_data = 4U;
		break;

	default:
		return CAN_ERR_UNKNOWN_CMD;
	}

	if (command->data_len != sizeof(command->data)) {
		return CAN_ERR_INVALID_PARAM;
	}

	if (unused_selector && (command->device_id != 0U)) {
		return CAN_ERR_NONZERO_UNUSED;
	}

	for (uint8_t i = first_unused_data; i < sizeof(command->data); i++) {
		if (command->data[i] != 0U) {
			return CAN_ERR_NONZERO_UNUSED;
		}
	}

	if (command->cmd_code == CAN_CMD_SENSOR_SET_INSTALLED_MASK) {
		uint32_t mask = (uint32_t) command->data[0]
				| ((uint32_t) command->data[1] << 8U)
				| ((uint32_t) command->data[2] << 16U)
				| ((uint32_t) command->data[3] << 24U);

		/* Биты 20..31 маски зарезервированы. */
		if ((mask & ~APP_CONFIG_SENSOR_MASK_ALLOWED) != 0U) {
			return CAN_ERR_NONZERO_UNUSED;
		}
	}

	return CAN_ERR_NONE;
}
static unsigned checks;
static void check(ParsedCanCommand_t *c, uint16_t expected) {
 uint16_t got=Dispatcher_ValidateCommandFormat(c); ++checks;
 if(got!=expected){fprintf(stderr,"cmd=%04x got=%u expected=%u\n",c->cmd_code,got,expected);assert(got==expected);}
}
int main(void){
 const uint16_t known[]={0xf001,0xf002,0xf003,0xf004,0xf005,0xf006,0xf007,0x9022,0x9023};
 for(unsigned n=0;n<65536;n++){
  bool k=false; for(unsigned j=0;j<9;j++)if(known[j]==n)k=true;
  ParsedCanCommand_t c={.cmd_code=n,.data_len=5};check(&c,k?0:1);
  if(!k){c.device_id=255;c.data_len=0;memset(c.data,255,5);check(&c,1);}
 }
 for(unsigned j=0;j<9;j++){
  uint16_t cmd=known[j];
  for(unsigned len=0;len<256;len++){ParsedCanCommand_t c={.cmd_code=cmd,.data_len=len};check(&c,len==5?0:6);}
  for(unsigned pos=2;pos<8;pos++)for(unsigned val=1;val<256;val++){
   ParsedCanCommand_t c={.cmd_code=cmd,.data_len=5};if(pos==2)c.device_id=val;else c.data[pos-3]=val;
   bool allowed=false;
   if(cmd==0xf005 && pos==2)allowed=true;
   if((cmd==0xf002||cmd==0xf006)&&(pos==3||pos==4))allowed=true;
   if(cmd==0x9023&&(pos==3||pos==4||(pos==5&&val<16)))allowed=true;
   check(&c,allowed?0:7);
  }
 }
 for(unsigned bit=0;bit<32;bit++){
  ParsedCanCommand_t c={.cmd_code=0x9023,.data_len=5};uint32_t mask=UINT32_C(1)<<bit;
  for(unsigned k=0;k<4;k++){c.data[k]=(uint8_t)(mask>>(8*k));}
  check(&c,bit<20?0:7);
 }
 assert(sizeof(AppConfig_t)==16 && offsetof(AppConfig_t,checksum)==14);
 printf("PASS: extracted validator, %u cases; host config layout size=16 checksum=14. No RTOS/CAN hardware tested.\n",checks);
 return 0;
}
