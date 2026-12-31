# SecureBank Terminal

### RFID & PIN-Based ATM Transaction Simulator with PC Database Integration

![Platform](https://img.shields.io/badge/Platform-LPC2148-blue) ![Language](https://img.shields.io/badge/Language-C-blue) ![OS](https://img.shields.io/badge/OS-Linux-orange) ![Interface](https://img.shields.io/badge/Interface-UART-green)

<p align="center">
  <img src="images/hardware_setup.jpg" width="500" alt="Actual LPC2148 ATM hardware setup">
</p>

**Embedded firmware • Linux banking application • Real hardware demonstration**

[Features](#features) · [Architecture](#system-architecture) · [Setup](#setup-and-execution) · [Testing](#testing-and-hardware-results)

An embedded ATM transaction simulator built using the LPC2148 ARM7 microcontroller and a Linux-based PC application. The system uses RFID card identification and PIN authentication to provide banking operations through a matrix keypad and LCD.

## Objective

Demonstrate embedded banking operations and microcontroller-to-PC database integration through a two-part C application: an LPC2148 ATM front-end and a Linux banking back-end.

## Features

- RFID card identification and PIN authentication
- Masked PIN entry and keypad backspace
- Balance enquiry, deposit and withdrawal
- Deposit and withdrawal validation in multiples of 100
- Mini statement displaying up to three recent transactions
- PIN change with confirmation
- Account blocking after three incorrect PIN attempts
- Persistent user records and transaction history
- UART communication between the microcontroller and PC

## Hardware requirements

- LPC2148 development board
- RFID reader and RFID cards (reader output must match the 10-byte frame described below)
- 4×4 matrix keypad
- 16×2 LCD
- Compatible serial interface (MAX232 where RS-232 level conversion is required)
- PC running Linux (Ubuntu)
- Suitable power supply and connecting wires

## Software requirements

- Embedded C and Keil µVision with an LPC2148-compatible toolchain
- Flash Magic (firmware programming utility)
- GCC compiler on Linux
- Linux serial device access

## System architecture

<p align="center">
  <img src="documentation/block_diagram.png" alt="SecureBank Terminal functional block diagram" width="950">
</p>

```mermaid
flowchart LR
    RFID[RFID reader] -->|UART1| MCU[LPC2148]
    KP[4x4 keypad] --> MCU
    MCU --> LCD[16x2 LCD]
    MCU <-->|UART0| LEVEL[MAX232 / compatible serial interface]
    LEVEL <--> PC[Linux banking application]
    PC <--> U[users.txt]
    PC <--> T[transactions.txt]
```

The LPC2148 handles card reception, keypad input and LCD output. The Linux application validates accounts, processes transactions and stores account data in text files.

## Application workflow

```mermaid
flowchart TD
    A[Power on / Tap card] --> B[Read RFID frame]
    B --> C{PC validates card?}
    C -->|No| A
    C -->|Yes| D[Enter masked PIN]
    D --> E{PC validates PIN?}
    E -->|Correct| F[ATM menu]
    E -->|Incorrect, attempts remain| D
    E -->|Blocked| A
    F --> G[Process selected banking operation]
    G --> H[Display result on LCD]
    H -->|Return to menu| F
    H -->|Exit requested| A
```

The workflow illustrates intended front-end navigation; explicit server logout remains a future improvement.

## UART configuration

| Interface | Function | LPC2148 pins |
|---|---|---|
| UART0 | PC communication | P0.0 TXD0, P0.1 RXD0 |
| UART1 | RFID communication | P0.8 TXD1, P0.9 RXD1 |

The PC application uses 9600 baud, 8 data bits, no parity and one stop bit. The firmware UART divisor is 97; the actual baud rate depends on the peripheral clock. Refer to the LCD and keypad configuration headers for their pin assignments. Verify that all pin assignments are compatible before connecting hardware. Use appropriate voltage-level conversion and a common ground.

## RFID frame format

The project specification describes a 10-byte frame: start byte `0x02`, eight ASCII card-number bytes, and end byte `0x03`. UART1 receives these bytes through an interrupt service routine.

Example for a dummy card ID `12345678`:

```text
02 31 32 33 34 35 36 37 38 03
```

## Repository structure

Suggested layout using the renamed modules; update include statements and Keil project entries to match.

```text
firmware/
    atm_main.c
    lcd_driver.c
    lcd_driver.h
    lcd_config.h
    keypad_driver.c
    keypad_config.h
    uart0_driver.c
    uart0_driver.h
    rfid_driver.c
    delay.c
    delay.h
    types.h
    bit_utils.h
pc_application/
    bank_server.c
    serial_driver.c
    serial_driver.h
    users.txt
    transactions.txt
images/
    hardware_setup.jpg
    menu_page_1.jpg
    menu_page_2.jpg
    balance_enquiry.jpg
documentation/
    block_diagram.png
README.md
.gitignore
```

## Setup and execution

### 1. Firmware

1. Open or create an LPC2148 project in Keil µVision.
2. Add the firmware source files and the appropriate LPC2148 startup file.
3. Ensure all include statements match the header filenames.
4. Build the project and generate the HEX file.
5. Flash the firmware to the LPC2148 board.
6. Connect the LCD, keypad, RFID reader and PC serial interface according to the project configuration.

### 2. Linux PC application

Open a terminal in the repository and run:

```bash
cd pc_application
gcc bank_server.c serial_driver.c -o bank_server
```

Identify the serial device:

```bash
ls /dev/ttyUSB* /dev/ttyACM*
```

Run the application with the correct serial device (example):

```bash
./bank_server /dev/ttyUSB0
```

The application loads user records and waits for requests from the MCU. Ensure the current Linux user has permission to access the serial device.

### 3. User database

The `users.txt` format is:

```text
RFID_TAG|PIN|NAME|BALANCE|STATUS|FAILED_ATTEMPTS
```

Example dummy record:

```text
12345678|1234|Demo User|5000.00|ACTIVE|0
```

Replace the example tag with the identifier received from your test RFID card. The transaction file stores records in the format `RFID_TAG|TYPE|AMOUNT`.

## Operation

1. Start the Linux application and power on the microcontroller.
2. Tap a registered RFID card.
3. Enter the PIN using the keypad and press E to confirm.
4. Select the required operation from the LCD menu.

| Key | Operation |
|---|---|
| 1 | Balance enquiry |
| 2 | Deposit |
| 3 | Withdrawal |
| 4 | Next or previous menu page |
| 5 | Mini statement |
| 6 | Change PIN |
| B | Delete last digit during input |
| E | Confirm input / return to menu on result screens |
| * | Exit (on menu or result screens) |

## Communication protocol

The firmware and PC exchange text messages terminated by `$`.

| Operation | Example request |
|---|---|
| Card verification | `#CARD:12345678$` |
| PIN verification | `#CARD:12345678#PIN:1234$` |
| Balance | `#TXN:BALANCE#REQ$` |
| Deposit | `#TXN:DEPOSIT#AMOUNT:500$` |
| Withdrawal | `#TXN:WITHDRAW#AMOUNT:100$` |
| Mini statement | `#TXN:MINISTAT#REQ$` |
| PIN change | `#PIN:CHANGE#NEW:5678#CARD:12345678$` |

Example responses: `@OK#VALID_CARD$`, `@OK#BALANCE:5000.00$`, `@ERR#INVALID_PIN$`.

## Testing and hardware results

### Hardware demonstration

The following photographs show the physical prototype and LCD outputs. They are supplied by the project developer; no independent hardware test was performed for this README.

| Main menu | Additional operations |
| :---: | :---: |
| <img src="images/menu_page_1.jpg" width="350" alt="Balance, deposit and withdrawal menu"> | <img src="images/menu_page_2.jpg" width="350" alt="Mini statement and PIN change menu"> |

<p align="center"><img src="images/balance_enquiry.jpg" width="450" alt="LCD displaying balance 8700.00"></p>
<p align="center"><em>Observed LCD balance output: ₹8700.00</em></p>

| Test | Expected result | Evidence / status |
|---|---|---|
| Hardware setup | Board and peripherals connected | Photo supplied |
| Menu navigation | Both menu pages displayed | Photos supplied |
| Balance display | Numeric balance and menu/exit options | Photo supplied |
| Invalid card | Invalid Card message | Test to document |
| Wrong PIN three times | Account blocked | Test to document |
| Deposit / withdrawal | Updated balance and transaction log | Test to document |
| Invalid amount / insufficient funds | Error response | Test to document |
| Mini statement | Up to three recent transactions | Test to document |
| PIN change | New PIN saved after confirmation | Test to document |

### Uploading the demonstration photos

Place the four JPEG photographs in the root-level `images/` folder using the exact filenames shown in the repository structure. Rotate `menu_page_2.jpg` so the LCD text is horizontal. The image references above use relative paths and will render once the files are committed.

## Challenges and troubleshooting

| Challenge | Diagnostic approach / solution |
|---|---|
| RFID data not detected | Check reader output, UART1 RX, common ground and frame delimiters. |
| PC not responding | Verify UART0 TX/RX routing, compatible signal levels, serial device permissions and matching baud rates. |
| LCD not updating | Verify data/control pin assignments, initialization and enable pulse. |
| PIN and amount input | Use masked input for PINs, backspace for corrections and E to confirm. |
| Transaction history display | Use short labels and show recent entries sequentially on the 16×2 LCD. |

These are troubleshooting approaches, not a record of independently verified fixes.

## Documentation

The `documentation/` folder contains the functional block diagram. A verified circuit schematic and demonstration video are not included; they can be added later.

## Concepts demonstrated

- ARM7 microcontroller programming and GPIO
- UART and interrupt-driven RFID reception
- Matrix keypad scanning and LCD interfacing
- Embedded state-machine design
- Linux serial communication using termios
- C structures, strings and file handling
- Authentication and transaction processing

## Limitations

This is an educational ATM simulator, not a production banking system. PINs are stored in plaintext, communication is unencrypted, and strict four-digit physical PIN entry is not enforced by the existing firmware. The system does not dispense real cash. Use only dummy account data in public repositories.

## Differences from the project specification / future improvements

- Implement the specified 30-second keypad inactivity timeout.
- Add transaction timestamps and linked-list transaction management; the current implementation reads the last three transactions from a text file using a fixed-size array.
- Re-verify the current PIN before changing it and implement the specified PIN-change failure policy.
- Add explicit PC-side logout and session expiry; the current firmware menu exit does not send a dedicated logout command.
- Enforce exactly four entered PIN digits, protect credentials and improve serial protocol validation.

## Acknowledgements

Project specification: Vector India, *SecureBank Terminal: RFID and PIN-Based ATM Transaction Simulator with PC Database Integration*.

Retain applicable attribution and license notices for any reused driver code, training materials or reference implementations.
