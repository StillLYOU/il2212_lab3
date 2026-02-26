#include "sdf_functions.h"

// ASCII levels for conversion
static const char asciiLevels[] = " .:-=+/tzUw*0#%@";
static const int nLevels = (int)(sizeof(asciiLevels) - 1);

// Grayscale conversion: consumes 3 RGB tokens, produces 1 gray token
void f_grayscale(token* in, token* out) {
    // Fixed-point equivalent of:
    // gray = 0.3125*R + 0.5625*G + 0.125*B
    //      = (5*R + 9*G + 2*B) / 16
    uint16_t weighted = (uint16_t)(5U * in[0].u8 + 9U * in[1].u8 + 2U * in[2].u8);
    out[0].u8 = (uint8_t)(weighted >> 4);
}

// ASCII conversion: consumes 1 gray token, produces 1 ascii token
void f_ascii(token* in, token* out) {
    uint8_t gray_value = in[0].u8;
    int level = ((nLevels - 1) * gray_value + 127) / 255;
    out[0].ch = asciiLevels[level];
}