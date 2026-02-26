#include "sdf_actors.h"
#include "sdf_engine.h"
#include "sdf_functions.h"

// External queue handles
extern QueueHandle_t rgb_queue;
extern QueueHandle_t gray_queue;
extern QueueHandle_t ascii_queue;

// GraySDF task: consumes 3 RGB tokens, produces 1 gray token
void task_graySDF(void *pvParameters) {
    (void)pvParameters;
    while (1) {
        actor11SDF(3, 1, rgb_queue, gray_queue, f_grayscale);
    }
}

// AsciiSDF task: consumes 1 gray token, produces 1 ascii token
void task_asciiSDF(void *pvParameters) {
    (void)pvParameters;
    while (1) {
        actor11SDF(1, 1, gray_queue, ascii_queue, f_ascii);
    }
}