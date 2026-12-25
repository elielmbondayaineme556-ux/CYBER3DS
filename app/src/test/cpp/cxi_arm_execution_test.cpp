#include "cxi_segment_mapping.h"
#include "cpu_module.h"
#include "arm_interrupt_program_run.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 4096> text{}, ro{}, data{};
    // Synthetic ARM instruction: ADD R0,R1,R2 (little endian).
    text[0] = 0x02; text[1] = 0x00; text[2] = 0x81; text[3] = 0xE0;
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
    assert(!bus.write32(0x1000U, 0U));
    assert(!bus.write32(0x3000U, 0U));
    assert(bus.write32(0x5000U, 0x12345678U));
    std::uint32_t value = 0U;
    assert(bus.read32(0x5000U, value) && value == 0x12345678U);
}
