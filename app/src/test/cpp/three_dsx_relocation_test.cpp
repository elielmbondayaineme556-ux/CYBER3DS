#include "three_dsx_prepared_session.h"
#include "three_dsx_service_session.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace cyber3ds;

static void put16(std::vector<std::uint8_t>& b, std::size_t p, std::uint16_t v) {
    b[p] = static_cast<std::uint8_t>(v);
    b[p + 1U] = static_cast<std::uint8_t>(v >> 8U);
}
static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    b[p] = static_cast<std::uint8_t>(v);
    b[p + 1U] = static_cast<std::uint8_t>(v >> 8U);
    b[p + 2U] = static_cast<std::uint8_t>(v >> 16U);
    b[p + 3U] = static_cast<std::uint8_t>(v >> 24U);
}
static std::vector<std::uint8_t> makeFile() {
    // Header + 3 relocation headers + code(8) + rodata(4) + data(4)
    // + code absolute table(1 entry) + code relative table(1 entry).
    std::vector<std::uint8_t> b(32U + 24U + 16U + 8U, 0U);
    b[0] = '3'; b[1] = 'D'; b[2] = 'S'; b[3] = 'X';
    put16(b, 4U, 32U); put16(b, 6U, 8U);
    put32(b, 16U, 8U); put32(b, 20U, 4U); put32(b, 24U, 4U);
    // Code segment begins at 56. Absolute target is rodata; relative target is data.
    put32(b, 56U, 0x00001000U);
    put32(b, 60U, 0x10002000U);
    // Code relocation header: one absolute and one relative entry.
    put32(b, 32U, 1U);
    put32(b, 36U, 1U);
    // Each table entry: skip 0 words, patch 1 word.
    put16(b, 72U, 0U); put16(b, 74U, 1U);
    put16(b, 76U, 1U); put16(b, 78U, 1U);
    return b;
}

static bool recordService(const std::uint8_t* payload, std::size_t size, void* context) noexcept {
    if (size != 1U) return false;
    *static_cast<unsigned*>(context) += payload[0];
    return true;
}

