#include "canhacker.h"
#include <ctype.h>
#include <string.h>
#include "utils.h"

void CanHacker_Init(CanHacker_HandleTypeDef *canhacker) {
    canhacker->channel = CANHACKER_CLOSED;
    canhacker->timestamp = false;
}

static char *putHex(char *out, uint32_t value, int digits) {
    int i;
    for (i = digits - 1; i >= 0; i--) {
        out[i] = nibble2ascii(value);
        value >>= 4;
    }
    return out + digits;
}

/* Reads exactly that many digits. */
static bool getHex(const char *in, int digits, uint32_t *value) {
    *value = 0;
    while (digits-- > 0) {
        if (!isxdigit((unsigned char)*in)) {
            return false;
        }
        *value = *value << 4 | ascii2byte(*in++);
    }
    return true;
}

static void answer(CanHacker_HandleTypeDef *canhacker, char *text, char *end) {
    *end++ = CANHACKER_CR;
    CanHacker_HostMsgReadyCallback(canhacker, text, end - text);
}

static CanHacker_ResultTypeDef execGetSWVersion(CanHacker_HandleTypeDef *canhacker) {
    char text[6] = { CANHACKER_GET_SW_VERSION };
    char *end = putHex(text + 1, CANHACKER_SW_VER_MAJOR, 2);
    answer(canhacker, text, putHex(end, CANHACKER_SW_VER_MINOR, 2));
    return CANHACKER_DONE;
}

static CanHacker_ResultTypeDef execGetVersion(CanHacker_HandleTypeDef *canhacker) {
    char text[6] = { CANHACKER_GET_VERSION };
    char *end = putHex(text + 1, CANHACKER_HW_VER, 2);
    answer(canhacker, text, putHex(end, CANHACKER_SW_VER, 2));
    return CANHACKER_DONE;
}

static CanHacker_ResultTypeDef execGetSerial(CanHacker_HandleTypeDef *canhacker) {
    char text[6] = { CANHACKER_GET_SERIAL };
    memcpy(text + 1, CANHACKER_SERIAL, 4);
    answer(canhacker, text, text + 5);
    return CANHACKER_DONE;
}

static CanHacker_ResultTypeDef execReadStatus(CanHacker_HandleTypeDef *canhacker) {
    char text[4] = { CANHACKER_READ_STATUS };
    answer(canhacker, text, putHex(text + 1, CanBus_ReadStatus(), 2));
    return CANHACKER_DONE;
}

static CanHacker_ResultTypeDef confirm(CanHacker_HandleTypeDef *canhacker) {
    char text[1];
    answer(canhacker, text, text);
    return CANHACKER_DONE;
}

static CanHacker_ResultTypeDef execTransmit(CanHacker_HandleTypeDef *canhacker, const char *cmd) {
    CanBus_Frame frame = { 0 };
    int idDigits;
    uint32_t value;
    int i;

    if (canhacker->channel != CANHACKER_OPEN) {
        return CANHACKER_REFUSED;
    }

    frame.extended = cmd[0] == CANHACKER_SEND_29BIT_ID || cmd[0] == CANHACKER_SEND_R29BIT_ID;
    frame.remote = cmd[0] == CANHACKER_SEND_R11BIT_ID || cmd[0] == CANHACKER_SEND_R29BIT_ID;
    idDigits = frame.extended ? 8 : 3;
    cmd++;

    if (!getHex(cmd, idDigits, &frame.id) || frame.id > (frame.extended ? 0x1FFFFFFF : 0x7FF)) {
        return CANHACKER_REFUSED;
    }
    cmd += idDigits;

    if (!getHex(cmd, 1, &value) || value > 8) {
        return CANHACKER_REFUSED;
    }
    frame.dlc = value;
    cmd++;

    // a remote frame has a length but carries no data
    for (i = 0; !frame.remote && i < frame.dlc; i++) {
        if (!getHex(cmd, 2, &value)) {
            return CANHACKER_REFUSED;
        }
        frame.data[i] = value;
        cmd += 2;
    }
    if (*cmd != '\0') {
        return CANHACKER_REFUSED;
    }

    return CanBus_Send(&frame) ? confirm(canhacker) : CANHACKER_QUEUE_FULL;
}

static CanHacker_ResultTypeDef execTimestamp(CanHacker_HandleTypeDef *canhacker, const char *cmd) {
    if (strcmp(cmd, "Z") == 0) {
        canhacker->timestamp = !canhacker->timestamp;
    } else if (strcmp(cmd, "Z0") == 0 || strcmp(cmd, "Z1") == 0) {
        canhacker->timestamp = cmd[1] == '1';
    } else {
        return CANHACKER_REFUSED;
    }
    return confirm(canhacker);
}

