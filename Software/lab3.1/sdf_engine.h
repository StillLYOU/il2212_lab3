#ifndef SDF_ENGINE_H
#define SDF_ENGINE_H

#include <stdint.h>
#include "FreeRTOS.h"
#include "queue.h"

// Token definition for SDF channels.
// - u8: used by RGB channel tokens and grayscale tokens.
// - ch: used by ASCII output tokens.
typedef union {
    uint8_t u8;
    char ch;
} token;

// Generic single-firing SDF actor function.
// One call consumes 'consum' tokens and produces 'prod' tokens.
void actor11SDF(int consum, int prod, QueueHandle_t ch_in, QueueHandle_t ch_out, void (*f)(token*, token*));

#endif // SDF_ENGINE_H