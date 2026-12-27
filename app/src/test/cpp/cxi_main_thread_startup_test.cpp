#include "cxi_main_thread_startup.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    CxiGuestProcessDescriptor process{};
    process.stackBytes = 0x4000U;

    CxiMainThreadStartupInfo info{};
    info.priority = 7;
    info.stackSizeBytes = 99U;

    assert(makeCxiMainThreadStartupInfo(process, 0x30, info) ==
           CxiMainThreadStartupStatus::kReady);
    assert(info.priority == 0x30);
    assert(info.stackSizeBytes == 0x4000U);
    assert(info.argc == 0);
    assert(info.argv == nullptr);
    assert(info.envp == nullptr);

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
