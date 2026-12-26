#ifndef _HOST_PORT_H
#define _HOST_PORT_H

#include <stdbool.h>
#include <stdint.h>

/* The byte stream to the host, over USB or over the serial header J4.
 *
 * Only one of them is in use at a time, because they share a pin. PA9 is the
 * serial TX pin and also the USB power sense input, and the STM32F105 cannot
 * switch that sensing off. The idle serial line is high, which reads as "USB
 * power present" and lets USB work. Every low bit sent on it would drop the USB
 * connection. So USB comes first, and serial sends only while no computer talks
 * to the USB port.
 *
 * For the same reason solder jumper JP1 has to stay open: it would join the
 * driven PA9 to the 5 V of the USB cable. */

void HostPort_Init(void);

/* Call often. Starts the next transfer to the host. Returns true when another
 * host has taken over (USB was set up again, or serial took over from USB): all
 * that was waiting for the old one is gone by then. */
bool HostPort_Poll(void);

/* Next byte from the host, or -1. */
int HostPort_Read(void);

uint16_t HostPort_TxFree(void);

/* Queues all of the data, or none of it if there is no room. */
bool HostPort_Write(const uint8_t *data, uint16_t length);

/* Called from the USB interrupt. */
void HostPort_UsbConfigured(void);
void HostPort_UsbBusActive(bool active);
bool HostPort_UsbReceived(const uint8_t *data, uint32_t length);

#endif
