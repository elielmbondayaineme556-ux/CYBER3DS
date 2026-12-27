#include "cxi_guest_process_descriptor.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

static CxiProcessImagePlan validPlan() {
    CxiProcessImagePlan plan{};
    plan.segments[0] = CxiCodeSegment{0x00100000U, 1U, 0x180U, 0x1000U};
    plan.stackSizeBytes = 0x1000U;
    plan.expandedCodeBytes = 0x180U;
    plan.totalReservedBytes = 0x2000U;
    return plan;
}

int main() {
    CxiProcessImagePlan plan = validPlan();
    CxiGuestProcessDescriptor descriptor{};
    descriptor.entryPoint = 0xDEADBEEFU;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kReady);
    assert(descriptor.entryPoint == 0x00100000U);
    assert(descriptor.textBytes == 0x180U);
    assert(descriptor.stackBytes == 0x1000U);
    assert(descriptor.reservedBytes == 0x2000U);

    // BSS must fit in the unused reservation of the initialized data segment.
    plan = validPlan();
    plan.segments[2] = CxiCodeSegment{0x00300000U, 1U, 0x100U, 0x1000U};
    plan.expandedCodeBytes = 0x280U;
    plan.bssSizeBytes = 0x200U;
    plan.totalReservedBytes = 0x3000U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kReady);
    assert(descriptor.bssBytes == 0x200U);
    // BSS is inside the data segment's reserved page, not an extra allocation.
    assert(descriptor.reservedBytes == 0x3000U);

    plan.bssSizeBytes = 0xF01U;
    plan.totalReservedBytes = 0x4001U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidPlan);
    assert(descriptor.bssBytes == 0x200U);

    const auto preservedEntry = descriptor.entryPoint;
    plan = validPlan();
    plan.segments[0].byteSize = 0U;
    plan.segments[0].pageCount = 0U;
    plan.segments[0].reservedBytes = 0U;
    plan.expandedCodeBytes = 0U;
    plan.totalReservedBytes = 0x1000U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kMissingText);
    assert(descriptor.entryPoint == preservedEntry);

    plan = validPlan();
    plan.segments[0].virtualAddress = 0x00100002U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidEntryPoint);
    assert(descriptor.entryPoint == preservedEntry);

    plan = validPlan();
    plan.stackSizeBytes = 0U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidStack);
    assert(descriptor.entryPoint == preservedEntry);

    plan = validPlan();
    plan.segments[1] = CxiCodeSegment{0x00100000U, 1U, 0x20U, 0x1000U};
    plan.expandedCodeBytes = 0x1A0U;
    plan.totalReservedBytes = 0x3000U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidPlan);
    assert(descriptor.entryPoint == preservedEntry);

    plan = validPlan();
    plan.totalReservedBytes = 0x3000U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidPlan);
    assert(descriptor.entryPoint == preservedEntry);

    plan = validPlan();
    plan.segments[0].virtualAddress = 0xFFFFF000U;
    plan.segments[0].pageCount = 2U;
    plan.segments[0].reservedBytes = 0x2000U;
    assert(makeCxiGuestProcessDescriptor(plan, descriptor) ==
           CxiGuestProcessDescriptorStatus::kInvalidPlan);
    assert(descriptor.entryPoint == preservedEntry);
    return 0;
}
