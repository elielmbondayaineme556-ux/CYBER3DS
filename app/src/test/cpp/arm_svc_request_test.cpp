#include "arm_svc_request.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    ArmCpuState cpu{};
    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    cpu.registers[0] = 0x11U;
    cpu.registers[1] = 0x22U;
    cpu.registers[2] = 0x33U;
    cpu.registers[3] = 0x44U;
    cpu.registers[14] = 0x108U;

    ArmSvcRequest request{};
    request.immediate = 0xFFFFFFFFU;
    request.arguments[0] = 0xAAAAAAAAU;
    request.returnAddress = 0x200U;
    assert(captureArmSvcRequest(cpu, 0x42U, request) ==
           ArmSvcCaptureStatus::kOk);
    assert(request.immediate == 0x42U);
    assert(request.arguments[0] == 0x11U);
    assert(request.arguments[1] == 0x22U);
    assert(request.arguments[2] == 0x33U);
    assert(request.arguments[3] == 0x44U);
    assert(request.returnAddress == 0x108U);

    const ArmSvcRequest saved = request;
    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kUser);
    assert(captureArmSvcRequest(cpu, 1U, request) ==
           ArmSvcCaptureStatus::kNotInSupervisorMode);
    assert(request.immediate == saved.immediate);
    assert(request.arguments == saved.arguments);
    assert(request.returnAddress == saved.returnAddress);

    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    cpu.registers[14] = 0x109U;
    assert(captureArmSvcRequest(cpu, 1U, request) ==
           ArmSvcCaptureStatus::kInvalidReturnAddress);
    assert(request.immediate == saved.immediate);
    assert(request.arguments == saved.arguments);
    assert(request.returnAddress == saved.returnAddress);
    // Address zero is aligned and must not be rejected by policy alone.
    cpu.registers[14] = 0U;
    assert(captureArmSvcRequest(cpu, 2U, request) ==
           ArmSvcCaptureStatus::kOk);
    assert(request.returnAddress == 0U);
    return 0;
}
