#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "images.h"

// RGB pixel structure
typedef struct {
    int r, g, b;
} RGB_pixel;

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

// Actor: graySDF - converts RGB to grayscale using floating-point
double actorGraySDF(RGB_pixel pixel) {
    double gray = (double)pixel.r * 0.3125 +
                 (double)pixel.g * 0.5625 +
                 (double)pixel.b * 0.125;
    return gray;
}

// Actor: asciiSDF - converts grayscale to ASCII character
char actorAsciiSDF(double gray_value) {
    // Clamp value to [0, 255]
    if (gray_value < 0.0) gray_value = 0.0;
    if (gray_value > 255.0) gray_value = 255.0;

    // Convert to ASCII level
    int level = (int)floor((double)(nLevels - 1) * (gray_value / 255.0));
    if (level < 0) level = 0;
    if (level > nLevels - 1) level = nLevels - 1;

    return asciiLevels[level];
}

// Main processing function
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

        // Process through pipeline: RGB -> Gray -> ASCII
        double gray = actorGraySDF(pixel);
        char ascii_char = actorAsciiSDF(gray);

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
