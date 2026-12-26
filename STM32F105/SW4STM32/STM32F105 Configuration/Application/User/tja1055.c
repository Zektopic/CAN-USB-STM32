#include "tja1055.h"

void TJA1055_Init(TJA1055_HandleTypeDef *tja1055) {
    GPIO_InitTypeDef GPIO_InitStruct;

    GPIO_InitStruct.Pin = tja1055->enPin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_LOW;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(tja1055->enPort, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = tja1055->stbPin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_LOW;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(tja1055->stbPort, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = tja1055->errPin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(tja1055->errPort, &GPIO_InitStruct);
}

void TJA1055_NormalMode(TJA1055_HandleTypeDef *tja1055) {
    HAL_GPIO_WritePin(tja1055->stbPort, tja1055->stbPin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(tja1055->enPort, tja1055->enPin, GPIO_PIN_SET);
}

void TJA1055_StanbyMode(TJA1055_HandleTypeDef *tja1055) {
    // EN first: STB low while EN is still high is the go-to-sleep command, and in
    // sleep the INH pin switches off the 5 V converter that feeds this board.
    HAL_GPIO_WritePin(tja1055->enPort, tja1055->enPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(tja1055->stbPort, tja1055->stbPin, GPIO_PIN_RESET);
}

void TJA1055_GotoSleepMode(TJA1055_HandleTypeDef *tja1055) {
    HAL_GPIO_WritePin(tja1055->stbPort, tja1055->stbPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(tja1055->enPort, tja1055->enPin, GPIO_PIN_SET);
}

void TJA1055_PoweronStanbyMode(TJA1055_HandleTypeDef *tja1055) {
    HAL_GPIO_WritePin(tja1055->stbPort, tja1055->stbPin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(tja1055->enPort, tja1055->enPin, GPIO_PIN_RESET);
}

uint8_t TJA1055_HasWireFault(TJA1055_HandleTypeDef *tja1055) {
    // In normal mode ERR is low while CANH or CANL is broken or shorted. In the
    // other modes the pin means something else.
    return HAL_GPIO_ReadPin(tja1055->stbPort, tja1055->stbPin) == GPIO_PIN_SET
        && HAL_GPIO_ReadPin(tja1055->enPort, tja1055->enPin) == GPIO_PIN_SET
        && HAL_GPIO_ReadPin(tja1055->errPort, tja1055->errPin) == GPIO_PIN_RESET;
}
