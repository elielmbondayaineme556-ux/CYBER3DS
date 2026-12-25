#pragma once
#include "three_dsx_relocation.h"
#include "three_dsx_session.h"

namespace cyber3ds {
// Host-side prototype: prepare an image before starting a bounded ARM session.
// Segment buffers must remain alive throughout the session. On preparation
// failure the CPU is untouched, but segment buffers may have been modified.
struct ThreeDsxPreparedSessionResult {
    ThreeDsxPrepareResult preparation;
    bool sessionStarted;
    ThreeDsxSessionResult session;
};
inline ThreeDsxPreparedSessionResult prepareAndRunThreeDsxSession(
        const std::uint8_t* bytes, std::size_t length,
        const ThreeDsxSegmentBuffers& buffers, const ThreeDsxSegmentBases& bases,
        std::uint32_t entryOffset, ArmInstructionSetState instructionSet,
        ArmCpuState& cpu, ArmExceptionContext& exceptions,
        const ArmInterruptLines* samples, std::size_t sampleCount,
        std::uint32_t cycles, std::uint32_t vectorBase,
        const ThreeDsxStack* stack = nullptr, bool stopOnSoftwareInterrupt = false) noexcept {
    ThreeDsxInfo info{};
    const auto preparation = prepareThreeDsxImage(bytes, length, buffers, bases, info);
    ThreeDsxPreparedSessionResult result{preparation, false,
        {ThreeDsxSessionStatus::kExecutionStopped, {}}};
    if (preparation.status != ThreeDsxPrepareStatus::kReady) return result;
    result.session = runThreeDsxSession(info, buffers, bases, entryOffset,
        instructionSet, cpu, exceptions, samples, sampleCount, cycles, vectorBase, stack, stopOnSoftwareInterrupt);
    result.sessionStarted = result.session.status == ThreeDsxSessionStatus::kBudgetReached ||
        result.session.status == ThreeDsxSessionStatus::kSoftwareInterrupt ||
        result.session.execution.completedCycles != 0U;
    return result;
}
} // namespace cyber3ds
