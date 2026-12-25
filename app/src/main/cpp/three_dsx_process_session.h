#pragma once
#include "three_dsx_session.h"

namespace cyber3ds {
// 3DS SVC 0x03 (ExitProcess). Only the process-stop boundary is modeled;
// kernel resource cleanup and other SVCs are not implemented here.
constexpr std::uint32_t kThreeDsExitProcessSvc = 0x03U;
enum class ThreeDsProcessStatus { kExited, kUnhandledSvc, kSessionStopped };
struct ThreeDsProcessResult {
    ThreeDsProcessStatus status;
    ThreeDsxSessionResult session;
};

// Run a fresh homebrew image until its first SVC or the cycle limit.
// ExitProcess never returns to guest code. Other SVCs remain unhandled.
inline ThreeDsProcessResult runThreeDsxProcessUntilSvc(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, std::uint32_t entryOffset,
        ArmInstructionSetState instructionSet, ArmCpuState& cpu,
        ArmExceptionContext& exceptions, const ArmInterruptLines* samples,
        std::size_t sampleCount, std::uint32_t cycles, std::uint32_t vectorBase,
        const ThreeDsxStack* stack = nullptr) noexcept {
    const auto session = runThreeDsxSession(info, buffers, bases, entryOffset,
            instructionSet, cpu, exceptions, samples, sampleCount, cycles,
            vectorBase, stack, true);
    if (session.status != ThreeDsxSessionStatus::kSoftwareInterrupt)
        return {ThreeDsProcessStatus::kSessionStopped, session};
    if (session.execution.lastSoftwareInterruptImmediate == kThreeDsExitProcessSvc)
        return {ThreeDsProcessStatus::kExited, session};
    return {ThreeDsProcessStatus::kUnhandledSvc, session};
}
} // namespace cyber3ds
