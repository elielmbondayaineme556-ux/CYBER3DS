#include "arm_memory_bus.h"

namespace cyber3ds {

ArmMemoryBus::ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes,
                           const InputPort* inputPort, std::uint32_t inputPortBase,
                           std::uint32_t ramBase, bool writable) noexcept
    : data_(data), sizeBytes_(data == nullptr ? 0U :
          (sizeBytes > 0x100000000ULL - ramBase
              ? static_cast<std::size_t>(0x100000000ULL - ramBase) : sizeBytes)),
      inputPort_(inputPort), inputPortBase_(inputPortBase),
      ramBase_(ramBase), writable_(writable) {}

bool ArmMemoryBus::mapBank(std::uint8_t* data, std::size_t size,
                           std::uint32_t base, bool writable) noexcept {
    if (bankData_ != nullptr || data == nullptr || size == 0U ||
        size - 1U > 0xFFFFFFFFU - base) return false;
    const std::uint64_t start = base, end = start + size;
    const std::uint64_t ramStart = ramBase_;
    // Clamp the primary bank to the guest address space.
    const std::uint64_t ramEnd = ramStart +
        (sizeBytes_ > 0x100000000ULL - ramStart ? 0x100000000ULL - ramStart : sizeBytes_);
    if (sizeBytes_ != 0U && start < ramEnd && end > ramStart) return false;

    // Guest banks must not alias the same host bytes. Otherwise a writable
    // primary RAM mapping could silently modify a read-only code bank.
    if (data_ != nullptr && sizeBytes_ != 0U) {
        const std::uintptr_t primaryHost =
                reinterpret_cast<std::uintptr_t>(data_);
        const std::uintptr_t bankHost =
                reinterpret_cast<std::uintptr_t>(data);
        const bool hostOverlap = primaryHost <= bankHost
                ? bankHost - primaryHost < sizeBytes_
                : primaryHost - bankHost < size;
        if (hostOverlap) return false;
    }

    const std::uint64_t input = inputPortBase_;
    if (inputPort_ != nullptr && start < input + 12U && end > input) return false;
    bankData_ = data;
    bankSize_ = size;
    bankBase_ = base;
    bankWritable_ = writable;
    return true;
}

bool ArmMemoryBus::contains(std::uint32_t address, std::size_t width) const noexcept {
    return resolve(address, width, false) != nullptr;
}

std::uint8_t* ArmMemoryBus::resolve(std::uint32_t address, std::size_t width,
                                   bool write) const noexcept {
    if (width == 0U || width - 1U > 0xFFFFFFFFU - address) return nullptr;
    const std::uint64_t start = address, end = start + width;
    const std::uint64_t input = inputPortBase_;
    if (inputPort_ != nullptr && start < input + 12U && end > input) return nullptr;
    if (data_ != nullptr && address >= ramBase_) {
        const std::size_t offset = address - ramBase_;
        if (offset <= sizeBytes_ && width <= sizeBytes_ - offset)
            return !write || writable_ ? data_ + offset : nullptr;
    }
    if (bankData_ != nullptr && address >= bankBase_) {
        const std::size_t offset = address - bankBase_;
        if (offset <= bankSize_ && width <= bankSize_ - offset)
            return !write || bankWritable_ ? bankData_ + offset : nullptr;
    }
    return nullptr;
}

bool ArmMemoryBus::isInputPortWindow(std::uint32_t address, std::size_t width) const noexcept {
    if (inputPort_ == nullptr || width != 4U || address < inputPortBase_ ||
        (address & 3U) != 0U) return false;
    const std::uint32_t offset = address - inputPortBase_;
    return offset == InputPort::kButtonsOffset ||
           offset == InputPort::kTouchCoordinatesOffset ||
           offset == InputPort::kTouchStatusOffset;
}

bool ArmMemoryBus::read8(std::uint32_t address, std::uint8_t& value) const noexcept {
    const auto* p = resolve(address, 1U, false);
    if (!p) return false;
    value = p[0];
    return true;
}

bool ArmMemoryBus::read16(std::uint32_t address, std::uint16_t& value) const noexcept {
    const auto* p = resolve(address, 2U, false);
    if (!p) return false;
    value = static_cast<std::uint16_t>(p[0]) |
            static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
    return true;
}

bool ArmMemoryBus::read32(std::uint32_t address, std::uint32_t& value) const noexcept {
    if (isInputPortWindow(address, 4U)) return inputPort_->read32(address - inputPortBase_, value);
    const auto* p = resolve(address, 4U, false);
    if (!p) return false;
    value = static_cast<std::uint32_t>(p[0]) |
            (static_cast<std::uint32_t>(p[1]) << 8U) |
            (static_cast<std::uint32_t>(p[2]) << 16U) |
            (static_cast<std::uint32_t>(p[3]) << 24U);
    return true;
}

bool ArmMemoryBus::write8(std::uint32_t address, std::uint8_t value) noexcept {
    auto* p = resolve(address, 1U, true);
    if (!p) return false;
    p[0] = value;
    return true;
}

bool ArmMemoryBus::write16(std::uint32_t address, std::uint16_t value) noexcept {
    auto* p = resolve(address, 2U, true);
    if (!p) return false;
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    return true;
}

bool ArmMemoryBus::write32(std::uint32_t address, std::uint32_t value) noexcept {
    auto* p = resolve(address, 4U, true);
    if (!p) return false;
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
    return true;
}

bool ArmMemoryBus::canWrite32(std::uint32_t address) const noexcept {
    return resolve(address, 4U, true) != nullptr;
}

std::size_t ArmMemoryBus::sizeBytes() const noexcept { return sizeBytes_; }

}  // namespace cyber3ds
