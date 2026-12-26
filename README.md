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
| [`STM32F105/`](STM32F105/) | Firmware (STM32CubeMX, SW4STM32, or `make`) |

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

Also changed: mini-USB to USB-C, a resettable fuse for the soldered one, smaller inductors, a 3.3 V regulator that needs no large electrolytic, a power LED, and a CAN LED on PC13, the pin the firmware toggles.

Leave solder jumper **JP1** open. It joins 5 V from the USB cable to PA9, which this firmware drives as the serial TX pin.

### Before you order

- Print the board at 1:1 and hold the USB-C socket, headers and inductors against it.
- Fit the TJA1055T/3, not the plain TJA1055T.
- C1 and C2 (10 pF) suit a crystal with a 9 pF load. Another crystal needs other values.
- R1 and R2 (5.6k) suit a node on an existing bus. All nodes together should come to about 100 ohm per line, so a small test bus needs lower values, down to 500 ohm.
- If a factory places the parts, check the rotation of every chip and diode in its preview.

## Firmware

> The firmware runs on a simulated STM32F105 but **has not run on a real board yet**.

The adapter shows up as a serial port (USB CDC, ID `0483:5740`): `COMx` on Windows 10 and later, `/dev/ttyACMx` on Linux, `/dev/cu.usbmodem...` on macOS. No driver is needed. The baud rate you pick there has no effect.

It speaks the CANHacker / Lawicel ASCII protocol, also called slcan, so CANHacker, python-can and Linux `slcand` can use it:

```python
import can
bus = can.Bus(interface="slcan", channel="/dev/ttyACM0", bitrate=125000)
bus.send(can.Message(arbitration_id=0x123, data=[0x11, 0x22], is_extended_id=False))
print(bus.recv(1))
```

Each command ends with CR. The answer is CR, or BELL (0x07) if the command was refused.

| Command | Meaning |
|---|---|
| `S4` | Bus speed, set before opening: `S1` 20, `S2` 50, `S3` 100, `S4` 125 (default), `S9` 83.3 kbit/s. Others are refused, since the TJA1055 cannot run at them |
| `O`, `L`, `C` | Open, open to listen only, close |
| `t1232AABB` | Send a frame: ID in 3 digits, length, data. `T` takes a 29-bit ID in 8 digits. `r` and `R` send remote frames |
| `Z1`, `Z0` | Add a time in ms (4 digits, 0 to 59999) to received frames, or not. `Z` alone switches over |
| `F` | Status in 2 hex digits, see below |
| `V`, `v`, `N` | Versions and serial number |

Received frames arrive in the same form as the ones you send. The CAN chip stays in standby until the bus is opened.

`F` answers `F00` when all is well. The bits: `01` received frames were dropped, `02` send queue full, `04` many errors, `08` a received frame was lost, `10` CANH or CANL is broken or shorted, `20` error passive, `80` the last frame failed or the bus is off.

The serial header J4 (115200 baud, 3.3 V) takes the same commands, but only while no computer uses the USB port. The STM32F105 senses USB power on PA9, the serial TX pin, and cannot switch that off, so every byte sent there would drop the USB connection.

### Building

`make` in `STM32F105/` builds `build/STM32F105.hex` and `.bin` with `arm-none-eabi-gcc`, and `make flash` writes it through an ST-Link on J2. The SW4STM32 project builds the same files.

If you generate code from `STM32F105.ioc` again, keep the changes in `Src/usbd_conf.c` and the device class in `Src/usbd_desc.c`. They sit outside the blocks that CubeMX leaves alone.

## Credits

Original design and firmware by Dmitry and [TheRo0T](https://github.com/TheRo0T/CAN-USB-STM32) (2015). Board v2.0 by Zektopic.
