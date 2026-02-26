#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/sync.h"
#include "images.h"

// RGB pixel structure as token
typedef struct {
    int r, g, b;
} RGB_pixel;

// Token types
typedef RGB_pixel token_rgb;
typedef double token_gray;
typedef char token_ascii;

// ASCII levels for conversion
static const char asciiLevels[] = " .:-=+/tzUw*0#%@";
static const int nLevels = (int)(sizeof(asciiLevels) - 1);

// Image dimensions
int img_width = 0;
int img_height = 0;
int total_pixels = 0;

// Resized dimensions
int resized_width = 0;
int resized_height = 0;

// Timing measurement
uint32_t start_time_us = 0;
uint32_t end_time_us = 0;

// Memory measurement (linker symbols for real memory info)
extern char __data_start__, __data_end__;
extern char __bss_start__, __bss_end__;
extern char __StackLimit, __StackTop;
extern char __end__;
extern char __HeapLimit;

// Shared output buffer for ASCII characters
#define MAX_OUTPUT_SIZE 4096
static char output_buffer[MAX_OUTPUT_SIZE];

// Synchronization primitives
static mutex_t processing_mutex;
static volatile int core1_done = 0;

// Core 1 dedicated stack (must be large enough for process_rows call chain)
#define CORE1_STACK_SIZE 8192
static uint32_t core1_stack[CORE1_STACK_SIZE / sizeof(uint32_t)];

// ============================================================
// Channel (FIFO) structures - volatile to prevent optimization
// ============================================================
typedef struct {
    token_rgb *buf;
    volatile size_t size;
    volatile size_t r, w;
    volatile size_t count;
} channel_rgb;

typedef struct {
    token_gray *buf;
    volatile size_t size;
    volatile size_t r, w;
    volatile size_t count;
} channel_gray;

typedef struct {
    token_ascii *buf;
    volatile size_t size;
    volatile size_t r, w;
    volatile size_t count;
} channel_ascii;

// ============================================================
// Core-specific global FIFO backing buffers (no malloc)
// ============================================================
#define BUFFER_SIZE 64

// Core 0 buffers
static token_rgb  buf_rgb_core0[BUFFER_SIZE];
static token_rgb  buf_resized_core0[BUFFER_SIZE];
static token_gray buf_gray_core0[BUFFER_SIZE];
static token_ascii buf_ascii_core0[BUFFER_SIZE];

// Core 1 buffers
static token_rgb  buf_rgb_core1[BUFFER_SIZE];
static token_rgb  buf_resized_core1[BUFFER_SIZE];
static token_gray buf_gray_core1[BUFFER_SIZE];
static token_ascii buf_ascii_core1[BUFFER_SIZE];

// Core 0 FIFO channels (global to prevent compiler optimization)
static channel_rgb   ch_rgb_core0;
static channel_rgb   ch_resized_core0;
static channel_gray  ch_gray_core0;
static channel_ascii ch_ascii_core0;

// Core 1 FIFO channels (global to prevent compiler optimization)
static channel_rgb   ch_rgb_core1;
static channel_rgb   ch_resized_core1;
static channel_gray  ch_gray_core1;
static channel_ascii ch_ascii_core1;

// ============================================================
// FIFO create functions
// ============================================================
channel_rgb createFIFO_rgb(token_rgb* buffer, size_t size) {
    channel_rgb ch;
    ch.buf = buffer;
    ch.size = size;
    ch.r = ch.w = ch.count = 0;
    return ch;
}

channel_gray createFIFO_gray(token_gray* buffer, size_t size) {
    channel_gray ch;
    ch.buf = buffer;
    ch.size = size;
    ch.r = ch.w = ch.count = 0;
    return ch;
}

channel_ascii createFIFO_ascii(token_ascii* buffer, size_t size) {
    channel_ascii ch;
    ch.buf = buffer;
    ch.size = size;
    ch.r = ch.w = ch.count = 0;
    return ch;
}

