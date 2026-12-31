// KPM.c
#include "types.h"
#include "define.h"
#include "delay.h"
#include "keypad_config.h"
#include "lcd_driver.h"
#include "lcd_config.h"
#include <lpc21xx.h>

// Keypad lookup table for 4x4 matrix
u8 KPMLUT[4][4] =
{
    {'1','2','3','A'},
    {'4','5','6','B'},
    {'7','8','9','*'},
    {'C','0','=','E'}
};

// Configure keypad row pins as outputs
void Init_KPM(void)
{
    WRITENIBBLE(IODIR1, ROW0, 15);
}

// Check whether any key is pressed
u32 colscan(void)
{
    if (READNIBBLE(IOPIN1, COL0) < 15)
        return 0;
    else
        return 1;
}

// Identify the column of the pressed key
u32 colcheck(void)
{
    u32 col_no;

    for (col_no = 0; col_no < 4; col_no++)
    {
        if ((READBIT(IOPIN1, (col_no + COL0))) == 0)
            break;
    }

    return col_no;
}

// Identify the row of the pressed key
u32 rowcheck(void)
{
    u32 row_no;

    for (row_no = 0; row_no < 4; row_no++)
    {
        // Make one row low at a time
        WRITENIBBLE(IOPIN1, ROW0, (~(1 << row_no)));

        if (colscan() == 0)
            break;
    }

    // Restore all row pins to low
    IOCLR1 = 15 << ROW0;

    return row_no;
}

// Scan keypad and return the pressed character
u32 keyscan(void)
{
    u32 row_no, col_no, key;

    // Wait until a key is pressed
    while (colscan());

    row_no = rowcheck();
    col_no = colcheck();

    // Obtain character from lookup table
    key = KPMLUT[row_no][col_no];

    // Wait until the key is released
    while (!colscan());

    delay_ms(400);

    return key;
}

// Read numeric input with optional PIN masking
static u32 ReadNumMode(u32 mask_digits)
{
    u8 key;
    u32 num = 0, digit_count = 0;

    while (1)
    {
        CmdLCD(DSP_ON_CUR_BLK);
        key = keyscan();

        // Cancel input if E is pressed without digits
        if (key == 'E' && digit_count == 0)
        {
            CmdLCD(DSP_ON_CUR_OFF);
            return (u32)-1;
        }
        else if (key >= '0' && key <= '9')
        {
            digit_count++;

            // Convert ASCII digit and update number
            num = (num * 10) + (key - 48);

            // Hide PIN digits using asterisks
            if (mask_digits)
                CharLCD('*');
            else
                CharLCD(key);
        }
        else if (key == 'B')
        {
            // Backspace: remove the last entered digit
            if (digit_count > 0)
            {
                num = num / 10;
                digit_count--;

                CmdLCD(0x10);  // Move cursor left
                CharLCD(' ');  // Erase last character
                CmdLCD(0x10);  // Restore cursor position
            }
        }
        else if (key == 'E')
            break;

        // Stop input after seven digits
        if (digit_count > 6)
            break;

        delay_ms(500);
    }

    CmdLCD(DSP_ON_CUR_OFF);

    return num;
}

// Read transaction amount with visible digits
u32 ReadNum(void)
{
    return ReadNumMode(0);
}

// Read PIN with hidden digits
u32 ReadNumMasked(void)
{
    return ReadNumMode(1);
}
