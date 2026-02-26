#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "images.h"

// RGB pixel structure
typedef struct {
    int r, g, b;
} RGB_pixel;

// Queue handles
QueueHandle_t rgb_queue;
QueueHandle_t gray_queue;
QueueHandle_t ascii_queue;

// Image dimensions (global for tasks to access)
volatile int img_width = 0;
volatile int img_height = 0;
volatile int total_pixels = 0;

// Timing measurement
volatile uint32_t start_time_us = 0;
volatile uint32_t end_time_us = 0;

// ASCII levels for conversion
static const char asciiLevels[] = " .:-=+/tzUw*0#%@";
static const int nLevels = (int)(sizeof(asciiLevels) - 1);

// Task: graySDF - converts RGB to grayscale using floating-point
void task_graySDF(void *pvParameters) {
    (void)pvParameters;

    RGB_pixel pixel;

    while (1) {
        // Receive RGB pixel from queue
        if (xQueueReceive(rgb_queue, &pixel, portMAX_DELAY) == pdTRUE) {
            // Convert to grayscale using floating-point operations
            double gray = (double)pixel.r * 0.3125 +
                         (double)pixel.g * 0.5625 +
                         (double)pixel.b * 0.125;

            // Send grayscale value to next stage
            xQueueSend(gray_queue, &gray, portMAX_DELAY);
        }
    }
}

// Task: asciiSDF - converts grayscale to ASCII character
void task_asciiSDF(void *pvParameters) {
    (void)pvParameters;

    double gray_value;

    while (1) {
        // Receive grayscale value from queue
        if (xQueueReceive(gray_queue, &gray_value, portMAX_DELAY) == pdTRUE) {
            // Clamp value to [0, 255]
            if (gray_value < 0.0) gray_value = 0.0;
            if (gray_value > 255.0) gray_value = 255.0;

            // Convert to ASCII level
            int level = (int)floor((double)(nLevels - 1) * (gray_value / 255.0));
            if (level < 0) level = 0;
            if (level > nLevels - 1) level = nLevels - 1;

            char ascii_char = asciiLevels[level];

            // Send ASCII character to output queue
            xQueueSend(ascii_queue, &ascii_char, portMAX_DELAY);
        }
    }
}

// Task: Output - prints ASCII art via UART
void task_output(void *pvParameters) {
    (void)pvParameters;

    char ascii_char;
    int pixel_count = 0;

    while (1) {
        // Receive ASCII character from queue
        if (xQueueReceive(ascii_queue, &ascii_char, portMAX_DELAY) == pdTRUE) {
            putchar(ascii_char);
            pixel_count++;

            // Add newline at end of each row
            if (pixel_count % img_width == 0) {
                putchar('\n');
            }

            // Check if all pixels processed
            if (pixel_count >= total_pixels) {
                // Record end time
                end_time_us = time_us_32();

                // Calculate execution time
                uint32_t elapsed_us = end_time_us - start_time_us;
                double elapsed_ms = elapsed_us / 1000.0;
                double elapsed_s = elapsed_us / 1000000.0;

                printf("\n========================================\n");
                printf("Processing complete!\n");
                printf("Execution time: %.3f ms (%.6f s)\n", elapsed_ms, elapsed_s);
                printf("Total pixels: %d\n", total_pixels);
                printf("Throughput: %.2f pixels/ms\n", (double)total_pixels / elapsed_ms);
                printf("========================================\n");

                pixel_count = 0;  // Reset for next image

                // Suspend this task after completion
                vTaskSuspend(NULL);
            }
        }
    }
}

// Task: Input - reads embedded image data and feeds pipeline
void task_input(void *pvParameters) {
    (void)pvParameters;

    // Parse image header from test_ppm_1
    // Format: {width, height, maxval, r1, g1, b1, ...}
    img_width = test_ppm_1[0];
    img_height = test_ppm_1[1];
    int maxval = test_ppm_1[2];

    total_pixels = img_width * img_height;

    printf("\n========================================\n");
    printf("Processing embedded image: test_ppm_1\n");
    printf("Width: %d, Height: %d, Maxval: %d\n", img_width, img_height, maxval);
    printf("Total pixels: %d\n", total_pixels);
    printf("========================================\n\n");

    // Record start time before processing
    start_time_us = time_us_32();

    // Start from index 3 (after header)
    int idx = 3;

    for (int i = 0; i < total_pixels; i++) {
        RGB_pixel pixel;

        pixel.r = test_ppm_1[idx++];
        pixel.g = test_ppm_1[idx++];
        pixel.b = test_ppm_1[idx++];

        // Normalize to 255 if needed
        if (maxval != 255) {
            pixel.r = (int)((double)pixel.r * 255.0 / (double)maxval);
            pixel.g = (int)((double)pixel.g * 255.0 / (double)maxval);
            pixel.b = (int)((double)pixel.b * 255.0 / (double)maxval);
        }

        // Send to processing pipeline
        xQueueSend(rgb_queue, &pixel, portMAX_DELAY);
    }


    // Suspend this task after feeding all data
    vTaskSuspend(NULL);
}

int main(void) {
    // Initialize stdio for UART
    stdio_init_all();

    // Wait for USB serial connection (longer delay for stability)
    sleep_ms(1000);

    printf("\n\n");
    printf("========================================\n");
    printf("  PPM to ASCII Converter - RP2350\n");
    printf("  FreeRTOS SDF Implementation\n");
    printf("  Using Embedded Image Data\n");
    printf("========================================\n");
    printf("System initialized!\n");

    // Create queues with reasonable sizes
    printf("Creating queues...\n");
    rgb_queue = xQueueCreate(256, sizeof(RGB_pixel));
    gray_queue = xQueueCreate(256, sizeof(double));
    ascii_queue = xQueueCreate(256, sizeof(char));

    if (!rgb_queue || !gray_queue || !ascii_queue) {
        printf("ERROR: Failed to create queues\n");
        printf("rgb_queue: %p, gray_queue: %p, ascii_queue: %p\n",
               rgb_queue, gray_queue, ascii_queue);
        while (1) {
            tight_loop_contents();
        }
    }
    printf("Queues created successfully!\n");

    // Create tasks
    printf("Creating tasks...\n");
    xTaskCreate(task_input, "Input", 2048, NULL, 2, NULL);
    xTaskCreate(task_graySDF, "GraySDF", 1024, NULL, 1, NULL);
    xTaskCreate(task_asciiSDF, "AsciiSDF", 1024, NULL, 1, NULL);
    xTaskCreate(task_output, "Output", 1024, NULL, 1, NULL);

    printf("Tasks created, starting scheduler...\n");
    printf("If you see this, FreeRTOS is about to start!\n\n");

    // Start scheduler
    vTaskStartScheduler();

    // Should never reach here
    printf("ERROR: Scheduler failed to start\n");
    while (1) {
        tight_loop_contents();
    }

    return 0;
}

// FreeRTOS hooks
void vApplicationMallocFailedHook(void) {
    printf("FATAL: Malloc failed!\n");
    while (1) {
        tight_loop_contents();
    }
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    printf("FATAL: Stack overflow in task %s\n", pcTaskName);
    while (1) {
        tight_loop_contents();
    }
}

void vApplicationIdleHook(void) {
    // Idle task - could add LED blink here
}

void vApplicationTickHook(void) {
    // Tick hook
}