// ============================================================
// FIFO read/write functions (noinline to prevent optimization)
// ============================================================
static void __attribute__((noinline)) readTokenRef_rgb(channel_rgb* ch, token_rgb* data) {
    if (ch->count == 0) { printf("FIFO underflow (RGB)\n"); return; }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void __attribute__((noinline)) writeTokenRef_rgb(channel_rgb* ch, token_rgb data) {
    if (ch->count == ch->size) { printf("FIFO overflow (RGB)\n"); return; }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}

static void __attribute__((noinline)) readTokenRef_gray(channel_gray* ch, token_gray* data) {
    if (ch->count == 0) { printf("FIFO underflow (Gray)\n"); return; }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void __attribute__((noinline)) writeTokenRef_gray(channel_gray* ch, token_gray data) {
    if (ch->count == ch->size) { printf("FIFO overflow (Gray)\n"); return; }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}

static void __attribute__((noinline)) readTokenRef_ascii(channel_ascii* ch, token_ascii* data) {
    if (ch->count == 0) { printf("FIFO underflow (ASCII)\n"); return; }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void __attribute__((noinline)) writeTokenRef_ascii(channel_ascii* ch, token_ascii data) {
    if (ch->count == ch->size) { printf("FIFO overflow (ASCII)\n"); return; }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}

// ============================================================
// Actor functions
// ============================================================

// resizeSDF - downsamples 2x2 block to 1 pixel (average)
void actorResizeSDF(token_rgb* input, token_rgb* output) {
    int r_sum = input[0].r + input[1].r + input[2].r + input[3].r;
    int g_sum = input[0].g + input[1].g + input[2].g + input[3].g;
    int b_sum = input[0].b + input[1].b + input[2].b + input[3].b;
    output[0].r = r_sum / 4;
    output[0].g = g_sum / 4;
    output[0].b = b_sum / 4;
}

// graySDF - converts RGB to grayscale
void actorGraySDF(token_rgb* input, token_gray* output) {
    RGB_pixel pixel = input[0];
    output[0] = (double)pixel.r * 0.3125 +
                (double)pixel.g * 0.5625 +
                (double)pixel.b * 0.125;
}

// asciiSDF - converts grayscale to ASCII
void actorAsciiSDF(token_gray* input, token_ascii* output) {
    double gray_value = input[0];
    if (gray_value < 0.0)   gray_value = 0.0;
    if (gray_value > 255.0) gray_value = 255.0;
    int level = (int)floor((double)(nLevels - 1) * (gray_value / 255.0));
    if (level < 0)           level = 0;
    if (level > nLevels - 1) level = nLevels - 1;
    output[0] = asciiLevels[level];
}

// ============================================================
// SDF actor wrappers (same pattern as sdf_resize.c)
// ============================================================

// RGB (consume) -> RGB (produce)
// Max consume/produce tokens per call (resize: 4->1)
#define MAX_TOKENS 8

void __attribute__((noinline)) actor11SDF_rgb_rgb(int consum, int prod,
                        channel_rgb* ch_in, channel_rgb* ch_out,
                        void (*f)(token_rgb*, token_rgb*)) {
    token_rgb input[MAX_TOKENS];
    token_rgb output[MAX_TOKENS];
    for (int i = 0; i < consum; i++) readTokenRef_rgb(ch_in, &input[i]);
    f(input, output);
    for (int i = 0; i < prod; i++) writeTokenRef_rgb(ch_out, output[i]);
}

// RGB (consume) -> Gray (produce)
void __attribute__((noinline)) actor11SDF_rgb_gray(int consum, int prod,
                         channel_rgb* ch_in, channel_gray* ch_out,
                         void (*f)(token_rgb*, token_gray*)) {
    token_rgb  input[MAX_TOKENS];
    token_gray output[MAX_TOKENS];
    for (int i = 0; i < consum; i++) readTokenRef_rgb(ch_in, &input[i]);
    f(input, output);
    for (int i = 0; i < prod; i++) writeTokenRef_gray(ch_out, output[i]);
}

// Gray (consume) -> ASCII (produce)
void __attribute__((noinline)) actor11SDF_gray_ascii(int consum, int prod,
                           channel_gray* ch_in, channel_ascii* ch_out,
                           void (*f)(token_gray*, token_ascii*)) {
    token_gray  input[MAX_TOKENS];
    token_ascii output[MAX_TOKENS];
    for (int i = 0; i < consum; i++) readTokenRef_gray(ch_in, &input[i]);
    f(input, output);
    for (int i = 0; i < prod; i++) writeTokenRef_ascii(ch_out, output[i]);
}

// ============================================================
// Per-core processing: uses full SDF FIFO pipeline
// ============================================================
void process_rows(int start_row, int end_row, int maxval, char* local_output,
                  channel_rgb* ch_rgb, channel_rgb* ch_resized,
                  channel_gray* ch_gray, channel_ascii* ch_ascii) {
    int output_idx = 0;

    for (int row = start_row; row < end_row; row++) {
        for (int col = 0; col < resized_width; col++) {
            RGB_pixel block[4];

            int src_row = row * 2;
            int src_col = col * 2;

            // Top-left pixel
            int src_idx = 3 + (src_row * img_width + src_col) * 3;
            block[0].r = test_ppm_1[src_idx];
            block[0].g = test_ppm_1[src_idx + 1];
            block[0].b = test_ppm_1[src_idx + 2];

            // Top-right pixel
            src_idx = 3 + (src_row * img_width + (src_col + 1)) * 3;
            block[1].r = test_ppm_1[src_idx];
            block[1].g = test_ppm_1[src_idx + 1];
            block[1].b = test_ppm_1[src_idx + 2];

            // Bottom-left pixel
            src_idx = 3 + ((src_row + 1) * img_width + src_col) * 3;
            block[2].r = test_ppm_1[src_idx];
            block[2].g = test_ppm_1[src_idx + 1];
            block[2].b = test_ppm_1[src_idx + 2];

            // Bottom-right pixel
            src_idx = 3 + ((src_row + 1) * img_width + (src_col + 1)) * 3;
            block[3].r = test_ppm_1[src_idx];
            block[3].g = test_ppm_1[src_idx + 1];
            block[3].b = test_ppm_1[src_idx + 2];

            // Normalize to 255 if needed
            if (maxval != 255) {
                for (int i = 0; i < 4; i++) {
                    block[i].r = (int)((double)block[i].r * 255.0 / (double)maxval);
                    block[i].g = (int)((double)block[i].g * 255.0 / (double)maxval);
                    block[i].b = (int)((double)block[i].b * 255.0 / (double)maxval);
                }
            }

            // Write 4 RGB pixels into FIFO
            for (int i = 0; i < 4; i++) {
                writeTokenRef_rgb(ch_rgb, block[i]);
            }

            // SDF pipeline: RGB(4) -> Resize -> RGB(1) -> Gray(1) -> ASCII(1)
            actor11SDF_rgb_rgb(4, 1, ch_rgb, ch_resized, actorResizeSDF);
            actor11SDF_rgb_gray(1, 1, ch_resized, ch_gray, actorGraySDF);
            actor11SDF_gray_ascii(1, 1, ch_gray, ch_ascii, actorAsciiSDF);

            // Read ASCII character from FIFO
            char ascii_char;
            readTokenRef_ascii(ch_ascii, &ascii_char);
            local_output[output_idx++] = ascii_char;
        }

        // Newline at end of each row
        local_output[output_idx++] = '\n';
    }

    local_output[output_idx] = '\0';
}

// ============================================================
// Core 1 entry point
// ============================================================
void core1_entry() {
    int mid_row = resized_height / 2;
    int maxval  = test_ppm_1[2];

    // Initialize Core 1 FIFO channels from global buffers
    ch_rgb_core1     = createFIFO_rgb(buf_rgb_core1, BUFFER_SIZE);
    ch_resized_core1 = createFIFO_rgb(buf_resized_core1, BUFFER_SIZE);
    ch_gray_core1    = createFIFO_gray(buf_gray_core1, BUFFER_SIZE);
    ch_ascii_core1   = createFIFO_ascii(buf_ascii_core1, BUFFER_SIZE);

    // Local output buffer for core 1 (static = global lifetime, no stack overflow)
    static char core1_output[MAX_OUTPUT_SIZE / 2];

    process_rows(mid_row, resized_height, maxval, core1_output,
                 &ch_rgb_core1, &ch_resized_core1, &ch_gray_core1, &ch_ascii_core1);

    // Write result into shared output buffer (second half)
    mutex_enter_blocking(&processing_mutex);
    int offset = 0;
    for (int row = 0; row < mid_row; row++) {
        offset += resized_width + 1; // +1 for newline
    }
    strcpy(&output_buffer[offset], core1_output);
    core1_done = 1;
    mutex_exit(&processing_mutex);
}

// ============================================================
// Memory usage
// ============================================================
void print_memory_usage(void) {
    size_t data_size = (size_t)(&__data_end__ - &__data_start__);
    size_t bss_size  = (size_t)(&__bss_end__ - &__bss_start__);
    size_t stack_size = (size_t)(&__StackTop - &__StackLimit);
    size_t heap_size  = (size_t)(&__HeapLimit - &__end__);
    size_t total_ram = 520 * 1024;

    register char *sp __asm__("sp");
    size_t stack_used = (size_t)(&__StackTop - sp);

    printf("Memory Usage:\n");
    printf("  .data  (initialized globals): %zu bytes\n", data_size);
    printf("  .bss   (zero-init globals):   %zu bytes\n", bss_size);
    printf("  Stack  (reserved):            %zu bytes\n", stack_size);
    printf("  Stack  (Core 0 used):         %zu bytes\n", stack_used);
    printf("  Heap   (available):           %zu bytes\n", heap_size);
    printf("  Total static (data+bss):      %zu bytes\n", data_size + bss_size);
    printf("  Total RAM:                    %zu KB\n", total_ram / 1024);
    printf("  RAM free (approx):            %zu bytes\n",
        total_ram - data_size - bss_size - stack_size);
}

// ============================================================
// Main processing function using dual cores
// ============================================================
void process_image(void) {
    img_width  = test_ppm_1[0];
    img_height = test_ppm_1[1];
    int maxval = test_ppm_1[2];

    total_pixels   = img_width * img_height;
    resized_width  = img_width  / 2;
    resized_height = img_height / 2;

    printf("\n========================================\n");
    printf("Processing embedded image: test_ppm_1\n");
    printf("Original: %dx%d, Maxval: %d\n", img_width, img_height, maxval);
    printf("Resized: %dx%d (2x downsampling)\n", resized_width, resized_height);
    printf("Total output pixels: %d\n", resized_width * resized_height);
    printf("DUAL-CORE MODE: Using both processor cores\n");
    printf("========================================\n\n");

    // Initialize synchronization
    mutex_init(&processing_mutex);
    core1_done = 0;

    // Record start time
    start_time_us = time_us_32();

    // Launch Core 1 to process the bottom half (with dedicated stack)
    multicore_launch_core1_with_stack(core1_entry, core1_stack, CORE1_STACK_SIZE);

    // Initialize Core 0 FIFO channels from global buffers
    ch_rgb_core0     = createFIFO_rgb(buf_rgb_core0, BUFFER_SIZE);
    ch_resized_core0 = createFIFO_rgb(buf_resized_core0, BUFFER_SIZE);
    ch_gray_core0    = createFIFO_gray(buf_gray_core0, BUFFER_SIZE);
    ch_ascii_core0   = createFIFO_ascii(buf_ascii_core0, BUFFER_SIZE);

    // Core 0 processes the top half
    int mid_row = resized_height / 2;
    static char core0_output[MAX_OUTPUT_SIZE / 2];

    process_rows(0, mid_row, maxval, core0_output,
                 &ch_rgb_core0, &ch_resized_core0, &ch_gray_core0, &ch_ascii_core0);

    // Write Core 0 result into shared output buffer (first half)
    strcpy(output_buffer, core0_output);

    // Wait for Core 1 to finish
    while (!core1_done) {
        tight_loop_contents();
    }

    // Record end time before output printing for fair compute comparison
    end_time_us = time_us_32();

    // Print the complete output
    printf("%s", output_buffer);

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
    printf("  DUAL-CORE SDF Implementation\n");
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
