#pragma once
#include <cstdint>

namespace cyber3ds {
// Scheduling foundation only: budgets are abstract ticks, not hardware cycles.
enum class CpuId { Arm9, Arm11 };
struct CpuSlice {
    CpuId cpu;
    std::uint32_t ticks;
};
class DualCpuScheduler {
public:
    explicit DualCpuScheduler(std::uint32_t quantum) noexcept
        : quantum_(quantum ? quantum : 1U) {}
    CpuSlice next() noexcept {
        const auto current = next_;
        next_ = current == CpuId::Arm9 ? CpuId::Arm11 : CpuId::Arm9;
        return {current, quantum_};
    }
    // Restore a slice that the execution layer declined to run.
    void retry(CpuId id) noexcept { next_ = id; }
    void reset() noexcept { next_ = CpuId::Arm9; }
private:
    std::uint32_t quantum_;
    CpuId next_{CpuId::Arm9};
};
} // namespace cyber3ds
