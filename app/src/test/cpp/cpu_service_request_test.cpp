#include "cpu_service_request.h"
#include "cxi_arm_svc_service.h"
#include <cassert>
using namespace cyber3ds;
static bool handle(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    if (n != 2 || p[0] != 7 || p[1] != 9) return false;
    ++*static_cast<int*>(ctx);
    return true;
}
int main() {
    std::uint8_t ram[16] = {'s','v','c',0,7,9};
    ArmMemoryBus bus(ram, sizeof(ram));
    PrototypeServiceBridge<1, 8> bridge;
    int calls = 0;
    assert(bridge.registry().registerService("svc", handle, &calls) == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1, 8> adapter(bridge);
    ArmCpuState cpu{};
    cpu.registers[0] = 0; cpu.registers[1] = 4; cpu.registers[2] = 2;
    const auto before = cpu.registers;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 1 && cpu.registers == before);
    cpu.registers[1] = 15;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    cpu.registers[0] = 15;
    cpu.registers[1] = 4;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidName);
    cpu.registers[0] = 0;
    cpu.registers[2] = 9;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    // A valid but unregistered service must not invoke the handler.
    ram[0] = 'x'; ram[1] = 0;
    cpu.registers[0] = 0; cpu.registers[1] = 4; cpu.registers[2] = 2;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kUnknownService);
    assert(calls == 1);
    // Empty payloads do not require a readable payload address.
    ram[0] = 's'; ram[1] = 'v'; ram[2] = 'c'; ram[3] = 0;
    cpu.registers[1] = 0xffffffffU; cpu.registers[2] = 0;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kHandlerRejected);
    assert(calls == 1);
    // Reject address wraparound before reading the payload.
    cpu.registers[2] = 2;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    // Failed requests must leave the architectural CPU state untouched.
    const auto failedRegisters = cpu.registers;
    cpu.cpsr = 0x30U;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(cpu.registers == failedRegisters && cpu.cpsr == 0x30U);
    // A rejected request must not prevent a later valid dispatch.
    cpu.registers[1] = 4; cpu.registers[2] = 2;
    const auto validRegisters = cpu.registers;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 2 && cpu.registers == validRegisters && cpu.cpsr == 0x30U);
    // Invalid guest names must be rejected without dispatch or CPU mutation.
    ram[0] = ' ';
    // Use an empty payload so payload validation does not take precedence.
    cpu.registers[2] = 0;
    cpu.registers[1] = 0xffffffffU;
    const auto invalidRegisters = cpu.registers;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidName);
    assert(calls == 2 && cpu.registers == invalidRegisters && cpu.cpsr == 0x30U);

    // SVC-to-service handoff is gated by the yielded SVC event, process
    // readiness, the configured prototype immediate, and Supervisor mode.
    ram[0] = 's';
    cpu.registers[0] = 0; cpu.registers[1] = 4; cpu.registers[2] = 2;
    cpu.cpsr = 0x13U;
    CxiArmProcessContext process{};
    process.ready = true;
    process.cpu = cpu;
    CxiArmInterruptRunResult svcRun{};
    svcRun.contextStatus = CxiArmProcessContextStatus::kReady;
    svcRun.execution.status = ArmInterruptRunStatus::kSoftwareInterrupt;
    svcRun.execution.lastStepStatus = ArmInterruptStepStatus::kSoftwareInterruptTaken;
    svcRun.execution.lastSoftwareInterruptImmediate = 0x42U;
    const auto wrongImmediate = dispatchCxiArmSvcService(
        svcRun, process, bus, adapter, 0x43U);
    assert(wrongImmediate.status == CxiArmSvcServiceStatus::kUnexpectedImmediate);
    assert(calls == 2);
    const auto dispatched = dispatchCxiArmSvcService(
        svcRun, process, bus, adapter, 0x42U);
    assert(dispatched.status == CxiArmSvcServiceStatus::kServiceRequestDispatched);
    assert(dispatched.serviceStatus == ServiceDispatchStatus::kDispatched);
    assert(calls == 3);
    auto nonSvcRun = svcRun;
    nonSvcRun.execution.status = ArmInterruptRunStatus::kCycleLimitReached;
    assert(dispatchCxiArmSvcService(nonSvcRun, process, bus, adapter, 0x42U).status ==
           CxiArmSvcServiceStatus::kNotSoftwareInterrupt);
    auto unreadyProcess = process;
    unreadyProcess.ready = false;
    assert(dispatchCxiArmSvcService(svcRun, unreadyProcess, bus, adapter, 0x42U).status ==
           CxiArmSvcServiceStatus::kProcessNotReady);
    auto wrongModeProcess = process;
    wrongModeProcess.cpu.cpsr = 0x10U;
    assert(dispatchCxiArmSvcService(svcRun, wrongModeProcess, bus, adapter, 0x42U).status ==
           CxiArmSvcServiceStatus::kWrongProcessorMode);
    assert(calls == 3);

    // End-to-end A32 program: prepare the prototype R0/R1/R2 arguments,
    // execute a real SVC instruction, yield at the exception boundary,
    // then dispatch the registered guest service.
    std::uint8_t armProgram[24] = {
        0x10U, 0x00U, 0xA0U, 0xE3U, // MOV R0, #16 (service name)
        0x14U, 0x10U, 0xA0U, 0xE3U, // MOV R1, #20 (payload)
        0x02U, 0x20U, 0xA0U, 0xE3U, // MOV R2, #2 (payload length)
        0x42U, 0x00U, 0x00U, 0xEFU, // SVC #0x42
        's', 'v', 'c', 0U, 7U, 9U, 0U, 0U
    };
    ArmMemoryBus instructionBus(armProgram, sizeof(armProgram));
    ArmCpuState guestCpu{};
    guestCpu.cpsr = 0x10U; // User mode before SVC.
    ArmExceptionContext guestExceptions{};
    const ArmInterruptLines quietSamples[4]{};
    const auto actualSvc = runArmWithInterrupts(
        CpuTarget::kArm11, guestCpu, instructionBus, guestExceptions,
        quietSamples, 4U, 4U, 0x800000U, true);
    assert(actualSvc.status == ArmInterruptRunStatus::kSoftwareInterrupt);
    assert(actualSvc.completedCycles == 4U);
    assert(actualSvc.executedInstructions == 3U);
    assert(actualSvc.lastStepStatus == ArmInterruptStepStatus::kSoftwareInterruptTaken);
    assert(actualSvc.lastSoftwareInterruptImmediate == 0x42U);
    assert((guestCpu.cpsr & 0x1FU) == 0x13U);

    CxiArmProcessContext actualProcess{};
    actualProcess.ready = true;
    actualProcess.cpu = guestCpu;
    CxiArmInterruptRunResult actualRun{};
    actualRun.contextStatus = CxiArmProcessContextStatus::kReady;
    actualRun.execution = actualSvc;
    // An invalid saved processor mode must be rejected before the
    // host callback runs or the live guest context is changed.
    auto invalidReturnProcess = actualProcess;
    auto invalidReturnExceptions = guestExceptions;
    auto* invalidSvcBank = exceptionBank(invalidReturnExceptions.banks, 0x13U);
    assert(invalidSvcBank != nullptr);
    invalidSvcBank->spsr = 0x00U;
    const auto beforeInvalidReturnCpu = invalidReturnProcess.cpu;
    const auto invalidReturn = dispatchAndResumeCxiArmSvcService(
        actualRun, invalidReturnProcess, invalidReturnExceptions,
        instructionBus, adapter, 0x42U);
    assert(invalidReturn.status == CxiArmSvcServiceStatus::kServiceRequestRejected);
    assert(calls == 3);
    assert(invalidReturnProcess.cpu.registers == beforeInvalidReturnCpu.registers);
    assert(invalidReturnProcess.cpu.cpsr == beforeInvalidReturnCpu.cpsr);

    // Dispatch the service and resume the saved user context as one
    // guarded operation. The host callback runs exactly once.
    const auto actualDispatch = dispatchAndResumeCxiArmSvcService(
        actualRun, actualProcess, guestExceptions, instructionBus, adapter, 0x42U);
    assert(actualDispatch.status == CxiArmSvcServiceStatus::kServiceRequestDispatched);
    assert(actualDispatch.serviceStatus == ServiceDispatchStatus::kDispatched);
    assert(calls == 4);
    const auto* svcBank = exceptionBank(guestExceptions.banks, 0x13U);
    assert(svcBank && svcBank->spsr == 0x10U);
    assert(actualProcess.cpu.cpsr == 0x10U);
    assert(actualProcess.cpu.registers[15] == 16U);
    return 0;
}
