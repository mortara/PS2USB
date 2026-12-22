#pragma once
#include <stdint.h>

// Finds the mouse report in a HID report descriptor and decodes reports with
// it. Pure logic without hardware access, covered by test/hid_mouse.cpp.

struct MouseReport {
    int16_t x = 0;
    int16_t y = 0;
    int8_t wheel = 0;
    uint8_t buttons = 0;
};

// Offsets are relative to the report payload (after the report-ID byte, if any).
struct HidMouseLayout {
    struct Field {
        uint16_t bitOffset = 0;
        uint8_t bitSize = 8;
    };

    bool valid = false;           // X and Y were found
    uint8_t interfaceNumber = 0;  // filled in by the caller
    uint8_t reportId = 0;         // 0 = device has no report IDs
    uint16_t buttonBitOffset = 0;
    uint8_t buttonCount = 0;
    Field x;
    Field y;
    Field wheel;
    bool wheelPresent = false;
};

constexpr int32_t clampTo(int32_t value, int32_t low, int32_t high) {
    return value < low ? low : (value > high ? high : value);
}

// Returns 0 if the field does not fit entirely within dataLen bytes.
constexpr int32_t extractBitsSigned(const uint8_t *data, uint16_t dataLen, uint16_t bitOffset, uint8_t bitSize) {
    if (!data || bitSize == 0 || bitSize > 32) return 0;
    const uint16_t firstByte = bitOffset / 8;
    const uint8_t shift = bitOffset % 8;
    const uint8_t byteCount = (shift + bitSize + 7) / 8;
    // Reject truncated reports rather than silently returning partial data.
    if (uint32_t(firstByte) + byteCount > dataLen) return 0;

    uint64_t raw = 0;  // an unaligned 32-bit field spans 5 bytes
    for (uint8_t i = 0; i < byteCount; i++) raw |= uint64_t(data[firstByte + i]) << (8 * i);
    const uint32_t mask = bitSize == 32 ? 0xFFFFFFFFu : (1u << bitSize) - 1u;
    uint32_t value = uint32_t(raw >> shift) & mask;
    if (value & (1u << (bitSize - 1))) value |= ~mask;  // sign-extend
    return int32_t(value);
}

// 'data' is the report as received, including the report-ID byte if the device
// uses report IDs. Returns false if this is not the mouse report or too short.
constexpr bool decodeMouseReport(const HidMouseLayout &layout, const uint8_t *data, uint16_t len, MouseReport &out) {
    if (!layout.valid || !data) return false;
    if (layout.reportId != 0) {
        if (len < 2 || data[0] != layout.reportId) return false;
        data++;
        len--;
    }
    const uint32_t bitCount = uint32_t(len) * 8;
    if (uint32_t(layout.x.bitOffset) + layout.x.bitSize > bitCount) return false;
    if (uint32_t(layout.y.bitOffset) + layout.y.bitSize > bitCount) return false;

    out = {};
    out.x = int16_t(clampTo(extractBitsSigned(data, len, layout.x.bitOffset, layout.x.bitSize), -32767, 32767));
    out.y = int16_t(clampTo(extractBitsSigned(data, len, layout.y.bitOffset, layout.y.bitSize), -32767, 32767));
    if (layout.wheelPresent) {
        out.wheel = int8_t(clampTo(extractBitsSigned(data, len, layout.wheel.bitOffset, layout.wheel.bitSize), -128, 127));
    }
    for (uint8_t i = 0; i < layout.buttonCount && i < 8; i++) {
        if (extractBitsSigned(data, len, layout.buttonBitOffset + i, 1) & 1) out.buttons |= uint8_t(1u << i);
    }
    return true;
}

// Walks the items of a report descriptor (HID 1.11, section 6.2.2). Use
// parseHidMouseLayout() below.
class HidMouseLayoutParser {
public:
    constexpr HidMouseLayout parse(const uint8_t *desc, uint16_t len) {
        uint16_t pos = 0;
        while (pos < len) {
            const uint8_t prefix = desc[pos++];
            const uint8_t size = (prefix & 0x03) == 3 ? 4 : (prefix & 0x03);
            if (pos + size > len) break;
            uint32_t value = 0;
            for (uint8_t i = 0; i < size; i++) value |= uint32_t(desc[pos + i]) << (8 * i);
            pos += size;

            const uint8_t type = (prefix >> 2) & 0x03;
            const uint8_t tag = (prefix >> 4) & 0x0F;
            if (type == TYPE_MAIN) onMain(tag, value);
            else if (type == TYPE_GLOBAL) onGlobal(tag, value);
            else if (type == TYPE_LOCAL) onLocal(tag, value);
        }
        layout.valid = foundX && foundY;
        if (layout.buttonCount > 8) layout.buttonCount = 8;
        return layout.valid ? layout : HidMouseLayout{};
    }

private:
    static constexpr uint8_t TYPE_MAIN = 0, TYPE_GLOBAL = 1, TYPE_LOCAL = 2;
    static constexpr uint8_t MAIN_INPUT = 8, MAIN_COLLECTION = 10, MAIN_END_COLLECTION = 12;
    static constexpr uint8_t GLOBAL_USAGE_PAGE = 0, GLOBAL_REPORT_SIZE = 7, GLOBAL_REPORT_ID = 8, GLOBAL_REPORT_COUNT = 9;
    static constexpr uint8_t LOCAL_USAGE = 0, LOCAL_USAGE_MIN = 1, LOCAL_USAGE_MAX = 2;
    static constexpr uint16_t PAGE_GENERIC_DESKTOP = 0x01, PAGE_BUTTON = 0x09;
    static constexpr uint8_t USAGE_POINTER = 0x01, USAGE_MOUSE = 0x02, USAGE_X = 0x30, USAGE_Y = 0x31, USAGE_WHEEL = 0x38;
    static constexpr uint8_t MAX_USAGES = 16;

