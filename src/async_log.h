#pragma once
#include <Arduino.h>

// pmLogging writes every line to a file in flash before it returns, which can
// take several hundred ms. logAsync() only queues the line; a low-priority task
// writes it. Safe to call from any task, not from an interrupt. If the queue is
// full, the line is dropped and the number of lost lines is logged later.
void startAsyncLog();
void logAsync(const String &line);
