#pragma once

#include "cxi_arm_run.h"

#include <cstdint>

namespace cyber3ds {

// Explicit host-side lifecycle for the bounded CXI ARM execution prototype.
// This is not a 3DS kernel scheduler, handle table, or process isolation layer.
enum class CxiProcessLifecycleState : std::uint8_t {
    kEmpty = 0,
    kReady = 1,
    kRunning = 2,
    kYieldedForSvc = 3,
    kExited = 4,
    kFaulted = 5
};

enum class CxiProcessLifecycleResult : std::uint8_t {
    kOk = 0,
    kInvalidTransition = 1,
    kContextNotReady = 2
};

struct CxiProcessLifecycle {
    CxiProcessLifecycleState state{CxiProcessLifecycleState::kEmpty};
    std::uint32_t dispatchedServices{0U};
    std::uint32_t completedCycles{0U};
};

inline CxiProcessLifecycleResult markCxiProcessReady(
        const CxiArmProcessContext& context,
        CxiProcessLifecycle& lifecycle) noexcept {
    if (!context.ready) return CxiProcessLifecycleResult::kContextNotReady;
    if (lifecycle.state != CxiProcessLifecycleState::kEmpty)
        return CxiProcessLifecycleResult::kInvalidTransition;
    lifecycle.state = CxiProcessLifecycleState::kReady;
    return CxiProcessLifecycleResult::kOk;
}

inline CxiProcessLifecycleResult startCxiProcess(
        CxiProcessLifecycle& lifecycle) noexcept {
    if (lifecycle.state != CxiProcessLifecycleState::kReady)
        return CxiProcessLifecycleResult::kInvalidTransition;
    lifecycle.state = CxiProcessLifecycleState::kRunning;
    return CxiProcessLifecycleResult::kOk;
}

inline CxiProcessLifecycleResult yieldCxiProcessForSvc(
        CxiProcessLifecycle& lifecycle, std::uint32_t completedCycles) noexcept {
    if (lifecycle.state != CxiProcessLifecycleState::kRunning ||
        completedCycles == 0U)
        return CxiProcessLifecycleResult::kInvalidTransition;
    if (completedCycles > UINT32_MAX - lifecycle.completedCycles)
        return CxiProcessLifecycleResult::kInvalidTransition;
    lifecycle.completedCycles += completedCycles;
    lifecycle.state = CxiProcessLifecycleState::kYieldedForSvc;
    return CxiProcessLifecycleResult::kOk;
}

inline CxiProcessLifecycleResult resumeCxiProcessAfterSvc(
        CxiProcessLifecycle& lifecycle) noexcept {
    if (lifecycle.state != CxiProcessLifecycleState::kYieldedForSvc)
        return CxiProcessLifecycleResult::kInvalidTransition;
    if (lifecycle.dispatchedServices == UINT32_MAX)
        return CxiProcessLifecycleResult::kInvalidTransition;
    ++lifecycle.dispatchedServices;
    lifecycle.state = CxiProcessLifecycleState::kRunning;
    return CxiProcessLifecycleResult::kOk;
}

inline CxiProcessLifecycleResult exitCxiProcess(
        CxiProcessLifecycle& lifecycle) noexcept {
    if (lifecycle.state != CxiProcessLifecycleState::kRunning &&
        lifecycle.state != CxiProcessLifecycleState::kYieldedForSvc)
        return CxiProcessLifecycleResult::kInvalidTransition;
    lifecycle.state = CxiProcessLifecycleState::kExited;
    return CxiProcessLifecycleResult::kOk;
}

inline CxiProcessLifecycleResult faultCxiProcess(
        CxiProcessLifecycle& lifecycle) noexcept {
    if (lifecycle.state == CxiProcessLifecycleState::kEmpty ||
        lifecycle.state == CxiProcessLifecycleState::kExited ||
        lifecycle.state == CxiProcessLifecycleState::kFaulted)
        return CxiProcessLifecycleResult::kInvalidTransition;
    lifecycle.state = CxiProcessLifecycleState::kFaulted;
    return CxiProcessLifecycleResult::kOk;
}

// Control block joining a validated CPU/stack context to lifecycle state.
// It owns no guest memory and does not provide process isolation.
struct CxiProcessControlBlock {
    CxiArmProcessContext context{};
    CxiProcessLifecycle lifecycle{};
};

inline CxiProcessLifecycleResult adoptCxiProcessContext(
        const CxiArmProcessContext& context,
        CxiProcessControlBlock& process) noexcept {
    if (!context.ready) return CxiProcessLifecycleResult::kContextNotReady;
    if (process.lifecycle.state != CxiProcessLifecycleState::kEmpty)
        return CxiProcessLifecycleResult::kInvalidTransition;
    process.context = context;
    process.lifecycle.state = CxiProcessLifecycleState::kReady;
    return CxiProcessLifecycleResult::kOk;
}

inline CxiProcessLifecycleResult startCxiProcess(
        CxiProcessControlBlock& process) noexcept {
    if (process.lifecycle.state != CxiProcessLifecycleState::kReady)
        return CxiProcessLifecycleResult::kInvalidTransition;
    if (!process.context.ready)
        return CxiProcessLifecycleResult::kContextNotReady;
    return startCxiProcess(process.lifecycle);
}
inline CxiProcessLifecycleResult yieldCxiProcessForSvc(
        CxiProcessControlBlock& process, std::uint32_t cycles) noexcept {
    if (!process.context.ready)
        return CxiProcessLifecycleResult::kContextNotReady;
    return yieldCxiProcessForSvc(process.lifecycle, cycles);
}
inline CxiProcessLifecycleResult resumeCxiProcessAfterSvc(
        CxiProcessControlBlock& process) noexcept {
    return resumeCxiProcessAfterSvc(process.lifecycle);
}
inline CxiProcessLifecycleResult exitCxiProcess(
        CxiProcessControlBlock& process) noexcept {
    return exitCxiProcess(process.lifecycle);
}
inline CxiProcessLifecycleResult faultCxiProcess(
        CxiProcessControlBlock& process) noexcept {
    return faultCxiProcess(process.lifecycle);
}

} // namespace cyber3ds
