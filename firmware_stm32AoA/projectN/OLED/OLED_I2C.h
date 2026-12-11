#ifndef __OLED_I2C_H
#define __OLED_I2C_H

#include "stm32f1xx_hal.h"

#define OLED_ADDRESS 0x78 // 0x3C << 1 (move 0R resistor on back for 0x7A)

void I2C_WriteByte(uint8_t addr, uint8_t data);
void WriteCmd(unsigned char I2C_Command);
void WriteDat(unsigned char I2C_Data);
void OLED_Init(void);
void OLED_SetPos(unsigned char x, unsigned char y);
void OLED_Fill(unsigned char fill_Data);
void OLED_CLS(void);
void OLED_ShowStr(unsigned char x, unsigned char y, unsigned char ch[]);
void OLED_ShowStrCentered(uint8_t y, const char *ch);

#endif
