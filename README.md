# SecureBank Terminal: RFID and PIN-Based ATM Transaction Simulator with PC Database Integration

![Embedded C](https://img.shields.io/badge/Embedded-C-00599C?style=flat-square) ![LPC2148](https://img.shields.io/badge/ARM7-LPC2148-0091BD?style=flat-square) ![Linux](https://img.shields.io/badge/OS-Linux-FCC624?style=flat-square) ![UART](https://img.shields.io/badge/Interface-UART-238636?style=flat-square)

**RFID and PIN-Based ATM Transaction Simulator with PC Database Integration**

## Table of Contents

- [Project Overview](#project-overview)
- [Objectives](#objectives)
- [Features](#features)
- [System Architecture](#system-architecture)
- [System Block Diagram](#system-block-diagram)
- [System Workflow](#system-workflow)
- [Hardware and Software Requirements](#hardware-and-software-requirements)
- [Pin Configuration](#pin-configuration)
- [Repository Structure](#repository-structure)
- [Build and Execution](#build-and-execution)
- [Communication Protocol](#communication-protocol)
- [Data Storage](#data-storage)
- [Hardware Testing](#hardware-testing)
- [Challenges and Solutions](#challenges-and-solutions)
- [Future Enhancements](#future-enhancements)

---

## Project Overview

SecureBank Terminal is an embedded ATM simulator built using the LPC2148 ARM7 microcontroller and a Linux-based banking application. It integrates RFID card identification, PIN authentication, matrix keypad input and LCD output with a PC-side file-based database through UART communication.

## Objectives

- Develop an embedded banking terminal using Embedded C.
- Integrate hardware peripherals with a Linux application.
- Implement account authentication, transaction processing and persistent data storage.

## Features

- RFID card validation and masked PIN authentication
- Balance enquiry, deposit and withdrawal
- Insufficient balance detection
- Mini statement displaying the last three transactions
- PIN change with confirmation
- Account blocking after three incorrect PIN attempts
- Transaction logging and persistent account records

## System Architecture

```mermaid
flowchart LR
    R[RFID Reader] -->|UART1 RX| M[LPC2148]
    K[4x4 Matrix Keypad] --> M
    M --> L[16x2 LCD]
    M <-->|UART0 TX/RX| S[MAX232]
    S <--> P[Linux Banking Application]
    P <--> U[(users.txt)]
    P <--> T[(transactions.txt)]
```
## System Block Diagram

<p align="center">
  <img src="https://github.com/user-attachments/assets/4a4cde07-369e-4a1b-9cd4-61a339fde78d"
       alt="SecureBank Terminal Block Diagram"
       width="900"
       height="450">
</p>
---

## System Workflow

```mermaid
flowchart TD
    A([Start]) --> B[Initialize LCD, keypad and UART]
    B --> C[Wait for RFID card]
    C --> D[Validate card on PC]
    D --> E{Valid and active card?}
    E -->|No| F[Display card error]
    F --> C
    E -->|Yes| G[Enter masked PIN]
    G --> H[Verify PIN on PC]
    H --> I{Correct PIN?}
    I -->|No| J{Three failed attempts?}
    J -->|Yes| K[Block account]
    K --> C
    J -->|No| G
    I -->|Yes| L[Display ATM menu]
    L --> M{Select operation}
    M --> N[Balance enquiry]
    M --> O[Deposit or withdrawal]
    M --> P[Mini statement]
    M --> Q[Change PIN]
    M -->|Exit| C
    N --> R[Process request on Linux PC]
    O --> R
    P --> R
    Q --> R
    R --> S[Display response on LCD]
    S --> T{Continue?}
    T -->|Yes| L
    T -->|No| C
```

## Hardware and Software Requirements

| Hardware | Software and tools |
| --- | --- |
| LPC2148 development board | Embedded C and C |
| RFID reader and cards | Keil µVision |
| 4×4 matrix keypad | Flash Magic |
| 16×2 LCD | Ubuntu / Linux |
| MAX232 and compatible serial adapter | GCC compiler |

## Pin Configuration

<details>
<summary><b>🔌 Click to expand Hardware Pin Mappings</b></summary>

| Component | LPC2148 Port/Pin | Description |
| :--- | :--- | :--- |
| **LCD Data** | `P0.16 - P0.23` | 8-bit data lines (D0-D7) |
| **LCD Control** | `P0.5`, `P0.6`, `P0.4` | Register Select (RS), Read/Write (RW), Enable (EN) |
| **Keypad Rows** | `P1.16 - P1.19` | GPIO outputs (scanned low sequentially) |
| **Keypad Columns** | `P1.20 - P1.23` | GPIO inputs (active low) |
| **EM-18 RFID** | `P0.9` | UART1 RXD (interrupt-driven via VIC) |
| **PC Server** | `P0.0`, `P0.1` | UART0 TXD / RXD (polling mode) |

</details>

## Working Principle

The firmware uses three application states: `STATE_IDLE`, `STATE_WAIT_PIN` and `STATE_MENU`. UART1 receives RFID data using an interrupt service routine, while UART0 exchanges requests and replies with the PC.

1. Present an RFID card to the reader.
2. The LPC2148 receives the card identifier through interrupt-driven UART1 reception.
3. The controller sends the identifier to the PC application through UART0.
4. After card validation, enter the PIN using the keypad.
5. Select a banking operation from the LCD menu.
6. The PC application processes the request, updates records when required and returns the result.
7. The LCD displays the response and allows the user to continue or exit.

## Repository Structure

```text
firmware/         LPC2148 application, drivers and headers
pc_application/   Linux banking application and serial driver
documentation/    System block diagram
images/           Hardware and LCD output photographs
README.md         Project documentation
```

## Build and Execution

### Firmware

1. Open or create an LPC2148 project in Keil µVision.
2. Add the firmware source files, required headers and startup file.
3. Enable HEX file generation and build the project.
4. Program the microcontroller using Flash Magic.
5. Connect the RFID reader, keypad, LCD and PC serial interface according to the board configuration.

### Linux Application

From the repository root, run:

```bash
cd pc_application
gcc bank_server.c serial_driver.c -o bank_server
./bank_server /dev/ttyUSB0
```

If the original source filenames are retained, compile `pc_main.c` and `uart.c` instead. Use the serial device assigned by Linux and ensure your account has permission to access it. Keep `users.txt` and `transactions.txt` in the application working directory.

## Communication Protocol

The system uses UART serial communication at 9600 baud with 8 data bits, no parity and one stop bit. The application exchanges text-based requests and responses terminated by `$`.

The RFID receiver expects a frame containing a start byte (`0x02`), eight card identifier bytes and an end byte (`0x03`).

### Example requests and responses

| Operation | Request |
| --- | --- |
| Card validation | `#CARD:12345678$` |
| PIN verification | `#CARD:12345678#PIN:1234$` |
| Balance enquiry | `#TXN:BALANCE#REQ$` |
| Deposit | `#TXN:DEPOSIT#AMOUNT:500$` |
| Withdrawal | `#TXN:WITHDRAW#AMOUNT:500$` |
| Mini statement | `#TXN:MINISTAT#REQ$` |
| PIN change | `#PIN:CHANGE#NEW:4321#CARD:12345678$` |

Example replies: `@OK#BALANCE:8700.00$` and `@ERR#INSUFFICIENT_BALANCE$`.

## Data Storage

| File | Purpose |
| --- | --- |
| `users.txt` | Card identifiers, PINs, account details and balances |
| `transactions.txt` | Transaction history used for mini statements |

Example `users.txt` record (dummy data):

```text
12345678|1234|Demo User|8700.00|ACTIVE|0
```

Fields: card ID, PIN, name, balance, account status and failed PIN attempts. Transaction records contain the card ID, transaction type and amount, separated by `|`. Deposit and withdrawal amounts must be positive multiples of 100.

Use demonstration account data only.

## Hardware Testing

The prototype was operated on physical LPC2148 hardware.

| Demonstration | Observed output |
| --- | --- |
| Hardware setup | LPC2148 board, RFID reader, keypad and LCD |
| Main menu | Balance, deposit and withdrawal options |
| Additional menu | Mini statement and PIN change options |
| Balance enquiry | LCD displays `Bal:8700.00` |

Hardware photographs are available in the `images/` directory. The standalone block diagram is in `documentation/`.

## Challenges and Solutions

| Challenge | Approach |
| --- | --- |
| RFID data reception | Interrupt-driven UART1 and frame parsing |
| MCU-to-PC communication | UART0 serial interface and response timeout handling |
| Keypad input | Matrix scanning, key release detection and input masking |
| Persistent account records | C structures and file handling |
| Transaction validation | PIN checks and insufficient balance handling |

## Future Enhancements

- Strict four-digit PIN input validation
- Session inactivity timeout
- Timestamped transaction records
- Improved credential storage and encrypted communication
- Database integration using SQLite

## Technical Skills

Embedded C · ARM7 · LPC2148 · GPIO · UART · Interrupts · Matrix keypad interfacing · LCD interfacing · Linux serial programming · C structures and file handling

## Acknowledgement

Developed as an embedded systems training project based on the Vector India SecureBank Terminal project specification.

This project is an educational simulator and is not intended for real financial transactions.
