#include "async_log.h"
#include <atomic>
#include "pmCommonLib.hpp"

static const UBaseType_t LOG_QUEUE_LENGTH = 32;
static QueueHandle_t logQueue = nullptr;
static std::atomic<uint32_t> lostLines{0};

static void logTask(void *) {
    String *line = nullptr;
    for (;;) {
        if (xQueueReceive(logQueue, &line, portMAX_DELAY) != pdTRUE) continue;
        pmLogging.LogLn(*line);
        delete line;
        const uint32_t lost = lostLines.exchange(0);
        if (lost > 0) pmLogging.LogLn("[LOG] " + String(lost) + " line(s) lost, log queue was full");
    }
}

void startAsyncLog() {
    QueueHandle_t queue = xQueueCreate(LOG_QUEUE_LENGTH, sizeof(String *));
    if (!queue) return;
    logQueue = queue;
    if (xTaskCreatePinnedToCore(logTask, "log", 6144, nullptr, 1, nullptr, 0) != pdPASS) {
        logQueue = nullptr;
        vQueueDelete(queue);
    }
}

void logAsync(const String &line) {
    if (!logQueue) {  // not started: better slow than silent
        pmLogging.LogLn(line);
        return;
    }
    auto *copy = new String(line);
    if (xQueueSend(logQueue, &copy, 0) != pdTRUE) {
        delete copy;
        lostLines++;
    }
}
