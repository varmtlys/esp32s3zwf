#pragma once
#include "../Arduino.h"
typedef void* SemaphoreHandle_t;
typedef void (*TaskFunction_t)(void*);
#define portMAX_DELAY 0
#define pdPASS 1
inline std::vector<std::pair<TaskFunction_t, void*>> g_tasks;  // started, not yet run
inline int xTaskCreate(TaskFunction_t f, const char*, int, void* p, int, void*) { g_tasks.push_back({f, p}); return pdPASS; }
inline void vTaskDelete(void*) {}
