#include "sdf_engine.h"

// Generic SDF actor implementation (single firing)
void actor11SDF(int consum, int prod, QueueHandle_t ch_in, QueueHandle_t ch_out, void (*f)(token*, token*)) {
    token in[consum];
    token out[prod];

    // Receive consum tokens from input queue
    for (int i = 0; i < consum; i++) {
        xQueueReceive(ch_in, &in[i], portMAX_DELAY);
    }

    // Apply the function
    f(in, out);

    // Send prod tokens to output queue
    for (int i = 0; i < prod; i++) {
        xQueueSend(ch_out, &out[i], portMAX_DELAY);
    }
}