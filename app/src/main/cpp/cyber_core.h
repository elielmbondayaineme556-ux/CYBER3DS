#pragma once

namespace cyber3ds {

struct CoreStatus {
    bool initialized;
    const char* version;
    const char* message;
};

// Lightweight, allocation-free status query for the native core.
CoreStatus getCoreStatus() noexcept;
const char* getMemoryManagerStatus() noexcept;

}  // namespace cyber3ds