    HidMouseLayout layout;
    bool foundX = false, foundY = false;

    // Global items: valid until changed.
    uint16_t usagePage = 0;  // 16 bit: vendor page 0xFF01 must not alias Generic Desktop
    uint8_t reportSize = 0, reportCount = 0, reportId = 0;

    // Local items: valid for the next main item only.
    uint8_t usages[MAX_USAGES] = {};
    uint8_t usageCount = 0;
    uint8_t usageMin = 0, usageMax = 0;
    bool hasUsageRange = false;

    int depth = 0;
    int mouseDepth = -1;  // depth of the mouse collection, -1 = outside

    uint16_t bitOffsets[256] = {};  // next free bit of each report ID

    constexpr void onGlobal(uint8_t tag, uint32_t value) {
        if (tag == GLOBAL_USAGE_PAGE) usagePage = uint16_t(value);
        else if (tag == GLOBAL_REPORT_SIZE) reportSize = uint8_t(value);
        else if (tag == GLOBAL_REPORT_ID) reportId = uint8_t(value);
        else if (tag == GLOBAL_REPORT_COUNT) reportCount = uint8_t(value);
    }

    constexpr void onLocal(uint8_t tag, uint32_t value) {
        if (tag == LOCAL_USAGE) {
            if (usageCount < MAX_USAGES) usages[usageCount++] = uint8_t(value);
        } else if (tag == LOCAL_USAGE_MIN) {
            usageMin = uint8_t(value);
            hasUsageRange = true;
        } else if (tag == LOCAL_USAGE_MAX) {
            usageMax = uint8_t(value);
            hasUsageRange = true;
        }
    }

    constexpr void onMain(uint8_t tag, uint32_t value) {
        if (tag == MAIN_COLLECTION) {
            depth++;
            if (mouseDepth < 0 && usagePage == PAGE_GENERIC_DESKTOP && usageCount > 0 &&
                (usages[0] == USAGE_MOUSE || usages[0] == USAGE_POINTER)) {
                mouseDepth = depth;
            }
        } else if (tag == MAIN_END_COLLECTION) {
            if (depth == mouseDepth) mouseDepth = -1;
            depth--;
        } else if (tag == MAIN_INPUT) {
            const bool isConstant = value & 0x01;  // padding
            if (mouseDepth >= 0 && !isConstant) onMouseInput();
            bitOffsets[reportId] += uint16_t(reportSize) * reportCount;
        }
        usageCount = 0;
        usageMin = usageMax = 0;
        hasUsageRange = false;
    }

    constexpr void onMouseInput() {
        const uint16_t offset = bitOffsets[reportId];
        if (usagePage == PAGE_BUTTON) {
            if (layout.buttonCount == 0) {
                layout.buttonBitOffset = offset;
                layout.reportId = reportId;
            }
            layout.buttonCount += reportCount;
        } else if (usagePage == PAGE_GENERIC_DESKTOP) {
            for (uint8_t slot = 0; slot < reportCount; slot++) {
                HidMouseLayout::Field field;
                field.bitOffset = offset + uint16_t(slot) * reportSize;
                field.bitSize = reportSize;
                onAxis(usageOf(slot), field);
            }
        }
    }

    constexpr uint8_t usageOf(uint8_t slot) const {
        if (slot < usageCount) return usages[slot];
        if (hasUsageRange && usageMin + slot <= usageMax) return usageMin + slot;
        return 0;
    }

    // Y and wheel count only if they are in the same report as X.
    constexpr void onAxis(uint8_t usage, HidMouseLayout::Field field) {
        const bool sameReport = foundX && layout.reportId == reportId;
        if (usage == USAGE_X) {
            if (foundX && !sameReport) foundY = layout.wheelPresent = false;
            layout.x = field;
            layout.reportId = reportId;
            foundX = true;
        } else if (usage == USAGE_Y && sameReport) {
            layout.y = field;
            foundY = true;
        } else if (usage == USAGE_WHEEL && sameReport) {
            layout.wheel = field;
            layout.wheelPresent = true;
        }
    }
};

// The result has valid == false if the descriptor contains no mouse report.
constexpr HidMouseLayout parseHidMouseLayout(const uint8_t *desc, uint16_t len) {
    return HidMouseLayoutParser{}.parse(desc, len);
}
