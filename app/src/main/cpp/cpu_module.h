#pragma once

#include <cstdint>

namespace cyber3ds {

enum class CpuTarget : std::uint8_t {
    kUnknown = 0,
    kArm11 = 1,
    kArm9 = 2,
};

enum class CpuModuleState : std::uint8_t {
    kNotInitialized = 0,
    kReadyForDiagnostics = 1,
    kReadyForBoundedExecution = 2,
    kUnsupported = 3,
};

struct CpuModuleConfig {
    CpuTarget target;
};

struct CpuModuleStatus {
    CpuModuleState state;
    CpuTarget target;
    const char* message;
};

struct ArmCpuProfile;
struct ArmCpuState;
class ArmMemoryBus;
struct ArmExceptionContext;
struct ArmInterruptLines;
struct ArmInterruptRunResult;
struct ArmMixedProgramRunResult;

// The module selects a CPU target and exposes a bounded execution adapter.
// CPU state, memory and exception banks remain caller-owned.
class CpuModule final {
public:
    CpuModule() noexcept;

    bool initialize(const CpuModuleConfig& config) noexcept;
    void shutdown() noexcept;
    CpuModuleStatus status() const noexcept;
    // Returns the architecture profile selected during initialization.
    bool architectureProfile(ArmCpuProfile& profile) const noexcept;

    // Execute a bounded mixed A32/Thumb program using the selected target.
    ArmMixedProgramRunResult runMixed(
            ArmCpuState& cpu, ArmMemoryBus& memory,
            std::uint32_t maxSteps) const noexcept;

    ArmInterruptRunResult runInterruptAware(
            ArmCpuState& cpu, ArmMemoryBus& memory,
            ArmExceptionContext& context, const ArmInterruptLines* lineSamples,
            std::uint32_t lineSampleCount, std::uint32_t maxCycles,
            std::uint32_t vectorBase) const noexcept;

private:
    CpuModuleState state_;
    CpuTarget target_;
};

}  // namespace cyber3ds
