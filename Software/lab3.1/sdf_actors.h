#ifndef SDF_ACTORS_H
#define SDF_ACTORS_H

#include "FreeRTOS.h"
#include "task.h"

// Task declarations
void task_graySDF(void *pvParameters);
void task_asciiSDF(void *pvParameters);

#endif // SDF_ACTORS_H