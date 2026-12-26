#ifndef _CAN_BUS_H
#define _CAN_BUS_H

#include <stdbool.h>
#include <stdint.h>
#include "tja1055.h"

/* CAN1 and its TJA1055 transceiver as one unit: open and close the bus, and
 * pass frames through a queue in each direction. The queues are filled and
 * emptied by the CAN interrupts, so nothing here waits for the bus. */

typedef struct
{
    uint32_t id;
    uint16_t timestamp; // milliseconds, 0 to 59999
    bool extended;      // 29-bit ID
    bool remote;
    uint8_t dlc;
    uint8_t data[8];
} CanBus_Frame;

/* Status bits, in the places the Lawicel F command gives them. Bit 4 is unused
 * there and carries the fault output of the TJA1055 here. */
#define CANBUS_STATUS_RX_FULL       0x01 // a received frame was dropped, queue full
#define CANBUS_STATUS_TX_FULL       0x02 // a frame to send was refused, queue full
#define CANBUS_STATUS_WARNING       0x04 // 96 errors or more
#define CANBUS_STATUS_OVERRUN       0x08 // a received frame was lost in the CAN hardware
#define CANBUS_STATUS_WIRE_FAULT    0x10 // TJA1055: CANH or CANL broken or shorted
#define CANBUS_STATUS_PASSIVE       0x20 // error passive
#define CANBUS_STATUS_BUS_ERROR     0x80 // last frame failed, or bus off

void CanBus_Init(TJA1055_HandleTypeDef *transceiver);

/* index is the digit of the Lawicel S command. False if the TJA1055 cannot
 * run at that speed. Takes effect at the next CanBus_Open(). */
bool CanBus_SetBitrate(char index);

/* False if the bus does not go quiet, as when a wire holds it dominant. */
bool CanBus_Open(bool listenOnly);
void CanBus_Close(void);

bool CanBus_Send(const CanBus_Frame *frame);    // false: queue full
bool CanBus_Receive(CanBus_Frame *frame);       // false: nothing waiting

/* Reading clears the dropped-frame and bus error bits. */
uint8_t CanBus_ReadStatus(void);

void CanBus_TxIRQHandler(void);
void CanBus_RxIRQHandler(void);

#endif
