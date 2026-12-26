#include "host_port.h"
#include "cmsis_os.h"
#include "stm32f1xx_hal.h"
#include "usbd_cdc.h"
#include "usbd_cdc_if.h"

extern UART_HandleTypeDef huart1;
extern USBD_HandleTypeDef hUsbDeviceFS;

#define TX_SIZE 2048        // powers of two
#define USB_RX_SIZE 1024
#define SERIAL_RX_SIZE 256

/* Largest single transfer. One that is a multiple of the 64-byte packet would
 * need an empty packet after it, which the CDC driver does not send, so the host
 * would keep waiting. */
#define USB_CHUNK 191
#define USB_PACKET CDC_DATA_FS_OUT_PACKET_SIZE

/* The indexes count up freely and wrap at 65536. */
static uint8_t txBuffer[TX_SIZE];
static uint16_t txHead, txTail, txInFlight;

static uint8_t usbRx[USB_RX_SIZE];
static volatile uint16_t usbRxHead;
static uint16_t usbRxTail;
static volatile bool usbRxHeld;     // the host waits until there is room again

static uint8_t serialRx[SERIAL_RX_SIZE];    // filled by circular DMA
static uint16_t serialRxTail;

static volatile uint8_t usbSessions;        // counts up when a host sets USB up
static volatile uint16_t usbSessionStart;   // usbRxHead at that moment
static uint8_t usbSessionSeen;
static volatile bool usbBusActive;
static bool useUsb;

static uint16_t serialRxHead(void) {
    return (SERIAL_RX_SIZE - huart1.hdmarx->Instance->CNDTR) % SERIAL_RX_SIZE;
}

void HostPort_Init(void) {
    HAL_UART_Receive_DMA(&huart1, serialRx, SERIAL_RX_SIZE);
}

static bool usbReady(void) {
    return hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED;
}

static bool chooseHost(void) {
    uint8_t sessions = usbSessions;

    if (sessions != usbSessionSeen) {
        usbSessionSeen = sessions;
        usbRxTail = usbSessionStart;
    } else if (useUsb == usbBusActive) {
        if (useUsb) {
            serialRxTail = serialRxHead(); // nobody can answer there now
        }
        return false;
    } else if (useUsb && serialRxTail == serialRxHead()) {
        return false; // cable out or computer asleep, and serial is quiet
    } else if (!useUsb && !usbReady()) {
        return false; // a computer is still setting USB up
    }

    if (!useUsb && txInFlight > 0) {
        HAL_UART_DMAStop(&huart1); // stops the receiving side as well
        HostPort_Init();
        serialRxTail = 0;
    }
    txInFlight = 0;
    txHead = txTail;
    useUsb = usbBusActive;
    return true;
}

static bool transferDone(void) {
    if (useUsb) {
        const USBD_CDC_HandleTypeDef *cdc = hUsbDeviceFS.pClassData;
        return cdc != NULL && cdc->TxState == 0;
    } else {
        HAL_UART_StateTypeDef state = HAL_UART_GetState(&huart1);
        return state != HAL_UART_STATE_BUSY_TX && state != HAL_UART_STATE_BUSY_TX_RX;
    }
}

bool HostPort_Poll(void) {
    bool changed = chooseHost();
    uint16_t start, length;

    if (txInFlight > 0) {
        if (!transferDone()) {
            return changed;
        }
        txTail += txInFlight;
        txInFlight = 0;
    }

    start = txTail % TX_SIZE;
    length = txHead - txTail;
    if (length > TX_SIZE - start) {
        length = TX_SIZE - start;
    }
    if (length > USB_CHUNK) {
        length = USB_CHUNK;
    } else if (length % USB_PACKET == 0 && length > 0) {
        length--;
    }
    if (length == 0) {
        return changed;
    }

    /* Neither driver copes with its interrupt coming in the middle of a call. */
    taskENTER_CRITICAL();
    if (useUsb) {
        if (usbReady() && CDC_Transmit_FS(&txBuffer[start], length) == USBD_OK) {
            txInFlight = length;
        }
    } else if (!usbBusActive) {
        if (HAL_UART_Transmit_DMA(&huart1, &txBuffer[start], length) == HAL_OK) {
            txInFlight = length;
        }
    }
    taskEXIT_CRITICAL();
    return changed;
}

int HostPort_Read(void) {
    int byte;

    if (!useUsb) {
        if (serialRxTail == serialRxHead()) {
            return -1;
        }
        byte = serialRx[serialRxTail];
        serialRxTail = (serialRxTail + 1) % SERIAL_RX_SIZE;
        return byte;
    }

    if (usbSessions != usbSessionSeen || usbRxTail == usbRxHead) {
        return -1;
    }
    byte = usbRx[usbRxTail % USB_RX_SIZE];
    __DMB(); // the interrupt may reuse the place from here on
    usbRxTail++;

    if (usbRxHeld && (uint16_t)(usbRxHead - usbRxTail) <= USB_RX_SIZE - USB_PACKET) {
        taskENTER_CRITICAL();
        if (usbRxHeld && usbReady()) {
            usbRxHeld = false;
            USBD_CDC_ReceivePacket(&hUsbDeviceFS);
        }
        taskEXIT_CRITICAL();
    }
    return byte;
}

uint16_t HostPort_TxFree(void) {
    return TX_SIZE - (uint16_t)(txHead - txTail);
}

bool HostPort_Write(const uint8_t *data, uint16_t length) {
    if (length > HostPort_TxFree()) {
        return false;
    }
    while (length-- > 0) {
        txBuffer[txHead++ % TX_SIZE] = *data++;
    }
    return true;
}

void HostPort_UsbConfigured(void) {
    usbSessionStart = usbRxHead;
    usbRxHeld = false;
    usbSessions++;
}

void HostPort_UsbBusActive(bool active) {
    usbBusActive = active;
}

/* Returns whether the driver may take the next packet. */
bool HostPort_UsbReceived(const uint8_t *data, uint32_t length) {
    while (length-- > 0) {
        usbRx[usbRxHead % USB_RX_SIZE] = *data++;
        usbRxHead++;
    }
    usbRxHeld = (uint16_t)(usbRxHead - usbRxTail) > USB_RX_SIZE - USB_PACKET;
    return !usbRxHeld;
}
