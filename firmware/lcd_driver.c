// lcd.c
#include <LPC21xx.h>
#include "types.h"
#include "define.h"
#include "delay.h"
#include "lcd_config.h"

// Send an 8-bit value to the LCD
void WriteLCD(u8 byte)
{
    WRITEBYTE(IOPIN0, LCD_DATA, byte);

    // Select write operation
    IOCLR0 = 1 << LCD_RW;

    // Generate enable pulse to latch the data
    IOSET0 = 1 << LCD_EN;
    delay_us(1);
    IOCLR0 = 1 << LCD_EN;

    delay_ms(2);
}

// Send a command to the LCD command register
void CmdLCD(u8 cmd)
{
    IOCLR0 = 1 << LCD_RS;
    WriteLCD(cmd);
}

// Initialize LCD in 8-bit communication mode
void InitLCD(void)
{
    // Configure LCD control and data pins as outputs
    IODIR0 |= ((1 << LCD_RS) | (1 << LCD_RW) | (1 << LCD_EN));
    IODIR0 |= (0xFF << LCD_DATA);

    // LCD power-on initialization sequence
    delay_ms(15);
    CmdLCD(0x30);
    delay_ms(4);
    delay_us(100);
    CmdLCD(0x30);
    delay_us(100);
    CmdLCD(0x30);

    CmdLCD(MODE_8BIT_2LINE);
    CmdLCD(DSP_ON_CUR_OFF);
    CmdLCD(CLEAR_LCD);
    CmdLCD(SHIFT_CUR_RIGHT);
}

// Display a single character on LCD
void CharLCD(u8 ch)
{
    // Select the data register
    IOSET0 = 1 << LCD_RS;
    WriteLCD(ch);
}

// Display a string until the null character
void StrLCD(s8 *str)
{
    while (*str)
        CharLCD(*str++);
}

// Display an unsigned integer
void U32LCD(u32 n)
{
    u8 digits[10];
    s32 i = 0;

    if (n == 0)
    {
        CharLCD('0');
    }
    else
    {
        // Extract individual digits in reverse order
        while (n > 0)
        {
            digits[i] = (n % 10) + 48;
            n /= 10;
            i++;
        }

        // Display digits in the correct order
        for (--i; i >= 0; i--)
            CharLCD(digits[i]);
    }
}

// Display a signed integer with its sign
void S32LCD(s32 n)
{
    if (n < 0)
    {
        CharLCD('-');
        n = -n;
    }

    U32LCD(n);
}

// Display a floating-point number
void F32LCD(f32 fn, u8 nDP)
{
    u32 int_part;
    s32 i;

    if (fn < 0.0)
    {
        CharLCD('-');
        fn = -fn;
    }

    // Display integer portion
    int_part = fn;
    U32LCD(int_part);
    CharLCD('.');

    // Display required number of decimal digits
    for (i = 0; i < nDP; i++)
    {
        fn = (fn - int_part) * 10;
        int_part = fn;
        CharLCD(int_part + 48);
    }
}

// Store custom character patterns in CGRAM
void BuildCGRAM(u8 *p, u8 nBytes)
{
    u8 i;

    // Set CGRAM starting address
    CmdLCD(GOTO_CGRAM_START);

    // Select data register and store character bytes
    IOSET0 = 1 << LCD_RS;

    for (i = 0; i < nBytes; i++)
    {
        WriteLCD(p[i]);
    }

    // Return to the LCD display memory
    CmdLCD(GOTO_LINE1_POS0);
}