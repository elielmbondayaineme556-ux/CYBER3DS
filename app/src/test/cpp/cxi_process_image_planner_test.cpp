#include "cxi_process_image_planner.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

using namespace cyber3ds;

static void putLe32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}

int main() {
    std::array<std::uint8_t, 0xA00U> bytes{};
    bytes[0x100] = 'N'; bytes[0x101] = 'C';
    bytes[0x102] = 'C'; bytes[0x103] = 'H';
    putLe32(bytes.data() + 0x104U, 5U);
    putLe32(bytes.data() + 0x180U, 0x400U);
    putLe32(bytes.data() + 0x1A0U, 3U);
    putLe32(bytes.data() + 0x1A4U, 2U);

    putLe32(bytes.data() + 0x210U, 0x00100000U);
    putLe32(bytes.data() + 0x214U, 1U);
    putLe32(bytes.data() + 0x218U, 4U);
    putLe32(bytes.data() + 0x21CU, 0x1000U);

    std::memcpy(bytes.data() + 0x600U, ".code", 5U);
    putLe32(bytes.data() + 0x608U, 0U);
    putLe32(bytes.data() + 0x60CU, 4U);
    bytes[0x800U] = 0x11U; bytes[0x801U] = 0x22U;
    bytes[0x802U] = 0x33U; bytes[0x803U] = 0x44U;

    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader partition(source, 0U, bytes.size());
    CxiExecutableViews executable{};
    assert(inspectReadableCxiExecutable(partition, executable) ==
           CxiExecutableStatus::kValid);

    CxiProcessImagePlan plan{};
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kValid);
    assert(plan.segments[0].virtualAddress == 0x00100000U);
    assert(plan.segments[0].reservedBytes == 0x1000U);
    assert(plan.stackSizeBytes == 0x1000U);
    assert(plan.totalReservedBytes == 0x2000U);
    const auto preservedTotal = plan.totalReservedBytes;

    // Reject overlapping segments without publishing a partial plan.
    putLe32(bytes.data() + 0x230U, 0x00100000U);
    putLe32(bytes.data() + 0x234U, 1U);
    putLe32(bytes.data() + 0x238U, 4U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kOverlappingSegments);
    assert(plan.totalReservedBytes == preservedTotal);
    putLe32(bytes.data() + 0x230U, 0U);
    putLe32(bytes.data() + 0x234U, 0U);
    putLe32(bytes.data() + 0x238U, 0U);

    // Reject a code size that does not match the declared segment sizes.
    putLe32(bytes.data() + 0x218U, 8U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kCodeSizeMismatch);
    assert(plan.totalReservedBytes == preservedTotal);
    putLe32(bytes.data() + 0x218U, 4U);

    // Reject invalid stack metadata.
    putLe32(bytes.data() + 0x21CU, 0U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kInvalidStack);
    assert(plan.totalReservedBytes == preservedTotal);
    putLe32(bytes.data() + 0x21CU, 0x1000U);

    // A segment may end exactly at the exclusive 2^32 boundary.
    putLe32(bytes.data() + 0x210U, 0xFFFFF000U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kValid);
    assert(plan.segments[0].virtualAddress == 0xFFFFF000U);
    assert(plan.segments[0].reservedBytes == 0x1000U);
    assert(plan.totalReservedBytes == preservedTotal);
    // But extending that segment beyond the address space remains invalid.
    putLe32(bytes.data() + 0x214U, 2U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kInvalidSegment);
    assert(plan.totalReservedBytes == preservedTotal);
    putLe32(bytes.data() + 0x210U, 0x00100000U);
    putLe32(bytes.data() + 0x214U, 1U);

    // BSS must fit after initialized data in its reserved pages.
    putLe32(bytes.data() + 0x23CU, 1U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kInvalidSegment); // no data segment
    assert(plan.totalReservedBytes == preservedTotal);
    putLe32(bytes.data() + 0x218U, 0U);
    putLe32(bytes.data() + 0x214U, 0U);
    putLe32(bytes.data() + 0x210U, 0U);
    putLe32(bytes.data() + 0x230U, 0x00300000U);
    putLe32(bytes.data() + 0x234U, 1U);
    putLe32(bytes.data() + 0x238U, 4U);
    putLe32(bytes.data() + 0x23CU, 4092U);
    assert(planReadableCxiProcess(executable, plan) == CxiProcessPlanStatus::kValid);
    const auto validTotal = plan.totalReservedBytes;
    assert(validTotal == 0x2000U); // data page plus stack; BSS is inside the page
    putLe32(bytes.data() + 0x23CU, 4093U);
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kInvalidSegment);
    assert(plan.totalReservedBytes == validTotal);
    putLe32(bytes.data() + 0x23CU, 0U);
    putLe32(bytes.data() + 0x230U, 0U);
    putLe32(bytes.data() + 0x234U, 0U);
    putLe32(bytes.data() + 0x238U, 0U);
    putLe32(bytes.data() + 0x210U, 0x00100000U);
    putLe32(bytes.data() + 0x214U, 1U);
    putLe32(bytes.data() + 0x218U, 4U);
    assert(planReadableCxiProcess(executable, plan) == CxiProcessPlanStatus::kValid);
    // Compressed .code is explicitly rejected until a decoder is integrated.
    bytes[0x20DU] = 1U;
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kCodeSizeMismatch);
    assert(plan.totalReservedBytes == preservedTotal);

    // Decode all three SCI code-set records at their documented offsets.
    // The .code payload size must equal text + rodata + data byte sizes.
    bytes[0x20DU] = 0U;
    putLe32(bytes.data() + 0x60CU, 0x10CU);
    // Rebuild the bounded executable views after changing the .code file size.
    assert(inspectReadableCxiExecutable(partition, executable) ==
           CxiExecutableStatus::kValid);
    putLe32(bytes.data() + 0x220U, 0x00200000U);
    putLe32(bytes.data() + 0x224U, 1U);
    putLe32(bytes.data() + 0x228U, 8U);
    putLe32(bytes.data() + 0x230U, 0x00300000U);
    putLe32(bytes.data() + 0x234U, 1U);
    putLe32(bytes.data() + 0x238U, 0x100U);
    putLe32(bytes.data() + 0x23CU, 0x200U);
    assert(planReadableCxiProcess(executable, plan) == CxiProcessPlanStatus::kValid);
    assert(plan.segments[0].virtualAddress == 0x00100000U);
    assert(plan.segments[0].byteSize == 4U);
    assert(plan.segments[1].virtualAddress == 0x00200000U);
    assert(plan.segments[1].byteSize == 8U);
    assert(plan.segments[2].virtualAddress == 0x00300000U);
    assert(plan.segments[2].byteSize == 0x100U);
    assert(plan.stackSizeBytes == 0x1000U);
    assert(plan.bssSizeBytes == 0x200U);
    assert(plan.expandedCodeBytes == 0x10CU);
    assert(plan.totalReservedBytes == 0x4000U);

    // A valid compressed .code stream must pass planning when its footer's
    // expansion size matches the combined text/rodata/data byte sizes.
    std::array<std::uint8_t, 22U> compressed{};
    compressed[13] = 0x1FU;
    compressed[12] = 'A'; compressed[11] = 'A'; compressed[10] = 'A';
    for (std::size_t p : {8U, 6U, 4U, 2U, 0U}) {
        compressed[p] = 0U;
        compressed[p + 1U] = 0xF0U;
    }
    putLe32(compressed.data() + 14U, 0x08000016U);
    putLe32(compressed.data() + 18U, 71U);
    std::memcpy(bytes.data() + 0x800U, compressed.data(), compressed.size());
    putLe32(bytes.data() + 0x60CU, static_cast<std::uint32_t>(compressed.size()));
    bytes[0x20DU] = 1U;
    putLe32(bytes.data() + 0x210U, 0x00100000U);
    putLe32(bytes.data() + 0x214U, 1U);
    putLe32(bytes.data() + 0x218U, 93U);
    putLe32(bytes.data() + 0x220U, 0U);
    putLe32(bytes.data() + 0x224U, 0U);
    putLe32(bytes.data() + 0x228U, 0U);
    putLe32(bytes.data() + 0x230U, 0U);
    putLe32(bytes.data() + 0x234U, 0U);
    putLe32(bytes.data() + 0x238U, 0U);
    putLe32(bytes.data() + 0x21CU, 0x1000U);
    putLe32(bytes.data() + 0x23CU, 0U);
    assert(inspectReadableCxiExecutable(partition, executable) ==
           CxiExecutableStatus::kValid);
    assert(planReadableCxiProcess(executable, plan) == CxiProcessPlanStatus::kValid);
    assert(plan.compressedCode);
    assert(plan.expandedCodeBytes == 93U);
    assert(plan.segments[0].byteSize == 93U);
    assert(plan.totalReservedBytes == 0x2000U);
    return 0;
}
