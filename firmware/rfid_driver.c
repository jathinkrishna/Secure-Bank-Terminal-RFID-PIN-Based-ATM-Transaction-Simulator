// rfid_uart1.c
#include <lpc21xx.h>

typedef unsigned char  u8;
typedef unsigned int   u32;

#define DLAB_BIT           7
#define WORD_LEN_SEL_BITS  0
#define _8BIT              3

#define RFID_FRAME_LEN     8

// Shared RFID data and status flags
volatile unsigned char rfid_buffer[16];
volatile u8 rfid_index = 0;
volatile u8 rfid_ready = 0;

void UART1_ISR(void) __irq;

// Initialize UART1 for RFID reception
void UART1_Init(void)
{
    // Configure P0.8 as TxD1 and P0.9 as RxD1
    PINSEL0 &= ~0x000F0000;
    PINSEL0 |=  0x00050000;

    // Configure 8-bit data and baud rate divisor
    U1LCR = ((1 << DLAB_BIT) | (_8BIT << WORD_LEN_SEL_BITS));
    U1DLL = 97;
    U1DLM = 0;
    U1LCR &= ~(1 << DLAB_BIT);

    // Enable UART1 receive interrupt
    U1IER = 0x01;

    // Register UART1 interrupt handler in VIC
    VICVectAddr6 = (u32)UART1_ISR;
    VICVectCntl6 = 0x20 | 7;
    VICIntEnable = (1 << 7);
}

// Interrupt service routine for RFID data reception
void UART1_ISR(void) __irq
{
    // Identify the UART interrupt source
    u8 irq_status = U1IIR & 0x0E;

    if (irq_status == 0x04 || irq_status == 0x0C)
    {
        u8 rx_byte = U1RBR;

        // Start of RFID frame
        if (rx_byte == 0x02)
        {
            rfid_index = 0;
            rfid_ready = 0;
        }

        // End of RFID frame
        else if (rx_byte == 0x03)
        {
            // Accept card data only if length is correct
            if (rfid_index == RFID_FRAME_LEN)
            {
                rfid_buffer[rfid_index] = '\0';
                rfid_ready = 1;
            }

            rfid_index = 0;
        }

        // Store received RFID bytes in the buffer
        else if (rfid_index < 12)
        {
            rfid_buffer[rfid_index++] = rx_byte;
        }
    }

    // Acknowledge completion of interrupt
    VICVectAddr = 0x00;
}