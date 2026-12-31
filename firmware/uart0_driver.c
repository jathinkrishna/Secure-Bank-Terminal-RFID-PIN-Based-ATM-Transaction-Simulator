// uart0_pc.c
#include <lpc21xx.h>
#include "uart0_driver.h"

#define DLAB_BIT           7
#define WORD_LEN_SEL_BITS  0
#define _8BIT              3

#define U0LSR_RDR_BIT      0
#define U0LSR_THRE_BIT     5

// Initialize UART0 for PC communication
void UART0_Init(void)
{
    // Configure P0.0 as TxD0 and P0.1 as RxD0
    PINSEL0 &= ~0x0000000F;
    PINSEL0 |=  0x00000005;

    // Enable divisor latch and select 8-bit data
    U0LCR = ((1 << DLAB_BIT) | (_8BIT << WORD_LEN_SEL_BITS));

    // Set baud rate divisor
    U0DLL = 97;
    U0DLM = 0;

    // Disable divisor latch to enable normal UART operation
    U0LCR &= ~(1 << DLAB_BIT);
}

// Transmit a single character to PC
void UART0_SendChar(char c)
{
    // Wait until transmit holding register is empty
    while (!(U0LSR & (1 << U0LSR_THRE_BIT)))
        ;

    U0THR = c;
}

// Transmit a complete string through UART0
void UART0_SendString(const char *str)
{
    while (*str != '\0')
    {
        UART0_SendChar(*str);
        str++;
    }
}

// Receive response from PC with timeout
int UART0_ReceiveString(char *buf, int buf_size,
                        unsigned long timeout_loops)
{
    int rx_index = 0;
    unsigned long wait_count;
    char rx_char;

    // Reserve one byte for the null terminator
    while (rx_index < buf_size - 1)
    {
        wait_count = 0;

        // Wait until received data is available
        while (!(U0LSR & (1 << U0LSR_RDR_BIT)))
        {
            wait_count++;

            // Return error if PC does not respond
            if (wait_count >= timeout_loops)
                return -1;
        }

        // Read received character
        rx_char = (char)U0RBR;

        // '$' indicates the end of the response
        if (rx_char == '$')
            break;

        buf[rx_index++] = rx_char;
    }

    // Terminate the received string
    buf[rx_index] = '\0';

    // Return number of received characters
    return rx_index;
}
