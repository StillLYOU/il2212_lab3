#ifndef SDF_FUNCTIONS_H
#define SDF_FUNCTIONS_H

#include "sdf_engine.h"

// Function to convert RGB to grayscale
void f_grayscale(token* in, token* out);

// Function to convert grayscale to ASCII
void f_ascii(token* in, token* out);

#endif // SDF_FUNCTIONS_H