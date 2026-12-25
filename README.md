# CAN-USB-STM32

A small CAN to USB adapter for **fault-tolerant (low-speed) CAN**, built on the [STM32F105](https://www.st.com/en/microcontrollers-microprocessors/stm32f105rb.html) and the [TJA1055T/3](https://www.nxp.com/part/TJA1055T) transceiver.

![CAN-USB adapter v2.0](Kicad/images/board-angle.jpg)

Fault-tolerant CAN is not the common high-speed CAN. It runs at 125 kbit/s at most and has no 120 ohm terminator. Check that your bus is the low-speed kind before you connect.

> Board v2.0 has passed KiCad's rule checks but **has not been built or tested yet**.

## Folders

| Folder | What it holds |
|---|---|
| [`Kicad/`](Kicad/) | Board v2.0 for KiCad 10: schematic, board, pictures, and the gerbers, parts list and drawings in `fabrication/` |
| [`Eagle/`](Eagle/) | The original Eagle design (2015), unchanged. `kicad-import-2025/` is its automatic KiCad import |
| [`STM32F105/`](STM32F105/) | Firmware (STM32CubeMX, SW4STM32) |

## Board v2.0

| Top | Bottom |
|---|---|
| ![Top](Kicad/images/board-top.jpg) | ![Bottom](Kicad/images/board-bottom.jpg) |

- 62 x 27 mm, two layers, all parts on the top, four holes for M2 screws. Version 1 was 50 x 50 mm.
- Power comes from the 12 V pin of the CAN header or from USB-C. When both are connected, the board uses the 12 V supply and neither source feeds the other.
- USB-C works with any charger or PC port, PD chargers included. It asks for 5 V only.

### Headers

The pin numbers are the same as on version 1, though the headers sit in new places.

| Header | Pins, from pin 1 |
|---|---|
| J1 CAN | GND, CANL, CANH, 12 V |
| J2 SWD | 3V3, CLK, GND, DIO, RST (RST is new) |
| J3 spare pins | GND, PB12, PC9, PA8 |
| J4 serial | GND, RX, TX |

J1 is for **12 V systems only**. The CAN chip needs its 12 V pin connected to work, so USB power alone runs the processor but not the bus.

### What was wrong on version 1

| Fault | Fix |
|---|---|
| The CAN chip's EN, STB and ERR pins went to PB3, PB4 and PB5, but the firmware uses PB5, PB6 and PB7. The firmware had no control over the chip. | The board now follows the firmware |
| R11 and R12, which hold the CAN chip in standby at start-up, sat outside the board and were not connected | Placed and connected |
| USB power went through a diode, which left the CAN chip below its 4.75 V minimum | A power selector chip (TPS2116) with almost no drop |
| The parts list named the 5 V TJA1055T, whose ERR output went to PB5, a pin that is not 5 V tolerant | TJA1055T/3, the version made for 3.3 V processors |
| The 5 V converter had only an electrolytic capacitor at its input | Ceramic capacitors next to the chip |
| Nothing pulled the converter's enable pin low firmly enough to switch it off when the CAN chip sleeps | 100k resistor (R17) |
| The USB data lines had no surge protection | USBLC6-2SC6 |
| The processor's six supply pins shared five capacitors | One for each pin, and an extra 1 uF at VDDA |

Also changed: mini-USB to USB-C, a resettable fuse for the soldered one, smaller inductors, a 3.3 V regulator that needs no large electrolytic, a power LED, and a CAN LED on PC13, the pin the firmware already toggles.

### Firmware notes

The firmware was not changed. As it stands it does not reach the CAN bus or the USB port yet:

- `MX_USB_DEVICE_Init()` is commented out in `main.c`, so data only comes out of the serial header (J4, 115200 baud). USB-C gives power.
- Nothing calls `TJA1055_NormalMode()`, so the transceiver stays in standby.
- CAN runs in `CAN_MODE_SILENT_LOOPBACK`, at 250 kbit/s. The transceiver allows 125 kbit/s at most.
- For the CAN LED, PC13 needs its clock switched on and an output setting. The LED lights when the pin is low.

The STM32F105 senses USB power on PA9, which is also the serial TX pin. Close solder jumper **JP1** to connect USB power to PA9, but only with firmware that does not use PA9 for serial.

### Before you order

- Print the board at 1:1 and hold the USB-C socket, headers and inductors against it.
- Fit the TJA1055T/3, not the plain TJA1055T.
- C1 and C2 (10 pF) suit a crystal with a 9 pF load. Another crystal needs other values.
- R1 and R2 (5.6k) suit a node on an existing bus. All nodes together should come to about 100 ohm per line, so a small test bus needs lower values, down to 500 ohm.
- If a factory places the parts, check the rotation of every chip and diode in its preview.

## Credits

Original design and firmware by Dmitry and [TheRo0T](https://github.com/TheRo0T/CAN-USB-STM32) (2015). Board v2.0 by Zektopic.
