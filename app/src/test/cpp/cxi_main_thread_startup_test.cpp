#include "cxi_main_thread_startup.h"

#include <cassert>
#include <cstddef>
#include <cstdint>

using namespace cyber3ds;

int main() {
    static_assert(sizeof(CxiMainThreadStartupInfo) == 20U);
    static_assert(offsetof(CxiMainThreadStartupInfo, priority) == 0U);
    static_assert(offsetof(CxiMainThreadStartupInfo, stackSizeBytes) == 4U);
    static_assert(offsetof(CxiMainThreadStartupInfo, argc) == 8U);
    static_assert(offsetof(CxiMainThreadStartupInfo, argvAddress) == 12U);
    static_assert(offsetof(CxiMainThreadStartupInfo, envpAddress) == 16U);

    CxiGuestProcessDescriptor process{};
    process.stackBytes = 0x4000U;

    CxiMainThreadStartupInfo info{};
    info.priority = 7;
    info.stackSizeBytes = 99U;
    info.argvAddress = 0x12345678U;
    info.envpAddress = 0x87654321U;

    assert(makeCxiMainThreadStartupInfo(process, 0x30, info) ==
           CxiMainThreadStartupStatus::kReady);
    assert(info.priority == 0x30);
    assert(info.stackSizeBytes == 0x4000U);
    assert(info.argc == 0);
    assert(info.argvAddress == 0U);
    assert(info.envpAddress == 0U);

    assert(makeCxiMainThreadStartupInfo(process, 0x17, info) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(info.priority == 0x30);
    assert(info.stackSizeBytes == 0x4000U);

    assert(makeCxiMainThreadStartupInfo(process, 0x40, info) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(info.priority == 0x30);

    process.stackBytes = 0U;
    assert(makeCxiMainThreadStartupInfo(process, 0x30, info) ==
           CxiMainThreadStartupStatus::kInvalidStack);
    assert(info.stackSizeBytes == 0x4000U);
    return 0;
}
