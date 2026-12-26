#include "can_bus.h"
#include "cmsis_os.h"

extern CAN_HandleTypeDef hcan1;
extern TIM_HandleTypeDef htim6;

#define RX_QUEUE_SIZE 128   // powers of two
#define TX_QUEUE_SIZE 32

/* A frame at 20 kbit/s takes up to 7 ms, and the controller joins the bus only
 * in the pause after one. */
#define JOIN_TIMEOUT_MS 25

#define TX_REQUESTS_DONE (CAN_TSR_RQCP0 | CAN_TSR_RQCP1 | CAN_TSR_RQCP2)

/* Each index counts up freely and is written on one side only: the interrupt or
 * the task. */
static CanBus_Frame rxQueue[RX_QUEUE_SIZE];
static volatile uint16_t rxHead, rxTail;
static CanBus_Frame txQueue[TX_QUEUE_SIZE];
static volatile uint16_t txHead, txTail;

static TJA1055_HandleTypeDef *tja;
static volatile uint8_t dropped;

/* APB1 runs at 18 MHz and MX_CAN1_Init() sets 18 time quanta a bit, so the
 * prescaler is 1 MHz divided by the bit rate. The TJA1055 allows 125 kbit/s at
 * most. It also cuts off a transmitter that stays dominant for 0.75 ms, which an
 * error flag can reach at 10 kbit/s, so that speed is left out. */
static const struct
{
    char index;
    uint8_t prescaler;
} bitrates[] = {
    { '1', 50 },    // 20 kbit/s
    { '2', 20 },    // 50 kbit/s
    { '3', 10 },    // 100 kbit/s
    { '4', 8 },     // 125 kbit/s
    { '9', 12 },    // 83.333 kbit/s, not in the Lawicel list but common on this bus
};

static bool waitForInitMode(uint32_t inak, uint32_t timeout) {
    uint32_t start = HAL_GetTick();
    while ((hcan1.Instance->MSR & CAN_MSR_INAK) != inak) {
        if (HAL_GetTick() - start > timeout) {
            return false;
        }
        osDelay(1);
    }
    return true;
}

void CanBus_Init(TJA1055_HandleTypeDef *transceiver) {
    tja = transceiver;
    HAL_TIM_Base_Start(&htim6);
    /* Stay off the bus until the host asks for it. */
    hcan1.Instance->IER = 0;
    SET_BIT(hcan1.Instance->MCR, CAN_MCR_INRQ);
}

bool CanBus_SetBitrate(char index) {
    unsigned i;
    for (i = 0; i < sizeof(bitrates) / sizeof(bitrates[0]); i++) {
        if (bitrates[i].index == index) {
            hcan1.Init.Prescaler = bitrates[i].prescaler;
            return true;
        }
    }
    return false;
}

bool CanBus_Open(bool listenOnly) {
    CAN_TypeDef *can = hcan1.Instance;

    rxHead = rxTail = 0;
    txHead = txTail = 0;
    dropped = 0;

    /* The transceiver first: in standby its RXD pin can be low, and the
     * controller would wait for the bus to go quiet. */
    TJA1055_NormalMode(tja);
    osDelay(1);

    hcan1.Init.Mode = listenOnly ? CAN_MODE_SILENT : CAN_MODE_NORMAL;
    if (HAL_CAN_Init(&hcan1) != HAL_OK || !waitForInitMode(0, JOIN_TIMEOUT_MS)) {
        CanBus_Close();
        return false;
    }

    can->ESR = CAN_ESR_LEC; // "no result yet", so that a new error shows
    can->IER = CAN_IER_TMEIE | CAN_IER_FMPIE0;
    return true;
}

void CanBus_Close(void) {
    CAN_TypeDef *can = hcan1.Instance;

    can->IER = 0;
    can->TSR = CAN_TSR_ABRQ0 | CAN_TSR_ABRQ1 | CAN_TSR_ABRQ2;
    /* The controller finishes the frame on the bus before it stops. */
    SET_BIT(can->MCR, CAN_MCR_INRQ);
    waitForInitMode(CAN_MSR_INAK, JOIN_TIMEOUT_MS);
    TJA1055_StanbyMode(tja);

    while (can->RF0R & CAN_RF0R_FMP0) {
        can->RF0R = CAN_RF0R_RFOM0;
        while (can->RF0R & CAN_RF0R_RFOM0) {
        }
    }
}

/* Moves frames from the queue into free mailboxes. Runs in the transmit
 * interrupt, or in a task with that interrupt masked. */
