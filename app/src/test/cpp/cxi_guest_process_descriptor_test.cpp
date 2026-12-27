#include "cxi_guest_process_descriptor.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    CxiProcessImagePlan plan{};
    plan.segments[0] = CxiCodeSegment{0x00100000U, 1U, 0x180U, 0x1000U};
    plan.stackSizeBytes = 0x1000U;
    plan.expandedCodeBytes = 0x180U;
    plan.totalReservedBytes = 0x2000U;

    CxiGuestProcessDescriptor descriptor{};
    descriptor.entryPoint = 0xDEADBEEFU;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kReady);
    assert(descriptor.entryPoint == 0x00100000U);
    assert(descriptor.textBytes == 0x180U);
    assert(descriptor.stackBytes == 0x1000U);
    assert(descriptor.reservedBytes == 0x2000U);

    const auto preservedEntry = descriptor.entryPoint;
    plan.segments[0].byteSize = 0U;
    plan.segments[0].reservedBytes = 0U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kMissingText);
    assert(descriptor.entryPoint == preservedEntry);

    plan.segments[0] = CxiCodeSegment{0x00100002U, 1U, 4U, 0x1000U};
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidEntryPoint);
    assert(descriptor.entryPoint == preservedEntry);

    plan.segments[0] = CxiCodeSegment{0x00100000U, 1U, 4U, 0x1000U};
    plan.stackSizeBytes = 0U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidStack);
    assert(descriptor.entryPoint == preservedEntry);
    return 0;
}
