#ifndef _CANHACKER_H
#define _CANHACKER_H

#include <stdbool.h>
#include <stdint.h>
#include "can_bus.h"

/* The CANHacker / Lawicel ASCII protocol, also called slcan. Each command ends
 * with CR. The answer is CR, with the requested data in front of it, or BELL if
 * the command was refused. */

#define CANHACKER_CMD_MAX_LENGTH 32     // T, 8 ID digits, DLC, 16 data digits, 4 time digits, CR

#define CANHACKER_HW_VER        0x10      // hardware version
#define CANHACKER_SW_VER        0x11      // software version
#define CANHACKER_SW_VER_MAJOR  0x01    // software major version
#define CANHACKER_SW_VER_MINOR  0x08    // software minor version
#define CANHACKER_SERIAL        "0001"    // device serial number
#define CANHACKER_CR 13
#define CANHACKER_ERROR 7
#define CANHACKER_SET_BITRATE     'S' // set CAN bit rate
#define CANHACKER_SET_BTR         's' // set CAN bit rate via
#define CANHACKER_OPEN_CAN_CHAN   'O' // open CAN channel
#define CANHACKER_CLOSE_CAN_CHAN  'C' // close CAN channel
#define CANHACKER_SEND_11BIT_ID   't' // send CAN message with 11bit ID
#define CANHACKER_SEND_29BIT_ID   'T' // send CAN message with 29bit ID
#define CANHACKER_SEND_R11BIT_ID  'r' // send CAN remote message with 11bit ID
#define CANHACKER_SEND_R29BIT_ID  'R' // send CAN remote message with 29bit ID
#define CANHACKER_READ_STATUS     'F' // read status flag byte
#define CANHACKER_SET_ACR         'M' // set Acceptance Code Register
#define CANHACKER_SET_AMR         'm' // set Acceptance Mask Register
#define CANHACKER_GET_VERSION     'V' // get hardware and software version
#define CANHACKER_GET_SW_VERSION  'v' // get software version only
#define CANHACKER_GET_SERIAL      'N' // get device serial number
#define CANHACKER_TIME_STAMP      'Z' // toggle time stamp setting
#define CANHACKER_READ_ECR        'E' // read Error Capture Register
#define CANHACKER_READ_ALCR       'A' // read Arbritation Lost Capture Register
#define CANHACKER_READ_REG        'G'   // read register conten from SJA1000
#define CANHACKER_WRITE_REG       'W'   // write register content to SJA1000
#define CANHACKER_LISTEN_ONLY     'L' // switch to listen only mode

typedef enum
{
    CANHACKER_CLOSED,
    CANHACKER_OPEN,
    CANHACKER_OPEN_LISTEN_ONLY,
} CanHacker_ChannelTypeDef;

typedef enum
{
    CANHACKER_DONE,
    CANHACKER_REFUSED,
    CANHACKER_QUEUE_FULL,   // nothing was sent, the same command may work later
} CanHacker_ResultTypeDef;

typedef struct
{
    CanHacker_ChannelTypeDef channel;
    bool timestamp;
} CanHacker_HandleTypeDef;

void CanHacker_Init(CanHacker_HandleTypeDef *canhacker);

/* Runs one command, given without its CR, and sends the answer. The one command
 * that is not answered is a frame that finds the queue full: the caller either
 * tries it again or calls CanHacker_Refuse(). */
CanHacker_ResultTypeDef CanHacker_Receive_Cmd(CanHacker_HandleTypeDef *canhacker, const char *cmd);
void CanHacker_Refuse(CanHacker_HandleTypeDef *canhacker);

void CanHacker_Receive_CanMsg(CanHacker_HandleTypeDef *canhacker, const CanBus_Frame *frame);

/* Closes the channel without an answer. */
void CanHacker_Close(CanHacker_HandleTypeDef *canhacker);

/* To be provided by the application: sends text to the host. */
void CanHacker_HostMsgReadyCallback(CanHacker_HandleTypeDef *canhacker, const char *text, uint8_t length);

#endif