int main() {
    auto file = makeFile();
    std::array<std::uint8_t, 8> code{};
    std::array<std::uint8_t, 4> rodata{};
    std::array<std::uint8_t, 4> data{};
    ThreeDsxSegmentBuffers buffers{
        code.data(), code.size(), rodata.data(), rodata.size(), data.data(), data.size()
    };
    assert(loadThreeDsxSegments(file.data(), file.size(), buffers) == ThreeDsxLoadStatus::kLoaded);

    const ThreeDsxSegmentBases bases{0x00100000U, 0x00101000U, 0x00102000U};
    assert(applyThreeDsxRelocations(file.data(), file.size(), buffers, bases) ==
           ThreeDsxRelocationStatus::kApplied);
    assert(readLe32(code.data()) == 0x00101000U);
    // Relative target data address - address of the second code word.
    assert(readLe32(code.data() + 4U) == 0x00001FFCU);

    // A pointer into the zero-initialized BSS is a valid relocation target.
    auto bssFile = makeFile();
    put32(bssFile, 24U, 12U); // four initialized bytes plus eight BSS bytes
    put32(bssFile, 28U, 8U);
    put32(bssFile, 56U, 0x00002004U);
    std::array<std::uint8_t, 12> bssData{};
    ThreeDsxSegmentBuffers bssBuffers{
        code.data(), code.size(), rodata.data(), rodata.size(),
        bssData.data(), bssData.size()
    };
    assert(loadThreeDsxSegments(bssFile.data(), bssFile.size(), bssBuffers) == ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(bssFile.data(), bssFile.size(), bssBuffers, bases) ==
           ThreeDsxRelocationStatus::kApplied);
    assert(readLe32(code.data()) == bases.data + 4U);

    // A one-past-end pointer to the complete data+BSS image is valid.
    put32(bssFile, 56U, 0x0000200CU);
    assert(loadThreeDsxSegments(bssFile.data(), bssFile.size(), bssBuffers) == ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(bssFile.data(), bssFile.size(), bssBuffers, bases) ==
           ThreeDsxRelocationStatus::kApplied);
    assert(readLe32(code.data()) == bases.data + 12U);

    auto badPatch = makeFile();
    put16(badPatch, 72U, 2U); // skip two words, patch one: outside 8-byte code segment
    std::array<std::uint8_t, 8> untouched{};
    untouched.fill(0xA5U);
    ThreeDsxSegmentBuffers badBuffers{
        untouched.data(), untouched.size(), rodata.data(), rodata.size(), data.data(), data.size()
    };
    assert(loadThreeDsxSegments(badPatch.data(), badPatch.size(), badBuffers) ==
           ThreeDsxLoadStatus::kLoaded);
    const auto before = untouched;
    assert(applyThreeDsxRelocations(badPatch.data(), badPatch.size(), badBuffers, bases) ==
           ThreeDsxRelocationStatus::kInvalidRelocationTable);
    assert(untouched == before);

    auto badSubtype = makeFile();
    put32(badSubtype, 56U, 0x20001000U);
    std::array<std::uint8_t, 8> badCode{};
    ThreeDsxSegmentBuffers subtypeBuffers{
        badCode.data(), badCode.size(), rodata.data(), rodata.size(), data.data(), data.size()
    };
    assert(loadThreeDsxSegments(badSubtype.data(), badSubtype.size(), subtypeBuffers) ==
           ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(badSubtype.data(), badSubtype.size(), subtypeBuffers, bases) ==
           ThreeDsxRelocationStatus::kInvalidRelocationType);
    assert(readLe32(badCode.data()) == 0x20001000U);

    const ThreeDsxSegmentBases unaligned{0x00100001U, 0x00101000U, 0x00102000U};
    assert(applyThreeDsxRelocations(file.data(), file.size(), buffers, unaligned) ==
           ThreeDsxRelocationStatus::kInvalidSegmentBases);
    // The combined preparation path publishes metadata only on success.
    ThreeDsxInfo prepared{};
    auto good = prepareThreeDsxImage(file.data(), file.size(), buffers, bases, prepared);
    assert(good.status == ThreeDsxPrepareStatus::kReady);
    assert(prepared.codeSize == 8U && readLe32(code.data()) == 0x00101000U);
    prepared.codeSize = 123U;
    auto failed = prepareThreeDsxImage(badPatch.data(), badPatch.size(), badBuffers, bases, prepared);
    assert(failed.status == ThreeDsxPrepareStatus::kRelocationFailed && prepared.codeSize == 123U);
    auto invalid = prepareThreeDsxImage(nullptr, 0U, buffers, bases, prepared);
    assert(invalid.status == ThreeDsxPrepareStatus::kLoadFailed && prepared.codeSize == 123U);
    // A synthetic image with two ARM instructions, no relocations.
    auto executable = makeFile();
    put32(executable, 32U, 0U);
    put32(executable, 36U, 0U);
    put32(executable, 56U, 0xE3A0002AU); // MOV R0,#42
    put32(executable, 60U, 0xE2800001U); // ADD R0,R0,#1
    ArmCpuState cpu{};
    ArmExceptionContext exceptions{};
    ArmInterruptLines quiet[2]{};
    auto run = prepareAndRunThreeDsxSession(executable.data(), executable.size(),
        buffers, bases, 0U, ArmInstructionSetState::kA32, cpu, exceptions,
        quiet, 2U, 2U, 0U);
    assert(run.preparation.status == ThreeDsxPrepareStatus::kReady);
    assert(run.session.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(run.session.execution.executedInstructions == 2U);
    assert(run.session.execution.takenExceptions == 0U);
    assert(cpu.registers[0] == 43U);
    const auto saved = cpu;
    auto rejected = prepareAndRunThreeDsxSession(nullptr, 0U, buffers, bases,
        0U, ArmInstructionSetState::kA32, cpu, exceptions, quiet, 2U, 2U, 0U);
    assert(rejected.preparation.status == ThreeDsxPrepareStatus::kLoadFailed);
    assert(!rejected.sessionStarted && cpu.registers[0] == saved.registers[0]);
    // A prepared session can yield on SVC for host inspection.
    auto svcImage = executable;
    put32(svcImage, 56U, 0xEF00002AU); // SVC #0x2A
    assert(prepareThreeDsxImage(svcImage.data(), svcImage.size(), buffers, bases, prepared).status == ThreeDsxPrepareStatus::kReady);
    auto yielded = prepareAndRunThreeDsxSession(svcImage.data(), svcImage.size(),
        buffers, bases, 0U, ArmInstructionSetState::kA32, cpu, exceptions,
        quiet, 2U, 2U, 0U, nullptr, true);
    assert(yielded.preparation.status == ThreeDsxPrepareStatus::kReady);
    assert(yielded.sessionStarted);
    assert(yielded.session.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
    assert(yielded.session.execution.lastSoftwareInterruptImmediate == 0x2AU);
    // Synthetic service dispatch and resumption after a prepared SVC.
    PrototypeServiceBridge<1U, 4U> bridge;
    unsigned calls = 0U;
    assert(bridge.registry().registerService("x", recordService, &calls) ==
           ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1U, 4U> adapter(bridge);
    data[0] = 'x'; data[1] = 0; data[2] = 7;
    cpu.registers[0] = bases.data;
    cpu.registers[1] = bases.data + 2U;
    cpu.registers[2] = 1U;
    // Invalid guest memory must not dispatch or leave the exception state.
    const auto beforeRejected = cpu;
    cpu.registers[0] = 0xFFFFFFFFU;
    assert(handlePrototypeThreeDsxInterrupt(yielded.session, prepared, buffers, bases,
           nullptr, cpu, exceptions, adapter) == ServiceDispatchStatus::kInvalidName);
    assert(calls == 0U && cpu.cpsr == beforeRejected.cpsr);
    assert(cpu.registers[15] == beforeRejected.registers[15]);
    cpu = beforeRejected;
    assert(handlePrototypeThreeDsxInterrupt(yielded.session, prepared, buffers, bases,
           nullptr, cpu, exceptions, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 7U);
    assert((cpu.cpsr & 0x1FU) == 0x1FU);
    auto resumed = resumePrototypeThreeDsxWithServices(prepared, buffers, bases, nullptr,
        cpu, exceptions, quiet, 2U, 1U, 0U, adapter);
    assert(resumed.status == PrototypeServiceRunStatus::kBudgetReached);
    assert(resumed.completedCycles == 1U && calls == 7U);
    // A second SVC is dispatched by the bounded resume loop itself.
    put32(svcImage, 60U, 0xEF00002AU);
    auto twice = prepareAndRunThreeDsxSession(svcImage.data(), svcImage.size(),
        buffers, bases, 0U, ArmInstructionSetState::kA32, cpu, exceptions,
        quiet, 2U, 2U, 0U, nullptr, true);
    assert(twice.session.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
    data[0] = 'x'; data[1] = 0; data[2] = 3;
    cpu.registers[0] = bases.data;
    cpu.registers[1] = bases.data + 2U;
    cpu.registers[2] = 1U;
    assert(handlePrototypeThreeDsxInterrupt(twice.session, prepared, buffers, bases,
           nullptr, cpu, exceptions, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 10U);
    auto loop = resumePrototypeThreeDsxWithServices(prepared, buffers, bases, nullptr,
        cpu, exceptions, quiet, 2U, 1U, 0U, adapter);
    assert(loop.status == PrototypeServiceRunStatus::kBudgetReached);
    assert(loop.completedCycles == 1U && loop.dispatchedServices == 1U && calls == 13U);
    assert(loop.executedInstructions == 0U && loop.takenExceptions == 1U);
    // An invalid request must not invoke the handler.
    auto invalidRun = resumePrototypeThreeDsxWithServices(prepared, buffers, bases, nullptr,
        cpu, exceptions, quiet, 1U, 2U, 0U, adapter);
    assert(invalidRun.status == PrototypeServiceRunStatus::kInvalidArguments);
    assert(invalidRun.completedCycles == 0U && calls == 13U);
    assert(invalidRun.executedInstructions == 0U && invalidRun.takenExceptions == 0U);
    // An unrecognized SVC must stop the loop without invoking a handler.
    put32(svcImage, 56U, 0xEF00002AU);
    put32(svcImage, 60U, 0xEF00002BU);
    auto unknownSvc = prepareAndRunThreeDsxSession(svcImage.data(), svcImage.size(),
        buffers, bases, 0U, ArmInstructionSetState::kA32, cpu, exceptions,
        quiet, 2U, 1U, 0U, nullptr, true);
    assert(unknownSvc.session.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
    // Re-prepare reloads the data segment, so restore the synthetic service
    // name and payload after the session has been prepared.
    data[0] = 'x'; data[1] = 0; data[2] = 3;
    cpu.registers[0] = bases.data;
    cpu.registers[1] = bases.data + 2U;
    cpu.registers[2] = 1U;
    assert(handlePrototypeThreeDsxInterrupt(unknownSvc.session, prepared, buffers, bases,
           nullptr, cpu, exceptions, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 16U);
    auto stopped = resumePrototypeThreeDsxWithServices(prepared, buffers, bases, nullptr,
        cpu, exceptions, quiet, 2U, 1U, 0U, adapter);
    assert(stopped.status == PrototypeServiceRunStatus::kUnhandledSvc);
    assert(stopped.completedCycles == 1U && stopped.dispatchedServices == 0U);
    assert(stopped.executedInstructions == 0U && stopped.takenExceptions == 1U);
    assert(stopped.lastSession.execution.lastSoftwareInterruptImmediate == 0x2BU);
    assert(calls == 16U && (cpu.cpsr & 0x1FU) == 0x13U);
    // A malformed saved mode must not invoke a stateful service.
    put32(svcImage, 56U, 0xEF00002AU);
    auto badReturn = prepareAndRunThreeDsxSession(svcImage.data(), svcImage.size(),
        buffers, bases, 0U, ArmInstructionSetState::kA32, cpu, exceptions,
        quiet, 2U, 1U, 0U, nullptr, true);
    assert(badReturn.session.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
    cpu.registers[0] = bases.data;
    cpu.registers[1] = bases.data + 2U;
    cpu.registers[2] = 1U;
    auto* svcBank = exceptionBank(exceptions.banks, 0x13U);
    assert(svcBank != nullptr);
    svcBank->spsr = (svcBank->spsr & ~0x1FU) | 0U;
    const auto beforeBadReturn = cpu;
    assert(handlePrototypeThreeDsxInterrupt(badReturn.session, prepared, buffers, bases,
           nullptr, cpu, exceptions, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 16U && cpu.cpsr == beforeBadReturn.cpsr);
    assert(cpu.registers == beforeBadReturn.registers);
    assert((svcBank->spsr & 0x1FU) == 0U);
    return 0;
}
