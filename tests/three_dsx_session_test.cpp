#include "three_dsx_session.h"
#include "cpu_service_request.h"
#include "three_dsx_service_session.h"
#include <array>
#include <cassert>

static bool receiveSessionPayload(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    if (n != 2 || p[0] != 7 || p[1] != 9) return false;
    ++*static_cast<int*>(ctx);
    return true;
}

static bool receiveEmptyPayload(const std::uint8_t*, std::size_t n, void* ctx) noexcept {
    if (n != 0) return false;
    ++*static_cast<int*>(ctx);
    return true;
}

int main() {
    using namespace cyber3ds;
    // SVC immediates must reach the host through the bounded session result.
    // A32 and Thumb use different immediate widths.
    {
        std::array<std::uint8_t, 4> svc{{0x56,0x34,0x12,0xEF}};
        ThreeDsxInfo si{}; si.codeSize = 4;
        ThreeDsxSegmentBuffers sb{svc.data(),svc.size(),nullptr,0,nullptr,0};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState sc{}; ArmExceptionContext se{};
        std::array<ArmInterruptLines,1> lines{};
        auto a = runThreeDsxSession(si,sb,base,0,ArmInstructionSetState::kA32,
            sc,se,lines.data(),lines.size(),1,0);
        assert(a.execution.lastStepStatus == ArmInterruptStepStatus::kSoftwareInterruptTaken);
        assert(a.execution.lastSoftwareInterruptImmediate == 0x123456U);
        svc = {{0x7A,0xDF,0,0}};
        auto t = runThreeDsxSession(si,sb,base,0,ArmInstructionSetState::kThumb,
            sc,se,lines.data(),lines.size(),1,0);
        assert(t.execution.lastStepStatus == ArmInterruptStepStatus::kSoftwareInterruptTaken);
        assert(t.execution.lastSoftwareInterruptImmediate == 0x7AU);
    }
    // Yield at SVC rather than executing the exception vector. The default
    // remains unchanged for callers that do not request a yield.
    {
        std::array<std::uint8_t, 8> svcCode{{0x2A,0,0,0xEF,0x01,0,0xA0,0xE3}};
        ThreeDsxInfo si{}; si.codeSize = svcCode.size();
        ThreeDsxSegmentBuffers sb{svcCode.data(),svcCode.size(),nullptr,0,nullptr,0};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState sc{}; ArmExceptionContext se{};
        std::array<ArmInterruptLines,2> lines{};
        auto y = runThreeDsxSession(si,sb,base,0,ArmInstructionSetState::kA32,
            sc,se,lines.data(),lines.size(),2,0,nullptr,true);
        assert(y.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
        assert(y.execution.status == ArmInterruptRunStatus::kSoftwareInterrupt);
        assert(y.execution.completedCycles == 1 && y.execution.takenExceptions == 1);
        assert(y.execution.lastSoftwareInterruptImmediate == 0x2AU);
        assert(sc.registers[kArmProgramCounter] == 8U);
    }
    // Synthetic A32 program: MOV r0,#42; ADD r1,r0,#1.
    std::array<std::uint8_t, 8> code{{0x2A,0x00,0xA0,0xE3,0x01,0x10,0x80,0xE2}};
    std::array<std::uint8_t, 4> data{};
    std::array<std::uint8_t, 4096> stackBytes{};
    ThreeDsxInfo info{};
    info.codeSize = 8; info.dataSize = 4;
    ThreeDsxSegmentBuffers buffers{code.data(), code.size(), nullptr, 0, data.data(), data.size()};
    ThreeDsxSegmentBases bases{0x100000, 0x101000, 0x102000};
    ThreeDsxStack stack{stackBytes.data(), stackBytes.size(), 0x200000};
    ArmCpuState cpu{};
    ArmExceptionContext exceptions{};
    std::array<ArmInterruptLines, 2> samples{};
    auto first = runThreeDsxSession(info,buffers,bases,0,ArmInstructionSetState::kA32,
            cpu,exceptions,samples.data(),samples.size(),1,0,&stack);
    assert(first.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(first.execution.executedInstructions == 1);
    assert(cpu.registers[0] == 42 && cpu.registers[kArmProgramCounter] == bases.code + 4);
    assert(cpu.registers[kArmStackPointer] == stack.base + stack.size);
    auto second = resumeThreeDsxSession(info,buffers,bases,cpu,exceptions,
            samples.data(),samples.size(),1,0,&stack);
    assert(second.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(cpu.registers[1] == 43 && cpu.registers[kArmProgramCounter] == bases.code + 8);
    // Resume after a guest store into writable data, preserving CPU state.
    code[4]=0x00; code[5]=0x00; code[6]=0x81; code[7]=0xE5; // STR r0,[r1]
    cpu.registers[kArmProgramCounter]=bases.code+4;
    cpu.registers[1]=bases.data;
    auto store=resumeThreeDsxSession(info,buffers,bases,cpu,exceptions,
            samples.data(),samples.size(),1,0,&stack);
    assert(store.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(store.execution.executedInstructions == 1);
    assert(data[0]==42 && data[1]==0 && data[2]==0 && data[3]==0);
    const auto saved = cpu;
    auto invalid = runThreeDsxSession(info,buffers,bases,0,ArmInstructionSetState::kA32,
            cpu,exceptions,nullptr,0,1,0,&stack);
    assert(invalid.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
    // An invalid resume must not advance or reset the existing CPU state.
    auto invalidResume = resumeThreeDsxSession(info,buffers,bases,cpu,exceptions,
            nullptr,0,1,0,&stack);
    assert(invalidResume.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
    // Invalid memory mappings must also leave the session untouched.
    auto overlapping = bases;
    overlapping.data = overlapping.code;
    auto invalidMemory = resumeThreeDsxSession(info,buffers,overlapping,cpu,exceptions,
            samples.data(),samples.size(),1,0,&stack);
    assert(invalidMemory.status == ThreeDsxSessionStatus::kInvalidMemory);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
    auto badEntry = runThreeDsxSession(info,buffers,bases,1,ArmInstructionSetState::kA32,
            cpu,exceptions,samples.data(),samples.size(),1,0,&stack);
    assert(badEntry.status == ThreeDsxSessionStatus::kInvalidEntry);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);

    // A loaded 3DSX session prepares a prototype service request over two
    // bounded runs. Dispatch is explicitly host-invoked, not a 3DS SVC.
    std::array<std::uint8_t, 12> requestCode{{
        0x00,0x00,0xA0,0xE3, // MOV r0,#0 (replaced below with data address)
        0x04,0x10,0x80,0xE2, // ADD r1,r0,#4
        0x02,0x20,0xA0,0xE3  // MOV r2,#2
    }};
    std::array<std::uint8_t, 8> requestData{{'s','v','c',0,7,9,0,0}};
    ThreeDsxInfo requestInfo{};
    requestInfo.codeSize = requestCode.size();
    requestInfo.dataSize = requestData.size();
    ThreeDsxSegmentBuffers requestBuffers{requestCode.data(), requestCode.size(),
        nullptr, 0, requestData.data(), requestData.size()};
    ArmCpuState requestCpu{};
    ArmExceptionContext requestExceptions{};
    auto started = runThreeDsxSession(requestInfo,requestBuffers,bases,0,
        ArmInstructionSetState::kA32,requestCpu,requestExceptions,
        samples.data(),samples.size(),1,0,&stack);
    assert(started.status == ThreeDsxSessionStatus::kBudgetReached);
    // Host sets the pointer because the guest data base is configurable.
    requestCpu.registers[0] = bases.data;
    auto continued = resumeThreeDsxSession(requestInfo,requestBuffers,bases,
        requestCpu,requestExceptions,samples.data(),samples.size(),2,0,&stack);
    assert(continued.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(continued.execution.executedInstructions == 2);
    ThreeDsxArmMemoryView requestMemory(requestInfo,requestBuffers,bases,&stack);
    assert(requestMemory.valid());
    PrototypeServiceBridge<1,8> bridge;
    int calls = 0;
    assert(bridge.registry().registerService("svc",receiveSessionPayload,&calls)
        == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1,8> adapter(bridge);
    const auto requestRegisters = requestCpu.registers;
    assert(submitCpuServiceRequest(requestCpu,requestMemory.bus(),adapter)
        == ServiceDispatchStatus::kDispatched);
    assert(calls == 1 && requestCpu.registers == requestRegisters);
    // Rejected guest requests must not invoke the registered handler.
    requestData[4] = 0;
    assert(submitCpuServiceRequest(requestCpu,requestMemory.bus(),adapter)
        == ServiceDispatchStatus::kHandlerRejected);
    assert(calls == 1 && requestCpu.registers == requestRegisters);
    requestData[4] = 7;
    requestData[0] = 'x';
    assert(submitCpuServiceRequest(requestCpu,requestMemory.bus(),adapter)
        == ServiceDispatchStatus::kUnknownService);
    assert(calls == 1 && requestCpu.registers == requestRegisters);
    requestData[0] = 's';
    requestCpu.registers[2] = 9; // exceeds adapter's eight-byte limit
    assert(submitCpuServiceRequest(requestCpu,requestMemory.bus(),adapter)
        == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    requestCpu.registers[2] = 2;
    assert(requestCpu.registers == requestRegisters);

    // Prepare the entire prototype request in guest instructions, without
    // injecting a register value from the host. Dispatch remains host-invoked.
    std::array<std::uint8_t, 12> guestCode{{
        0x02,0x06,0xA0,0xE3, // MOV r0,#0x200000
        0x04,0x10,0x80,0xE2, // ADD r1,r0,#4
        0x02,0x20,0xA0,0xE3  // MOV r2,#2
    }};
    std::array<std::uint8_t, 8> guestData{{'s','v','c',0,7,9,0,0}};
    ThreeDsxSegmentBases guestBases{0x100000,0x101000,0x200000};
    ThreeDsxStack guestStack{stackBytes.data(),stackBytes.size(),0x300000};
    ThreeDsxSegmentBuffers guestBuffers{guestCode.data(),guestCode.size(),
        nullptr,0,guestData.data(),guestData.size()};
    ArmCpuState guestCpu{};
    ArmExceptionContext guestExceptions{};
    auto guestRun = runThreeDsxSession(requestInfo,guestBuffers,guestBases,0,
        ArmInstructionSetState::kA32,guestCpu,guestExceptions,
        samples.data(),samples.size(),2,0,&guestStack);
    assert(guestRun.status == ThreeDsxSessionStatus::kBudgetReached);
    auto guestResume = resumeThreeDsxSession(requestInfo,guestBuffers,guestBases,
        guestCpu,guestExceptions,samples.data(),samples.size(),1,0,&guestStack);
    assert(guestResume.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(guestCpu.registers[0] == guestBases.data);
    assert(guestCpu.registers[1] == guestBases.data + 4);
    assert(guestCpu.registers[2] == 2);
    ThreeDsxArmMemoryView guestMemory(requestInfo,guestBuffers,guestBases,&guestStack);
    assert(guestMemory.valid());
    assert(submitCpuServiceRequest(guestCpu,guestMemory.bus(),adapter)
        == ServiceDispatchStatus::kDispatched);
    assert(calls == 2);

    // A request must not dispatch when its payload crosses the mapped data end.
    guestCpu.registers[1] = guestBases.data + guestData.size() - 1;
    guestCpu.registers[2] = 2;
    assert(submitCpuServiceRequest(guestCpu,guestMemory.bus(),adapter)
        == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 2);
    // A name without a terminator in mapped memory is invalid.
    guestData[7] = 'x';
    guestCpu.registers[0] = guestBases.data + 7;
    guestCpu.registers[1] = guestBases.data + 4;
    guestCpu.registers[2] = 2;
    assert(submitCpuServiceRequest(guestCpu,guestMemory.bus(),adapter)
        == ServiceDispatchStatus::kInvalidName);
    assert(calls == 2);
    guestData[7] = 0;

    // Session-level dispatch validates mappings before invoking a handler.
    guestCpu.registers[0] = guestBases.data;
    guestCpu.registers[1] = guestBases.data + 4;
    guestCpu.registers[2] = 2;
    assert(submitThreeDsxServiceRequest(requestInfo,guestBuffers,guestBases,
        &guestStack,guestCpu,adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 3);
    auto badServiceBases = guestBases;
    badServiceBases.data = badServiceBases.code;
    assert(submitThreeDsxServiceRequest(requestInfo,guestBuffers,badServiceBases,
        &guestStack,guestCpu,adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 3);

    // Empty requests are valid, including an eight-character service name.
    // The payload address is not dereferenced when its length is zero.
    std::array<std::uint8_t, 9> emptyName{{'t','e','s','t','s','v','c','1',0}};
    ThreeDsxSegmentBuffers emptyBuffers{guestCode.data(),guestCode.size(),
        nullptr,0,emptyName.data(),emptyName.size()};
    auto emptyInfo = requestInfo;
    emptyInfo.dataSize = emptyName.size();
    PrototypeServiceBridge<1,8> emptyBridge;
    int emptyCalls = 0;
    assert(emptyBridge.registry().registerService("testsvc1",receiveEmptyPayload,&emptyCalls)
        == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1,8> emptyAdapter(emptyBridge);
    guestCpu.registers[0] = guestBases.data;
    guestCpu.registers[1] = 0xFFFFFFFFU;
    guestCpu.registers[2] = 0;
    assert(submitThreeDsxServiceRequest(emptyInfo,emptyBuffers,guestBases,
        &guestStack,guestCpu,emptyAdapter) == ServiceDispatchStatus::kDispatched);
    assert(emptyCalls == 1);
    guestCpu.registers[2] = 2;
    assert(submitThreeDsxServiceRequest(emptyInfo,emptyBuffers,guestBases,
        &guestStack,guestCpu,emptyAdapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(emptyCalls == 1);

    // Reject aliased host buffers even when guest addresses are distinct.
    auto aliasedBuffers = emptyBuffers;
    aliasedBuffers.data = guestCode.data();
    aliasedBuffers.dataCapacity = guestCode.size();
    guestCpu.registers[0] = guestBases.data;
    guestCpu.registers[2] = 0;
    assert(submitThreeDsxServiceRequest(emptyInfo,aliasedBuffers,guestBases,
        &guestStack,guestCpu,emptyAdapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(emptyCalls == 1);
    // A stack must not alias the guest's writable data either.
    auto aliasedStack = guestStack;
    aliasedStack.data = emptyName.data();
    assert(submitThreeDsxServiceRequest(emptyInfo,emptyBuffers,guestBases,
        &aliasedStack,guestCpu,emptyAdapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(emptyCalls == 1);

    // A stack may touch a segment's page boundary, but must not occupy
    // its padding even when the segment itself is only a few bytes long.
    auto boundaryStack = guestStack;
    boundaryStack.base = guestBases.code;
    ThreeDsxArmMemoryView overlappingPage(emptyInfo,emptyBuffers,guestBases,&boundaryStack);
    assert(!overlappingPage.valid());
    boundaryStack.base = guestBases.code + 0x1000U;
    ThreeDsxArmMemoryView adjacentPage(emptyInfo,emptyBuffers,guestBases,&boundaryStack);
    assert(adjacentPage.valid());
    boundaryStack.base = guestBases.data;
    ThreeDsxArmMemoryView overlappingData(emptyInfo,emptyBuffers,guestBases,&boundaryStack);
    assert(!overlappingData.valid());
    guestCpu.registers[0] = guestBases.data;
    guestCpu.registers[2] = 0;
    assert(submitThreeDsxServiceRequest(emptyInfo,emptyBuffers,guestBases,
        &boundaryStack,guestCpu,emptyAdapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(emptyCalls == 1);

    // Invalid service names must not invoke the handler.
    guestCpu.registers[0] = guestBases.data;
    guestCpu.registers[1] = 0xFFFFFFFFU;
    guestCpu.registers[2] = 0;
    const auto savedNameByte = emptyName[0];
    for (const std::uint8_t invalid : {std::uint8_t(0), std::uint8_t(0x20),
                                      std::uint8_t(0x7F), std::uint8_t(0xFF)}) {
        emptyName[0] = invalid;
        assert(submitThreeDsxServiceRequest(emptyInfo,emptyBuffers,guestBases,
            &guestStack,guestCpu,emptyAdapter) == ServiceDispatchStatus::kInvalidName);
        assert(emptyCalls == 1);
    }
    emptyName[0] = savedNameByte;

    // Synthetic SVC bridge: dispatch once and restore the caller's mode/PC.
    {
        std::array<std::uint8_t,4> op{{0x2A,0,0,0xEF}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=4; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{op.data(),4,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,1> lines{};
        auto session=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kA32,
            cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(session.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        PrototypeServiceBridge<1,8> bridge; int calls=0;
        assert(bridge.registry().registerService("tes",receiveEmptyPayload,&calls)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> adapter(bridge);
        auto unknown=session;
        unknown.execution.lastSoftwareInterruptImmediate=0x2BU;
        assert(handlePrototypeThreeDsxInterrupt(unknown,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kInvalidPayload);
        assert(calls==0 && (cpu.cpsr & 0x1F)==0x13);
        // An invalid saved mode must not invoke the handler or mutate state.
        {
            auto invalidContext = ctx;
            auto* bank = exceptionBank(invalidContext.banks, cpu.cpsr & 0x1FU);
            assert(bank != nullptr);
            bank->spsr = (bank->spsr & ~0x1FU) | 0U;
            const auto savedCpu = cpu;
            const auto savedSpsr = bank->spsr;
            assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,invalidContext,adapter)==ServiceDispatchStatus::kInvalidPayload);
            assert(calls==0 && cpu.registers==savedCpu.registers && cpu.cpsr==savedCpu.cpsr);
            assert(bank->spsr==savedSpsr);
        }
        // An unregistered service must leave the exception available to the host.
        PrototypeServiceBridge<1,8> emptyBridge;
        GuestServiceAdapter<1,8> emptyAdapter(emptyBridge);
        const auto beforeUnknown = cpu;
        assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,ctx,emptyAdapter)==ServiceDispatchStatus::kUnknownService);
        assert(cpu.cpsr==beforeUnknown.cpsr && cpu.registers[kArmProgramCounter]==beforeUnknown.registers[kArmProgramCounter]);
        assert(calls==0);
        // A rejected handler must not restore the CPU or consume the exception.
        PrototypeServiceBridge<1,8> rejectingBridge;
        auto reject = +[](const std::uint8_t*, std::size_t, void*) noexcept { return false; };
        assert(rejectingBridge.registry().registerService("tes",reject)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> rejectingAdapter(rejectingBridge);
        const auto savedPc = cpu.registers[kArmProgramCounter];
        const auto savedCpsr = cpu.cpsr;
        assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,ctx,rejectingAdapter)==ServiceDispatchStatus::kHandlerRejected);
        assert(cpu.registers[kArmProgramCounter]==savedPc && cpu.cpsr==savedCpsr && calls==0);
        assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        assert(calls==1 && cpu.registers[kArmProgramCounter]==base.code+4);
        assert((cpu.cpsr & 0x1F)==0x1F);
        assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kInvalidPayload);
        assert(calls==1);
    }

    // A handled synthetic SVC can resume into the next instruction.
    {
        std::array<std::uint8_t,8> code{{0x2A,0,0,0xEF,0x2A,0,0,0xEF}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=8; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{code.data(),8,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,1> lines{};
        PrototypeServiceBridge<1,8> bridge; int calls=0;
        assert(bridge.registry().registerService("tes",receiveEmptyPayload,&calls)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> adapter(bridge);
        auto first=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kA32,
            cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(first.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        assert(handlePrototypeThreeDsxInterrupt(first,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        assert(calls==1 && cpu.registers[kArmProgramCounter]==base.code+4);
        auto second=resumeThreeDsxSession(info,buf,base,cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(second.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        assert(handlePrototypeThreeDsxInterrupt(second,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        assert(calls==2 && cpu.registers[kArmProgramCounter]==base.code+8);
        // An invalid resume budget must not advance the CPU or call a service.
        const auto savedCpu = cpu;
        const auto savedContext = ctx;
        auto invalid=resumeThreeDsxSession(info,buf,base,cpu,ctx,lines.data(),1,0,0,nullptr,true);
        assert(invalid.status==ThreeDsxSessionStatus::kExecutionStopped);
        assert(invalid.execution.status==ArmInterruptRunStatus::kInvalidArguments);
        assert(cpu.cpsr==savedCpu.cpsr && cpu.registers==savedCpu.registers);
        assert(ctx.banks.banks[2].spsr==savedContext.banks.banks[2].spsr);
        assert(calls==2);
    }
    // Thumb synthetic SVC must return to Thumb, with halfword PC alignment.
    {
        std::array<std::uint8_t,4> code{{0x2A,0xDF,0x07,0x21}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=4; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{code.data(),4,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,1> lines{};
        PrototypeServiceBridge<1,8> bridge; int calls=0;
        assert(bridge.registry().registerService("tes",receiveEmptyPayload,&calls)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> adapter(bridge);
        auto session=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kThumb,
            cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(session.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        assert(calls==1 && (cpu.cpsr & 0x20U)!=0);
        assert(cpu.registers[kArmProgramCounter]==base.code+2);
        auto resumed=resumeThreeDsxSession(info,buf,base,cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(resumed.status==ThreeDsxSessionStatus::kBudgetReached);
        assert(cpu.registers[1]==7 && cpu.registers[kArmProgramCounter]==base.code+4);
        assert((cpu.cpsr & 0x20U)!=0 && calls==1);
    }

    // Resume ordinary A32 execution after a synthetic service.
    {
        std::array<std::uint8_t,8> code{{0x2A,0,0,0xEF,0x07,0x10,0xA0,0xE3}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=8; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{code.data(),8,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,1> lines{};
        PrototypeServiceBridge<1,8> bridge; int calls=0;
        assert(bridge.registry().registerService("tes",receiveEmptyPayload,&calls)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> adapter(bridge);
        auto session=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kA32,
            cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(session.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        assert(handlePrototypeThreeDsxInterrupt(session,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        auto resumed=resumeThreeDsxSession(info,buf,base,cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(resumed.status==ThreeDsxSessionStatus::kBudgetReached);
        assert(cpu.registers[1]==7 && cpu.registers[kArmProgramCounter]==base.code+8);
        assert((cpu.cpsr & 0x20U)==0 && calls==1);
    }


    // Shared budget covers a second service and an ordinary instruction.
    {
        std::array<std::uint8_t,12> code{{0x2A,0,0,0xEF,0x2A,0,0,0xEF,0x07,0x10,0xA0,0xE3}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=12; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{code.data(),12,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,3> lines{};
        PrototypeServiceBridge<1,8> bridge; int calls=0;
        assert(bridge.registry().registerService("tes",receiveEmptyPayload,&calls)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> adapter(bridge);
        auto first=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kA32,
            cpu,ctx,lines.data(),3,1,0,nullptr,true);
        assert(first.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        assert(handlePrototypeThreeDsxInterrupt(first,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        auto result=resumePrototypeThreeDsxWithServices(info,buf,base,nullptr,cpu,ctx,lines.data(),3,2,0,adapter);
        assert(result.status==PrototypeServiceRunStatus::kBudgetReached);
        assert(result.completedCycles==2 && result.dispatchedServices==1 && calls==2);
        assert(cpu.registers[1]==7 && cpu.registers[kArmProgramCounter]==base.code+12);
        const auto saved=cpu;
        auto invalid=resumePrototypeThreeDsxWithServices(info,buf,base,nullptr,cpu,ctx,lines.data(),1,2,0,adapter);
        assert(invalid.status==PrototypeServiceRunStatus::kInvalidArguments);
        assert(cpu.registers==saved.registers && cpu.cpsr==saved.cpsr && calls==2);
    }

    // A rejected service must stop the bounded loop without returning from SVC.
    {
        std::array<std::uint8_t,8> code{{0x2A,0,0,0xEF,0x07,0x10,0xA0,0xE3}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=8; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{code.data(),8,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,2> lines{};
        PrototypeServiceBridge<1,8> bridge;
        GuestServiceAdapter<1,8> adapter(bridge);
        auto first=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kA32,
            cpu,ctx,lines.data(),2,1,0,nullptr,true);
        assert(first.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        assert(handlePrototypeThreeDsxInterrupt(first,info,buf,base,nullptr,cpu,ctx,adapter)!=ServiceDispatchStatus::kDispatched);
        assert((cpu.cpsr & 0x1FU)==0x13U && cpu.registers[kArmProgramCounter]!=base.code+4);
        assert(cpu.registers[1]==0);
    }
    // A service on the final cycle is handled before the budget is reported.
    {
        std::array<std::uint8_t,8> code{{0x2A,0,0,0xEF,0x2A,0,0,0xEF}};
        std::array<std::uint8_t,4> name{{'t','e','s',0}};
        ThreeDsxInfo info{}; info.codeSize=8; info.dataSize=4;
        ThreeDsxSegmentBuffers buf{code.data(),8,nullptr,0,name.data(),4};
        ThreeDsxSegmentBases base{0x100000,0x101000,0x102000};
        ArmCpuState cpu{}; ArmExceptionContext ctx{};
        std::array<ArmInterruptLines,1> lines{};
        PrototypeServiceBridge<1,8> bridge; int calls=0;
        assert(bridge.registry().registerService("tes",receiveEmptyPayload,&calls)==ServiceDispatchStatus::kDispatched);
        GuestServiceAdapter<1,8> adapter(bridge);
        auto first=runThreeDsxSession(info,buf,base,0,ArmInstructionSetState::kA32,
            cpu,ctx,lines.data(),1,1,0,nullptr,true);
        assert(first.status==ThreeDsxSessionStatus::kSoftwareInterrupt);
        cpu.registers[0]=base.data; cpu.registers[2]=0;
        assert(handlePrototypeThreeDsxInterrupt(first,info,buf,base,nullptr,cpu,ctx,adapter)==ServiceDispatchStatus::kDispatched);
        auto result=resumePrototypeThreeDsxWithServices(info,buf,base,nullptr,cpu,ctx,lines.data(),1,1,0,adapter);
        assert(result.status==PrototypeServiceRunStatus::kBudgetReached);
        assert(result.completedCycles==1 && result.dispatchedServices==1 && calls==2);
        assert(cpu.registers[kArmProgramCounter]==base.code+8 && (cpu.cpsr & 0x1FU)==0x1FU);
    }
}
