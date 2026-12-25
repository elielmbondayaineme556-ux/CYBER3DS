#include "cxi_segment_mapping.h"
#include "cxi_process_image_loader.h"
#include "cpu_module.h"
#include "arm_interrupt_program_run.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Exercise the actual uncompressed image loader before mapping and execution.
class SyntheticCode final : public ByteSource {
public:
    std::uint64_t sizeBytes() const noexcept override { return 12U; }
    bool readAt(std::uint64_t offset, std::uint8_t* dst,
                std::size_t length) const noexcept override {
        constexpr std::array<std::uint8_t, 12> bytes{{0x02, 0x00, 0x81, 0xE0,
        0x02, 0x00, 0x80, 0xE0, 0x78, 0x56, 0x34, 0x12}};
        if (!dst || offset > bytes.size() || length > bytes.size() - offset)
            return false;
        for (std::size_t i = 0; i < length; ++i)
            dst[i] = bytes[static_cast<std::size_t>(offset) + i];
        return true;
    }
};

static void testLoadedImageExecution() {
    SyntheticCode source;
    BoundedReader code(source, 0U, 12U);
    CxiProcessImagePlan plan{};
    plan.segments[0] = {0x1000U, 1U, 8U, 4096U};
    plan.segments[2] = {0x3000U, 1U, 4U, 4096U};
    plan.stackSizeBytes = 4096U;
    plan.bssSizeBytes = 4U;
    plan.totalReservedBytes = 12292U;
    std::array<std::uint8_t, 12> scratch{};
    std::array<std::uint8_t, 16> image{};
    CxiLoadedProcessImage loaded{};
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
        image.data(), image.size(), loaded) == CxiImageLoadStatus::kLoaded);
    std::array<std::uint8_t, 4096> text{}, data{};
    for (std::size_t i = 0; i < loaded.segments[0].byteSize; ++i)
        text[i] = image[loaded.segments[0].imageOffsetBytes + i];
    for (std::size_t i = 0; i < loaded.segments[2].byteSize; ++i)
        data[i] = image[loaded.segments[2].imageOffsetBytes + i];
    // Copy the staged BSS to its guest-relative location, rather than
    // assuming the host image is laid out like the guest address space.
    assert(loaded.bssVirtualAddress >= plan.segments[2].virtualAddress);
    const std::size_t bssOffset =
        loaded.bssVirtualAddress - plan.segments[2].virtualAddress;
    assert(bssOffset <= data.size() && loaded.bssBytes <= data.size() - bssOffset);
    assert(loaded.bssOffsetBytes <= image.size() &&
           loaded.bssBytes <= image.size() - loaded.bssOffsetBytes);
    for (std::size_t i = 0; i < loaded.bssBytes; ++i)
        data[bssOffset + i] = image[loaded.bssOffsetBytes + i];
    std::array<CxiSegmentBacking, 3> backing{{{text.data(), text.size()},
        {nullptr, 0U}, {data.data(), data.size()}}};
    ArmMemoryBus bus(nullptr, 0);
    assert(mapCxiSegments(plan, backing, bus));
    std::uint32_t value = 0U;
    assert(bus.read32(0x3000U, value) && value == 0x12345678U);
    assert(bus.read32(0x3004U, value) && value == 0U);
    assert(bus.write32(0x3004U, 0xAABBCCDDU));
    assert(bus.read32(0x3004U, value) && value == 0xAABBCCDDU);
    assert(!bus.write32(0x1000U, 0U));
    // Verify that an unmapped gap and the zero-filled tail remain distinct
    // from writable initialized data after executing the loaded image.
    assert(!bus.read32(0x2000U, value));
    assert(bus.read32(0x3008U, value) && value == 0U);
    assert(bus.write32(0x3008U, 0xCAFEBABEU));
    assert(bus.read32(0x3008U, value) && value == 0xCAFEBABEU);
    assert(bus.read32(0x3000U, value) && value == 0x12345678U);
    CpuModule module;
    assert(module.initialize({CpuTarget::kArm11}));
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = plan.segments[0].virtualAddress;
    cpu.registers[1] = 20U;
    cpu.registers[2] = 3U;
    ArmExceptionContext context{};
    const ArmInterruptLines quiet{};
    const auto result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 23U && cpu.registers[15] == 0x1004U);
    const auto second = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(second.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(second.executedInstructions == 1U && second.takenExceptions == 0U);
    assert(cpu.registers[0] == 26U && cpu.registers[15] == 0x1008U);
    assert(bus.read32(0x3000U, value) && value == 0x12345678U);
    // Restart the loaded program with a two-instruction execution budget.
    ArmCpuState batch{};
    batch.cpsr = 0x1FU;
    batch.registers[15] = plan.segments[0].virtualAddress;
    batch.registers[1] = 20U;
    batch.registers[2] = 3U;
    ArmExceptionContext batchContext{};
    const std::array<ArmInterruptLines, 2> samples{};
    const auto batched = module.runInterruptAware(batch, bus, batchContext, samples.data(), 2U, 2U, 0U);
    assert(batched.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(batched.executedInstructions == 2U && batched.takenExceptions == 0U);
    assert(batch.registers[0] == cpu.registers[0]);
    assert(batch.registers[15] == cpu.registers[15]);
    // The loaded code ends here; do not treat page padding as a third instruction.
    // Verify that the same CPU state can be resumed after a bounded run.
    assert(cpu.registers[1] == 20U && cpu.registers[2] == 3U);
    assert(bus.read32(0x3004U, value) && value == 0xAABBCCDDU);
}

int main() {
    testLoadedImageExecution();
    std::array<std::uint8_t, 4096> text{}, ro{}, data{};
    // Synthetic ARM instruction: ADD R0,R1,R2 (little endian).
    text[0] = 0x02; text[1] = 0x00; text[2] = 0x81; text[3] = 0xE0;
    // ADD R0,R0,R2: execute a dependent instruction next.
    text[4] = 0x02; text[5] = 0x00; text[6] = 0x80; text[7] = 0xE0;
    // Third ADD uses the result of the preceding instruction.
    text[8] = 0x02; text[9] = 0x00; text[10] = 0x80; text[11] = 0xE0;
    CxiProcessImagePlan plan{};
    plan.segments[0] = {0x1000, 1, 4, 4096};
    plan.segments[1] = {0x3000, 1, 4, 4096};
    plan.segments[2] = {0x5000, 1, 4, 4096};
    std::array<CxiSegmentBacking, 3> backing{{{text.data(), text.size()},
        {ro.data(), ro.size()}, {data.data(), data.size()}}};
    ArmMemoryBus bus(nullptr, 0);
    assert(mapCxiSegments(plan, backing, bus));
    CpuModule module;
    assert(module.initialize({CpuTarget::kArm11}));
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 0x1000U;
    cpu.registers[1] = 20U;
    cpu.registers[2] = 3U;
    ArmExceptionContext context{};
    const ArmInterruptLines quiet{};
    auto result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 23U && cpu.registers[15] == 0x1004U);
    result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 26U && cpu.registers[15] == 0x1008U);
    result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 29U && cpu.registers[15] == 0x100CU);
    assert(!bus.write32(0x1000U, 0U));
    assert(!bus.write32(0x3000U, 0U));
    assert(bus.write32(0x5000U, 0x12345678U));
    std::uint32_t value = 0U;
    assert(bus.read32(0x5000U, value) && value == 0x12345678U);
}