static CanHacker_ResultTypeDef execOpen(CanHacker_HandleTypeDef *canhacker, CanHacker_ChannelTypeDef channel) {
    // Opening it twice does no harm, and python-can does so. Changing the mode
    // needs a close first.
    if (canhacker->channel == CANHACKER_CLOSED) {
        if (!CanBus_Open(channel == CANHACKER_OPEN_LISTEN_ONLY)) {
            return CANHACKER_REFUSED;
        }
        canhacker->channel = channel;
    }
    return canhacker->channel == channel ? confirm(canhacker) : CANHACKER_REFUSED;
}

static CanHacker_ResultTypeDef execClose(CanHacker_HandleTypeDef *canhacker) {
    CanHacker_Close(canhacker);
    return confirm(canhacker);
}

static CanHacker_ResultTypeDef execSetBitrate(CanHacker_HandleTypeDef *canhacker, const char *cmd) {
    if (canhacker->channel != CANHACKER_CLOSED || strlen(cmd) != 2 || !CanBus_SetBitrate(cmd[1])) {
        return CANHACKER_REFUSED;
    }
    return confirm(canhacker);
}

static CanHacker_ResultTypeDef execute(CanHacker_HandleTypeDef *canhacker, const char *cmd) {
    switch (cmd[0]) {
        case CANHACKER_GET_SERIAL:
            return execGetSerial(canhacker);

        case CANHACKER_GET_VERSION:
            return execGetVersion(canhacker);

        case CANHACKER_GET_SW_VERSION:
            return execGetSWVersion(canhacker);

        case CANHACKER_READ_STATUS:
            return execReadStatus(canhacker);

        case CANHACKER_SEND_11BIT_ID:
        case CANHACKER_SEND_29BIT_ID:
        case CANHACKER_SEND_R11BIT_ID:
        case CANHACKER_SEND_R29BIT_ID:
            return execTransmit(canhacker, cmd);

        case CANHACKER_TIME_STAMP:
            return execTimestamp(canhacker, cmd);

        case CANHACKER_OPEN_CAN_CHAN:
            return execOpen(canhacker, CANHACKER_OPEN);

        case CANHACKER_LISTEN_ONLY:
            return execOpen(canhacker, CANHACKER_OPEN_LISTEN_ONLY);

        case CANHACKER_CLOSE_CAN_CHAN:
            return execClose(canhacker);

        case CANHACKER_SET_BITRATE:
            return execSetBitrate(canhacker, cmd);

        default:
            return CANHACKER_REFUSED;
    }
}

CanHacker_ResultTypeDef CanHacker_Receive_Cmd(CanHacker_HandleTypeDef *canhacker, const char *cmd) {
    CanHacker_ResultTypeDef result = execute(canhacker, cmd);
    if (result == CANHACKER_REFUSED) {
        CanHacker_Refuse(canhacker);
    }
    return result;
}

void CanHacker_Refuse(CanHacker_HandleTypeDef *canhacker) {
    const char bell = CANHACKER_ERROR;
    CanHacker_HostMsgReadyCallback(canhacker, &bell, 1);
}

void CanHacker_Receive_CanMsg(CanHacker_HandleTypeDef *canhacker, const CanBus_Frame *frame) {
    char text[CANHACKER_CMD_MAX_LENGTH];
    char *end = text;
    int i;

    if (frame->extended) {
        *end++ = frame->remote ? CANHACKER_SEND_R29BIT_ID : CANHACKER_SEND_29BIT_ID;
        end = putHex(end, frame->id, 8);
    } else {
        *end++ = frame->remote ? CANHACKER_SEND_R11BIT_ID : CANHACKER_SEND_11BIT_ID;
        end = putHex(end, frame->id, 3);
    }
    end = putHex(end, frame->dlc, 1);
    for (i = 0; !frame->remote && i < frame->dlc; i++) {
        end = putHex(end, frame->data[i], 2);
    }
    if (canhacker->timestamp) {
        end = putHex(end, frame->timestamp, 4);
    }
    answer(canhacker, text, end);
}

void CanHacker_Close(CanHacker_HandleTypeDef *canhacker) {
    if (canhacker->channel != CANHACKER_CLOSED) {
        CanBus_Close();
        canhacker->channel = CANHACKER_CLOSED;
    }
}
