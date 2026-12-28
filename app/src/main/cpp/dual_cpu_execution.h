#pragma once

#include "cpu_module.h"
#include "ipc_interrupt_lines.h"
#include "dual_cpu_state.h"
#include "arm_interrupt_program_run.h"
#include "arm_memory_bus.h"

#include <array>

namespace cyber3ds {

struct DualCpuInterruptInputs {
    const ArmInterruptLines* arm9;
    std::uint32_t arm9Count;
    const ArmInterruptLines* arm11;
    std::uint32_t arm11Count;
    std::uint32_t arm9VectorBase;
    std::uint32_t arm11VectorBase;
    // Optional level-sensitive IPC source; caller owns its lifetime.
    const IpcInterruptLines* ipc{nullptr};
};

struct DualCpuExecutionResult {
    std::uint32_t slicesCompleted;
    std::uint32_t arm9Cycles;
    std::uint32_t arm11Cycles;
    bool stopped;
    CpuId lastCpu;
    ArmInterruptRunStatus lastStatus;
};

// Connects the abstract dual-CPU scheduler to the two bounded CPU modules.
// Each CPU keeps independent registers, exception banks and a bus view.
// Callers may back both views with shared RAM; hardware bus arbitration,
// address maps and cycle timing are not modeled. Slice ticks are scheduler
// quanta, not hardware-accurate 3DS cycles.
class DualCpuExecution final {
public:
    explicit DualCpuExecution(std::uint32_t quantum) noexcept
        : scheduler_(quantum) {}

    DualCpuExecutionResult run(
            DualCpuState& state, const CpuModule& arm9Module,
            const CpuModule& arm11Module, ArmMemoryBus& arm9Memory,
            ArmMemoryBus& arm11Memory, const DualCpuInterruptInputs& inputs,
            std::uint32_t maxSlices) noexcept {
        DualCpuExecutionResult result{0U, 0U, 0U, false, CpuId::Arm9,
                ArmInterruptRunStatus::kInvalidArguments};
        // Refuse mismatched or uninitialized CPU modules before the scheduler
        // consumes a slice. ARM9 and ARM11 have distinct execution profiles;
        // silently running one target through the other module is invalid.
        const auto arm9Status = arm9Module.status();
        const auto arm11Status = arm11Module.status();
        if (arm9Status.state != CpuModuleState::kReadyForBoundedExecution ||
            arm9Status.target != CpuTarget::kArm9 ||
            arm11Status.state != CpuModuleState::kReadyForBoundedExecution ||
            arm11Status.target != CpuTarget::kArm11) {
            result.stopped = true;
            return result;
        }
        std::uint32_t arm9SampleOffset = 0U;
        std::uint32_t arm11SampleOffset = 0U;
        for (std::uint32_t i = 0U; i < maxSlices; ++i) {
            CpuSlice slice = scheduler_.next();
            if (pendingTicks_ != 0U) {
                // Resume only the uncompleted tail of a previously interrupted
                // scheduler slice; do not replay cycles already committed.
                slice.cpu = pendingCpu_;
                slice.ticks = pendingTicks_;
            }
            result.lastCpu = slice.cpu;
            const bool isArm9 = slice.cpu == CpuId::Arm9;
            const auto* samples = isArm9 ? inputs.arm9 : inputs.arm11;
            const auto count = isArm9 ? inputs.arm9Count : inputs.arm11Count;
            auto& sampleOffset = isArm9 ? arm9SampleOffset : arm11SampleOffset;
            if (samples == nullptr || sampleOffset > count ||
                count - sampleOffset < slice.ticks ||
                slice.ticks == 0U || slice.ticks > kArmMaximumInterruptRunCycles) {
                // No cycle in this invocation has run, so retry this same
                // remaining slice when the caller supplies enough samples.
                scheduler_.retry(slice.cpu);
                result.stopped = true;
                return result;
            }
            // Sample one boundary at a time so a latched request can be
            // consumed immediately when that exact interrupt is accepted.
            // This avoids replaying an already-accepted pending IRQ/FIQ on
            // every later boundary in the same scheduler quantum.
            for (std::uint32_t cycle = 0U; cycle < slice.ticks; ++cycle) {
                ArmInterruptLines merged = samples[sampleOffset + cycle];
                const auto& pending = state.pending(slice.cpu);
                merged.irq = merged.irq || pending.irq || pending.interCpuIrq ||
                        (inputs.ipc && inputs.ipc->asserted(slice.cpu));
                merged.fiq = merged.fiq || pending.fiq;
                const auto& cpu = state.cpu(slice.cpu);
                const bool takeFiq = merged.fiq && !(cpu.cpsr & 0x40U);
                const bool takeIrq = !takeFiq && merged.irq &&
                        !(cpu.cpsr & 0x80U);
                const auto runResult = (isArm9 ? arm9Module : arm11Module)
                        .runInterruptAware(
                                state.cpu(slice.cpu),
                                isArm9 ? arm9Memory : arm11Memory,
                                state.exceptions(slice.cpu), &merged, 1U, 1U,
                                isArm9 ? inputs.arm9VectorBase : inputs.arm11VectorBase);
                result.lastStatus = runResult.status;
                if (runResult.status != ArmInterruptRunStatus::kCycleLimitReached ||
                    runResult.completedCycles != 1U) {
                    // Keep the unfinished tail at the head of the schedule.
                    // Earlier cycles are committed and must not be replayed.
                    pendingCpu_ = slice.cpu;
                    pendingTicks_ = slice.ticks - cycle;
                    scheduler_.retry(slice.cpu);
                    result.stopped = true;
                    return result;
                }
                if (runResult.lastStepStatus == ArmInterruptStepStatus::kInterruptTaken) {
                    auto& latched = state.pending(slice.cpu);
                    if (takeFiq && latched.fiq) latched.fiq = false;
                    else if (takeIrq && latched.irq) latched.irq = false;
                }
                ++sampleOffset;
                if (isArm9) ++result.arm9Cycles;
                else ++result.arm11Cycles;
            }
            ++result.slicesCompleted;
            pendingTicks_ = 0U;
        }
        return result;
    }

    void reset() noexcept {
        scheduler_.reset();
        pendingTicks_ = 0U;
        pendingCpu_ = CpuId::Arm9;
    }

private:
    DualCpuScheduler scheduler_;
    CpuId pendingCpu_{CpuId::Arm9};
    std::uint32_t pendingTicks_{0U};
};

} // namespace cyber3ds
