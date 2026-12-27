#pragma once

#include "arm_cpu_state.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// Snapshot of the ARM11 SVC boundary for a future host-side dispatcher.
// Capturing a request does not implement the requested kernel service.
struct ArmSvcRequest {
    std::uint32_t immediate = 0U;
    std::array<std::uint32_t, 4> arguments{};
    std::uint32_t returnAddress = 0U;
};

enum class ArmSvcCaptureStatus : std::uint8_t {
    kOk = 0U,
    kNotInSupervisorMode = 1U,
    kInvalidReturnAddress = 2U
};

inline ArmSvcCaptureStatus captureArmSvcRequest(
        const ArmCpuState& cpu, std::uint32_t immediate,
        ArmSvcRequest& output) noexcept {
    if ((cpu.cpsr & kArmCpsrModeMask) !=
            static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor))
        return ArmSvcCaptureStatus::kNotInSupervisorMode;

    const std::uint32_t returnAddress = cpu.registers[14U];
    if (returnAddress == 0U || (returnAddress & 1U) != 0U)
        return ArmSvcCaptureStatus::kInvalidReturnAddress;

    ArmSvcRequest request{};
    request.immediate = immediate;
    for (std::size_t i = 0U; i < request.arguments.size(); ++i)
        request.arguments[i] = cpu.registers[i];
    request.returnAddress = returnAddress;
    output = request;
    return ArmSvcCaptureStatus::kOk;
}

} // namespace cyber3ds
