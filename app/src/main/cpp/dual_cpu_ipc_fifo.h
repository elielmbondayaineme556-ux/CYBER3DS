#pragma once

#include "dual_cpu_scheduler.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// Bounded bidirectional IPC FIFO model for ARM9/ARM11 coordination.
// Capacity and queue semantics are a prototype; MMIO register encoding,
// hardware timing, IRQ enable/status bits and bus integration are not modeled.
class DualCpuIpcFifo final {
public:
    static constexpr std::size_t kCapacity = 16U;

    bool send(CpuId sender, std::uint32_t value) noexcept {
        return queueForReceiver(opposite(sender)).push(value);
    }

    bool receive(CpuId receiver, std::uint32_t& value) noexcept {
        return queueForReceiver(receiver).pop(value);
    }

    // Inspect the next word without consuming it. Empty queues leave value unchanged.
    bool peek(CpuId receiver, std::uint32_t& value) const noexcept {
        return queueForReceiver(receiver).peek(value);
    }

    bool emptyFor(CpuId receiver) const noexcept {
        return queueForReceiver(receiver).empty();
    }

    bool fullFor(CpuId receiver) const noexcept {
        return queueForReceiver(receiver).full();
    }

    std::size_t sizeFor(CpuId receiver) const noexcept {
        return queueForReceiver(receiver).size();
    }

    void reset() noexcept {
        arm9Inbox_.reset();
        arm11Inbox_.reset();
    }

private:
    static constexpr CpuId opposite(CpuId id) noexcept {
        return id == CpuId::Arm9 ? CpuId::Arm11 : CpuId::Arm9;
    }

    class Queue final {
    public:
        bool push(std::uint32_t value) noexcept {
            if (full()) return false;
            data_[(head_ + count_) % kCapacity] = value;
            ++count_;
            return true;
        }

        bool pop(std::uint32_t& value) noexcept {
            if (empty()) return false;
            value = data_[head_];
            head_ = (head_ + 1U) % kCapacity;
            --count_;
            return true;
        }

        bool peek(std::uint32_t& value) const noexcept {
            if (empty()) return false;
            value = data_[head_];
            return true;
        }

        bool empty() const noexcept { return count_ == 0U; }
        bool full() const noexcept { return count_ == kCapacity; }
        std::size_t size() const noexcept { return count_; }

        void reset() noexcept {
            data_.fill(0U);
            head_ = 0U;
            count_ = 0U;
        }

    private:
        std::array<std::uint32_t, kCapacity> data_{};
        std::size_t head_{0U};
        std::size_t count_{0U};
    };

    Queue& queueForReceiver(CpuId receiver) noexcept {
        return receiver == CpuId::Arm9 ? arm9Inbox_ : arm11Inbox_;
    }

    const Queue& queueForReceiver(CpuId receiver) const noexcept {
        return receiver == CpuId::Arm9 ? arm9Inbox_ : arm11Inbox_;
    }

    Queue arm9Inbox_{};
    Queue arm11Inbox_{};
};

} // namespace cyber3ds
