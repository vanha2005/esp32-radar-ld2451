#pragma once
#include "logic.h"

void startTelemetry();
void queueTelemetry(const Reading &reading, uint32_t now);
