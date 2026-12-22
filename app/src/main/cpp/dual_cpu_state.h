#pragma once
#include "arm_exception_entry.h"
#include "dual_cpu_scheduler.h"

namespace cyber3ds {
// Independent architectural state; memory and timing are not yet connected.
struct DualCpuState {
    ArmCpuState arm9{};
    ArmCpuState arm11{};
    ArmExceptionContext arm9Exceptions{};
    ArmExceptionContext arm11Exceptions{};
    ArmCpuState& cpu(CpuId id) noexcept {
        return id == CpuId::Arm9 ? arm9 : arm11;
    }
    ArmExceptionContext& exceptions(CpuId id) noexcept {
        return id == CpuId::Arm9 ? arm9Exceptions : arm11Exceptions;
    }
};
} // namespace cyber3ds
