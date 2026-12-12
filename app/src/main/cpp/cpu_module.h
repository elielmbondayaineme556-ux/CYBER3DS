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
    kUnsupported = 2,
};

struct CpuModuleConfig {
    CpuTarget target;
};

struct CpuModuleStatus {
    CpuModuleState state;
    CpuTarget target;
    const char* message;
};

// Diagnostic foundation only: this module does not execute CPU instructions.
class CpuModule final {
public:
    CpuModule() noexcept;

    bool initialize(const CpuModuleConfig& config) noexcept;
    void shutdown() noexcept;
    CpuModuleStatus status() const noexcept;

private:
    CpuModuleState state_;
    CpuTarget target_;
};

}  // namespace cyber3ds