static void fillMailboxes(void) {
    CAN_TypeDef *can = hcan1.Instance;

    while (txTail != txHead && (can->TSR & CAN_TSR_TME)) {
        const CanBus_Frame *frame = &txQueue[txTail % TX_QUEUE_SIZE];
        CAN_TxMailBox_TypeDef *box =
            &can->sTxMailBox[(can->TSR & CAN_TSR_CODE) >> 24];
        uint32_t id = frame->extended ? (frame->id << 3) | CAN_ID_EXT : frame->id << 21;

        box->TDTR = frame->dlc;
        box->TDLR = frame->data[0] | frame->data[1] << 8 | frame->data[2] << 16
            | (uint32_t)frame->data[3] << 24;
        box->TDHR = frame->data[4] | frame->data[5] << 8 | frame->data[6] << 16
            | (uint32_t)frame->data[7] << 24;
        box->TIR = id | (frame->remote ? CAN_RTR_REMOTE : 0) | CAN_TI0R_TXRQ;
        txTail++;
    }
}

bool CanBus_Send(const CanBus_Frame *frame) {
    if ((uint16_t)(txHead - txTail) >= TX_QUEUE_SIZE) {
        return false;
    }
    txQueue[txHead % TX_QUEUE_SIZE] = *frame;

    taskENTER_CRITICAL();
    txHead++;
    fillMailboxes();
    taskEXIT_CRITICAL();
    return true;
}

void CanBus_TxIRQHandler(void) {
    uint32_t done = hcan1.Instance->TSR & TX_REQUESTS_DONE;

    hcan1.Instance->TSR = done; // written as 1 to clear
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    fillMailboxes();
}

bool CanBus_Receive(CanBus_Frame *frame) {
    if (rxTail == rxHead) {
        return false;
    }
    *frame = rxQueue[rxTail % RX_QUEUE_SIZE];
    __DMB(); // the interrupt may reuse the slot from here on
    rxTail++;
    return true;
}

void CanBus_RxIRQHandler(void) {
    CAN_TypeDef *can = hcan1.Instance;

    if (can->RF0R & CAN_RF0R_FOVR0) {
        can->RF0R = CAN_RF0R_FOVR0;
        dropped |= CANBUS_STATUS_OVERRUN;
    }

    while (can->RF0R & CAN_RF0R_FMP0) {
        if ((uint16_t)(rxHead - rxTail) >= RX_QUEUE_SIZE) {
            dropped |= CANBUS_STATUS_RX_FULL;
        } else {
            const CAN_FIFOMailBox_TypeDef *box = &can->sFIFOMailBox[CAN_FIFO0];
            CanBus_Frame *frame = &rxQueue[rxHead % RX_QUEUE_SIZE];
            uint32_t ir = box->RIR, low = box->RDLR, high = box->RDHR;
            int i;

            frame->timestamp = htim6.Instance->CNT;
            frame->extended = (ir & CAN_ID_EXT) != 0;
            frame->remote = (ir & CAN_RTR_REMOTE) != 0;
            frame->id = frame->extended ? ir >> 3 : ir >> 21;
            frame->dlc = box->RDTR & CAN_RDT0R_DLC;
            if (frame->dlc > 8) {
                frame->dlc = 8; // allowed on the bus, still 8 bytes
            }
            for (i = 0; i < 4; i++) {
                frame->data[i] = low >> (8 * i);
                frame->data[4 + i] = high >> (8 * i);
            }
            rxHead++;
        }
        can->RF0R = CAN_RF0R_RFOM0;
        while (can->RF0R & CAN_RF0R_RFOM0) {
        }
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    }
}

uint8_t CanBus_ReadStatus(void) {
    uint32_t esr = hcan1.Instance->ESR;
    uint32_t lastError = esr & CAN_ESR_LEC;
    uint8_t status;

    taskENTER_CRITICAL();
    status = dropped;
    dropped = 0;
    taskEXIT_CRITICAL();

    if ((uint16_t)(txHead - txTail) >= TX_QUEUE_SIZE) {
        status |= CANBUS_STATUS_TX_FULL;
    }
    if (esr & CAN_ESR_EWGF) {
        status |= CANBUS_STATUS_WARNING;
    }
    if (esr & CAN_ESR_EPVF) {
        status |= CANBUS_STATUS_PASSIVE;
    }
    if ((esr & CAN_ESR_BOFF) || (lastError != 0 && lastError != CAN_ESR_LEC)) {
        status |= CANBUS_STATUS_BUS_ERROR;
    }
    if (TJA1055_HasWireFault(tja)) {
        status |= CANBUS_STATUS_WIRE_FAULT;
    }
    hcan1.Instance->ESR = CAN_ESR_LEC;
    return status;
}
