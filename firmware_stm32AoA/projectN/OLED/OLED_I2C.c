#include <i2c.h>
#include "OLED_I2C.h"
#include "codetab.h"

void I2C_WriteByte(uint8_t addr, uint8_t data)
{
    HAL_I2C_Mem_Write(&hi2c1, OLED_ADDRESS, addr, I2C_MEMADD_SIZE_8BIT, &data, 1, HAL_MAX_DELAY);
}

void WriteCmd(unsigned char I2C_Command)
{
    I2C_WriteByte(0x00, I2C_Command);
}

void WriteDat(unsigned char I2C_Data)
{
    I2C_WriteByte(0x40, I2C_Data);
}

void OLED_Init(void)
{
	HAL_Delay(100);

    WriteCmd(0xAE); // display off
    WriteCmd(0x20); // Set Memory Addressing Mode
    WriteCmd(0x10); // Page Addressing Mode
    WriteCmd(0xb0); // Set Page Start Address (0-7)
    WriteCmd(0xc8); // Set COM Output Scan Direction
    WriteCmd(0x00); // set low column address
    WriteCmd(0x10); // set high column address
    WriteCmd(0x40); // set start line address
    WriteCmd(0x81); // set contrast control register
    WriteCmd(0xff); // max brightness
    WriteCmd(0xa1); // set segment re-map 0 to 127
    WriteCmd(0xa6); // set normal display
    WriteCmd(0xa8); // set multiplex ratio (1 to 64)
    WriteCmd(0x3F);
    WriteCmd(0xa4); // Output follows RAM content
    WriteCmd(0xd3); // set display offset
    WriteCmd(0x00);
    WriteCmd(0xd5); // set display clock divide ratio/oscillator frequency
    WriteCmd(0xf0);
    WriteCmd(0xd9); // set pre-charge period
    WriteCmd(0x22);
    WriteCmd(0xda); // set com pins hardware configuration
    WriteCmd(0x12);
    WriteCmd(0xdb); // set vcomh
    WriteCmd(0x20);
    WriteCmd(0x8d); // set DC-DC enable
    WriteCmd(0x14);
    WriteCmd(0xaf); // turn on oled panel
}

void OLED_SetPos(unsigned char x, unsigned char y)
{
    WriteCmd(0xb0 + y);
    WriteCmd(((x & 0xf0) >> 4) | 0x10);
    WriteCmd((x & 0x0f) | 0x01);
}

void OLED_Fill(unsigned char fill_Data)
{
    unsigned char m, n;
    for (m = 0; m < 8; m++)
    {
        WriteCmd(0xb0 + m);
        WriteCmd(0x00);
        WriteCmd(0x10);
        for (n = 0; n < 128; n++)
        {
            WriteDat(fill_Data);
        }
    }
}

void OLED_CLS(void)
{
    OLED_Fill(0x00);
}

void OLED_ShowStr(unsigned char x, unsigned char y, unsigned char ch[])
{
    unsigned char c = 0, i = 0, j = 0;
    while (ch[j] != '\0')
    {
        c = ch[j] - 32;
        if (x > 120) // Wrapped at 120 so the last 6px character doesn't clip off column 127
        {
            x = 0;
            y++;
        }
        OLED_SetPos(x, y);
        for (i = 0; i < 6; i++)
            WriteDat(F6x8[c][i]);
        x += 6;
        j++;
    }
}


void OLED_ShowStrCentered(uint8_t y, const char *ch)
{
    uint16_t len = 0;
    while (ch[len] != '\0')
    {
        len++;
    }

    uint16_t width_px = len * 6U;
    uint8_t x = (width_px < 128U) ? (uint8_t)((128U - width_px) / 2U) : 0U;
    OLED_ShowStr(x, y, (unsigned char *)ch);
}
