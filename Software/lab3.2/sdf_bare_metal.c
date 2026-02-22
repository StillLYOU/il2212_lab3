#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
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

// Timing measurement
uint32_t start_time_us = 0;
uint32_t end_time_us = 0;

// Memory measurement
extern char __StackLimit, __bss_end__;
extern char __HeapLimit;

// Channel structure for RGB tokens
typedef struct {
    token_rgb *buf;
    size_t size;
    size_t r, w;
    size_t count;
} channel_rgb;

// Channel structure for grayscale tokens
typedef struct {
    token_gray *buf;
    size_t size;
    size_t r, w;
    size_t count;
} channel_gray;

// Channel structure for ASCII tokens
typedef struct {
    token_ascii *buf;
    size_t size;
    size_t r, w;
    size_t count;
} channel_ascii;

// Global buffers (statically allocated, no malloc)
#define BUFFER_SIZE 32
static token_rgb buf_rgb[BUFFER_SIZE];
static token_gray buf_gray[BUFFER_SIZE];
static token_ascii buf_ascii[BUFFER_SIZE];

// Create channel functions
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

// Read/Write functions for RGB channel
static void readTokenRef_rgb(channel_rgb* ch, token_rgb* data) {
    if (ch->count == 0) {
        printf("FIFO underflow (RGB)\n");
        return;
    }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void writeTokenRef_rgb(channel_rgb* ch, token_rgb data) {
    if (ch->count == ch->size) {
        printf("FIFO overflow (RGB)\n");
        return;
    }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}

// Read/Write functions for grayscale channel
static void readTokenRef_gray(channel_gray* ch, token_gray* data) {
    if (ch->count == 0) {
        printf("FIFO underflow (Gray)\n");
        return;
    }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void writeTokenRef_gray(channel_gray* ch, token_gray data) {
    if (ch->count == ch->size) {
        printf("FIFO overflow (Gray)\n");
        return;
    }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}

// Read/Write functions for ASCII channel
static void readTokenRef_ascii(channel_ascii* ch, token_ascii* data) {
    if (ch->count == 0) {
        printf("FIFO underflow (ASCII)\n");
        return;
    }
    *data = ch->buf[ch->r];
    ch->r = (ch->r + 1) % ch->size;
    ch->count--;
}

static void writeTokenRef_ascii(channel_ascii* ch, token_ascii data) {
    if (ch->count == ch->size) {
        printf("FIFO overflow (ASCII)\n");
        return;
    }
    ch->buf[ch->w] = data;
    ch->w = (ch->w + 1) % ch->size;
    ch->count++;
}

// Actor function: graySDF - converts RGB array to grayscale array
void actorGraySDF(token_rgb* input, token_gray* output) {
    RGB_pixel pixel = input[0];
    output[0] = (double)pixel.r * 0.3125 +
                (double)pixel.g * 0.5625 +
                (double)pixel.b * 0.125;
}

// Actor function: asciiSDF - converts grayscale array to ASCII array
void actorAsciiSDF(token_gray* input, token_ascii* output) {
    double gray_value = input[0];

    // Clamp value to [0, 255]
    if (gray_value < 0.0) gray_value = 0.0;
    if (gray_value > 255.0) gray_value = 255.0;

    // Convert to ASCII level
    int level = (int)floor((double)(nLevels - 1) * (gray_value / 255.0));
    if (level < 0) level = 0;
    if (level > nLevels - 1) level = nLevels - 1;

    output[0] = asciiLevels[level];
}

// Memory usage calculation function
void print_memory_usage(void) {
    // Calculate static memory usage
    size_t static_memory = sizeof(buf_rgb) + sizeof(buf_gray) + sizeof(buf_ascii);

    // Get heap usage (should be 0 since we don't use malloc)
    char *heap_end = &__bss_end__;
    size_t heap_used = 0; // We don't use heap

    // Calculate total RAM usage
    size_t total_ram = 520 * 1024; // RP2350 has 520KB SRAM

    printf("Memory Usage:\n");
    printf("  Static buffers: %zu bytes\n", static_memory);
    printf("    - RGB buffer: %zu bytes\n", sizeof(buf_rgb));
    printf("    - Gray buffer: %zu bytes\n", sizeof(buf_gray));
    printf("    - ASCII buffer: %zu bytes\n", sizeof(buf_ascii));
    printf("  Heap used: %zu bytes\n", heap_used);
    printf("  Total static allocation: %zu bytes\n", static_memory);
    printf("  Available RAM: %zu KB\n", total_ram / 1024);
}

// SDF actor wrapper for 1-input-1-output
void actor11SDF_rgb_gray(int consum, int prod,
                         channel_rgb* ch_in, channel_gray* ch_out,
                         void (*f)(token_rgb*, token_gray*)) {
    token_rgb input[consum];
    token_gray output[prod];
    for (int i = 0; i < consum; i++) readTokenRef_rgb(ch_in, &input[i]);
    f(input, output);
    for (int i = 0; i < prod; i++) writeTokenRef_gray(ch_out, output[i]);
}

void actor11SDF_gray_ascii(int consum, int prod,
                           channel_gray* ch_in, channel_ascii* ch_out,
                           void (*f)(token_gray*, token_ascii*)) {
    token_gray input[consum];
    token_ascii output[prod];
    for (int i = 0; i < consum; i++) readTokenRef_gray(ch_in, &input[i]);
    f(input, output);
    for (int i = 0; i < prod; i++) writeTokenRef_ascii(ch_out, output[i]);
}

// Main processing function using SDF channels
void process_image(void) {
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

    // Create SDF channels using global buffers
    channel_rgb ch_rgb = createFIFO_rgb(buf_rgb, BUFFER_SIZE);
    channel_gray ch_gray = createFIFO_gray(buf_gray, BUFFER_SIZE);
    channel_ascii ch_ascii = createFIFO_ascii(buf_ascii, BUFFER_SIZE);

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

        // Write RGB pixel to channel
        writeTokenRef_rgb(&ch_rgb, pixel);

        // Process through SDF pipeline: RGB -> Gray -> ASCII
        actor11SDF_rgb_gray(1, 1, &ch_rgb, &ch_gray, actorGraySDF);
        actor11SDF_gray_ascii(1, 1, &ch_gray, &ch_ascii, actorAsciiSDF);

        // Read ASCII character from channel
        char ascii_char;
        readTokenRef_ascii(&ch_ascii, &ascii_char);

        // Output ASCII character
        putchar(ascii_char);

        // Add newline at end of each row
        if ((i + 1) % img_width == 0) {
            putchar('\n');
        }
    }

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

    // Print memory usage
    printf("\n");
    print_memory_usage();
    printf("========================================\n");
}

int main(void) {
    // Initialize stdio for UART
    stdio_init_all();

    // Wait for serial connection
    sleep_ms(1000);

    printf("\n\n");
    printf("========================================\n");
    printf("  PPM to ASCII Converter - RP2350\n");
    printf("  Bare-Metal Implementation\n");
    printf("  Using Embedded Image Data\n");
    printf("========================================\n");
    printf("System initialized!\n");

    // Process the image
    process_image();

    printf("\nProgram finished. Halting.\n");

    // Halt
    while (1) {
        tight_loop_contents();
    }

    return 0;
}
