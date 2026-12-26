#include "three_dsx_service_session.h"
#include <array>
#include <cassert>
#include <cstdint>

int main() {
    using namespace cyber3ds;
    const ThreeDsxSegmentBases bases{0x100000U, 0x101000U, 0x102000U};
    std::array<std::uint8_t, 4> code{};
    std::array<std::uint8_t, 1> data{{0U}};
    ThreeDsxInfo info{};
    info.codeSize = static_cast<std::uint32_t>(code.size());
    info.dataSize = static_cast<std::uint32_t>(data.size());
    ThreeDsxSegmentBuffers buffers{code.data(), code.size(), nullptr, 0U,
                                   data.data(), data.size()};
    std::array<ArmInterruptLines, 1> samples{};
    PrototypeServiceBridge<1U, 8U> bridge;
    GuestServiceAdapter<1U, 8U> adapter(bridge);

    // ExitProcess is recognized as a prototype stop boundary, not dispatched
    // as a guest service and not confused with a completed emulation.
    code = {{0x03U, 0x00U, 0x00U, 0xEFU}}; // A32 SVC #3
    ArmCpuState exitCpu{};
    ArmExceptionContext exitExceptions{};
    const auto exited = runPrototypeThreeDsxWithServices(
        info, buffers, bases, nullptr, 0U, ArmInstructionSetState::kA32,
        exitCpu, exitExceptions, samples.data(), samples.size(), 1U, 0U, adapter);
    assert(exited.status == PrototypeServiceRunStatus::kProcessExited);
    assert(exited.completedCycles == 1U);
    assert(exited.dispatchedServices == 0U);

    // Unknown SVC immediates are surfaced to the host, never silently treated
    // as the prototype service bridge.
    code = {{0x2BU, 0x00U, 0x00U, 0xEFU}}; // A32 SVC #0x2b
    ArmCpuState unknownCpu{};
    ArmExceptionContext unknownExceptions{};
    const auto unknown = runPrototypeThreeDsxWithServices(
        info, buffers, bases, nullptr, 0U, ArmInstructionSetState::kA32,
        unknownCpu, unknownExceptions, samples.data(), samples.size(), 1U, 0U, adapter);
    assert(unknown.status == PrototypeServiceRunStatus::kUnhandledSvc);
    assert(unknown.completedCycles == 1U);
    assert(unknown.dispatchedServices == 0U);
    return 0;
}
