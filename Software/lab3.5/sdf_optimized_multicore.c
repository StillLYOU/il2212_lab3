#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "images.h"

// ASCII levels for conversion
static const char asciiLevels[] = " .:-=+/tzUw*0#%@";
static const int nLevels = (int)(sizeof(asciiLevels) - 1);

// Image dimensions
static int img_width = 0;
static int img_height = 0;
static int total_pixels = 0;

// Resized dimensions
static int resized_width = 0;
static int resized_height = 0;

// Timing measurement
static uint32_t start_time_us = 0;
static uint32_t end_time_us = 0;

// Output buffers (each core writes its own half)
#define MAX_HALF_SIZE 2048
static char core0_result[MAX_HALF_SIZE];
static char core1_result[MAX_HALF_SIZE];
static volatile int core1_done = 0;

// ============================================================
// Direct pixel processing - inline full pipeline
// ============================================================
static inline char process_pixel(int src_row, int src_col, int maxval) {
    int idx0 = 3 + (src_row * img_width + src_col) * 3;
    int idx1 = idx0 + 3;
    int idx2 = 3 + ((src_row + 1) * img_width + src_col) * 3;
    int idx3 = idx2 + 3;

    int r_sum = test_ppm_1[idx0]     + test_ppm_1[idx1]     + test_ppm_1[idx2]     + test_ppm_1[idx3];
    int g_sum = test_ppm_1[idx0 + 1] + test_ppm_1[idx1 + 1] + test_ppm_1[idx2 + 1] + test_ppm_1[idx3 + 1];
    int b_sum = test_ppm_1[idx0 + 2] + test_ppm_1[idx1 + 2] + test_ppm_1[idx2 + 2] + test_ppm_1[idx3 + 2];

    int r = r_sum >> 2;
    int g = g_sum >> 2;
    int b = b_sum >> 2;

    if (maxval != 255) {
        r = (r * 255) / maxval;
        g = (g * 255) / maxval;
        b = (b * 255) / maxval;
    }

    int gray = (r * 80 + g * 144 + b * 32) >> 8;

    int level = (nLevels - 1) * gray / 255;
    if (level < 0) level = 0;
    if (level > nLevels - 1) level = nLevels - 1;

    return asciiLevels[level];
}

// ============================================================
// Core 1 worker: processes second half of rows into core1_result
// ============================================================
static void core1_worker(void) {
    int maxval = test_ppm_1[2];
    int mid_row = resized_height / 2;
    int idx = 0;

    for (int row = mid_row; row < resized_height; row++) {
        for (int col = 0; col < resized_width; col++) {
            core1_result[idx++] = process_pixel(row * 2, col * 2, maxval);
        }
        core1_result[idx++] = '\n';
    }
    core1_result[idx] = '\0';

    __atomic_store_n(&core1_done, 1, __ATOMIC_RELEASE);
}

// ============================================================
// Memory usage (linker symbols for real memory info)
// ============================================================
extern char __data_start__, __data_end__;
extern char __bss_start__, __bss_end__;
extern char __StackLimit, __StackTop;
extern char __end__;       // end of heap region (sbrk base)
extern char __HeapLimit;

static void print_memory_usage(void) {
    size_t data_size = (size_t)(&__data_end__ - &__data_start__);
    size_t bss_size  = (size_t)(&__bss_end__ - &__bss_start__);
    size_t stack_size = (size_t)(&__StackTop - &__StackLimit);
    size_t heap_size  = (size_t)(&__HeapLimit - &__end__);
    size_t total_ram = 520 * 1024;

    // Estimate current stack usage (Core 0) by checking SP
    register char *sp __asm__("sp");
    size_t stack_used = (size_t)(&__StackTop - sp);

    printf("Memory Usage (Optimized Multi-Core, No FIFO):\n");
    printf("  .data  (initialized globals): %zu bytes\n", data_size);
    printf("  .bss   (zero-init globals):   %zu bytes\n", bss_size);
    printf("  Stack  (reserved):            %zu bytes\n", stack_size);
    printf("  Stack  (Core 0 used):         %zu bytes\n", stack_used);
    printf("  Heap   (available):           %zu bytes\n", heap_size);
    printf("  Total static (data+bss):      %zu bytes\n", data_size + bss_size);
    printf("  Total RAM:                    %zu KB\n", total_ram / 1024);
    printf("  RAM free (approx):            %zu bytes\n",
           total_ram - data_size - bss_size - stack_size);
    printf("\n  Core 0 result buffer:         %zu bytes\n", sizeof(core0_result));
    printf("  Core 1 result buffer:         %zu bytes\n", sizeof(core1_result));
}

// ============================================================
// Main processing function
// ============================================================
static void process_image(void) {
    img_width  = test_ppm_1[0];
    img_height = test_ppm_1[1];
    int maxval = test_ppm_1[2];

    total_pixels   = img_width * img_height;
    resized_width  = img_width  / 2;
    resized_height = img_height / 2;

    int mid_row = resized_height / 2;

    printf("\n========================================\n");
    printf("Processing embedded image: test_ppm_1\n");
    printf("Original: %dx%d, Maxval: %d\n", img_width, img_height, maxval);
    printf("Resized: %dx%d (2x downsampling)\n", resized_width, resized_height);
    printf("Total output pixels: %d\n", resized_width * resized_height);
    printf("OPTIMIZED MULTI-CORE MODE:\n");
    printf("  - No FIFO / No SDF / No output buffer\n");
    printf("  - Core 0: rows 0..%d, Core 1: rows %d..%d\n", mid_row - 1, mid_row, resized_height - 1);
    printf("  - Direct pixel processing pipeline\n");
    printf("========================================\n\n");

    core1_done = 0;

    // Record start time
    start_time_us = time_us_32();

    // Launch Core 1 to process second half
    multicore_launch_core1(core1_worker);

    // Core 0 processes first half into buffer
    int idx = 0;
    for (int row = 0; row < mid_row; row++) {
        for (int col = 0; col < resized_width; col++) {
            core0_result[idx++] = process_pixel(row * 2, col * 2, maxval);
        }
        core0_result[idx++] = '\n';
    }
    core0_result[idx] = '\0';

    // Wait for Core 1 to finish
    while (!__atomic_load_n(&core1_done, __ATOMIC_ACQUIRE)) {
        tight_loop_contents();
    }

    // Record end time (before printing)
    end_time_us = time_us_32();

    // Print both halves
    printf("%s%s", core0_result, core1_result);

    uint32_t elapsed_us = end_time_us - start_time_us;
    double elapsed_ms   = elapsed_us / 1000.0;
    double elapsed_s    = elapsed_us / 1000000.0;

    printf("\n========================================\n");
    printf("Processing complete!\n");
    printf("Execution time: %.3f ms (%.6f s)\n", elapsed_ms, elapsed_s);
    printf("Output pixels: %d\n", resized_width * resized_height);
    printf("Throughput: %.2f pixels/ms\n", (double)(resized_width * resized_height) / elapsed_ms);
    printf("========================================\n");

    printf("\n");
    print_memory_usage();
    printf("========================================\n");
}

int main(void) {
    stdio_init_all();
    sleep_ms(1000);

    printf("\n\n");
    printf("========================================\n");
    printf("  PPM to ASCII with Resize - RP2350\n");
    printf("  OPTIMIZED MULTI-CORE Implementation\n");
    printf("  Using Embedded Image Data\n");
    printf("========================================\n");
    printf("System initialized!\n");

    process_image();

    printf("\nProgram finished. Halting.\n");

    while (1) {
        tight_loop_contents();
    }

    return 0;
}
