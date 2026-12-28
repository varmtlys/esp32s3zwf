#pragma once
#include "FreeRTOS.h"
inline int xSemaphoreTakeRecursive(SemaphoreHandle_t, int) { return 1; }
inline void xSemaphoreGiveRecursive(SemaphoreHandle_t) {}
inline int xSemaphoreTake(SemaphoreHandle_t, int) { return 1; }
inline void xSemaphoreGive(SemaphoreHandle_t) {}
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return (void*)1; }
