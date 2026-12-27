#include "arm_memory_bus.h"

#include <cstdint>

namespace cyber3ds {
namespace {

std::size_t boundedBackingSize(std::uint8_t* data, std::size_t requested,
                               std::uint32_t guestBase) noexcept {
    if (data == nullptr || requested == 0U) return 0U;

    const std::uint64_t guestCapacity = 0x100000000ULL - guestBase;
    const std::size_t bounded = requested > guestCapacity
        ? static_cast<std::size_t>(guestCapacity) : requested;
    const std::uintptr_t hostBase = reinterpret_cast<std::uintptr_t>(data);
    // Reject the complete backing range if host pointer arithmetic could wrap.
    if (bounded == 0U || bounded - 1U > UINTPTR_MAX - hostBase) return 0U;
    return bounded;
}

}  // namespace

ArmMemoryBus::ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes,
                           const InputPort* inputPort, std::uint32_t inputPortBase,
                           std::uint32_t ramBase, bool writable, bool executable) noexcept
    : data_(data), sizeBytes_(boundedBackingSize(data, sizeBytes, ramBase)),
      inputPort_(inputPort), inputPortBase_(inputPortBase),
      ramBase_(ramBase), writable_(writable), executable_(executable) {}

bool ArmMemoryBus::mapBank(std::uint8_t* data, std::size_t size,
                           std::uint32_t base, bool writable, bool executable) noexcept {
    if (data == nullptr || size == 0U ||
        size - 1U > 0xFFFFFFFFU - base) return false;
    const std::uint64_t start = base, end = start + size;
    const std::uint64_t ramStart = ramBase_;
    const std::uint64_t ramEnd = ramStart + sizeBytes_;
    if (sizeBytes_ != 0U && start < ramEnd && end > ramStart) return false;

    const std::uintptr_t candidateHost = reinterpret_cast<std::uintptr_t>(data);
    // Reject host ranges that would wrap the uintptr_t address space before
    // using subtraction-based overlap checks against existing mapped banks.
    if (size - 1U > UINTPTR_MAX - candidateHost) return false;
    if (data_ != nullptr && sizeBytes_ != 0U) {
        const std::uintptr_t primaryHost = reinterpret_cast<std::uintptr_t>(data_);
        const bool overlap = primaryHost <= candidateHost
            ? candidateHost - primaryHost < sizeBytes_
            : primaryHost - candidateHost < size;
        if (overlap) return false;
    }
    for (const Bank& bank : banks_) {
        if (bank.data == nullptr) continue;
        const std::uint64_t bankStart = bank.base;
        const std::uint64_t bankEnd = bankStart + bank.size;
        if (start < bankEnd && end > bankStart) return false;
        const std::uintptr_t bankHost = reinterpret_cast<std::uintptr_t>(bank.data);
        const bool hostOverlap = bankHost <= candidateHost
            ? candidateHost - bankHost < bank.size
            : bankHost - candidateHost < size;
        if (hostOverlap) return false;
    }

    const std::uint64_t input = inputPortBase_;
    if (inputPort_ != nullptr && start < input + 12U && end > input) return false;
    for (Bank& bank : banks_) {
        if (bank.data == nullptr) {
            bank = Bank{data, size, base, writable, executable};
            return true;
        }
    }
    return false;
}

bool ArmMemoryBus::mapBanksAtomically(
        const std::array<BankMapping, 2U>& mappings, std::size_t count) noexcept {
    if (count > mappings.size()) return false;
    ArmMemoryBus candidate = *this;
    for (std::size_t i = 0U; i < count; ++i) {
        const BankMapping& m = mappings[i];
        if (!candidate.mapBank(m.data, m.sizeBytes, m.base, m.writable, m.executable))
            return false;
    }
    *this = candidate;
    return true;
}

bool ArmMemoryBus::contains(std::uint32_t address, std::size_t width) const noexcept {
    return resolve(address, width, false) != nullptr;
}

std::uint8_t* ArmMemoryBus::resolve(std::uint32_t address, std::size_t width,
                                   bool write, bool execute) const noexcept {
    if (width == 0U || width - 1U > 0xFFFFFFFFU - address) return nullptr;
    const std::uint64_t start = address, end = start + width;
    const std::uint64_t input = inputPortBase_;
    if (inputPort_ != nullptr && start < input + 12U && end > input) return nullptr;
    if (data_ != nullptr && address >= ramBase_) {
        const std::size_t offset = address - ramBase_;
        if (offset <= sizeBytes_ && width <= sizeBytes_ - offset)
            return (!write || writable_) && (!execute || executable_) ? data_ + offset : nullptr;
    }
    for (const Bank& bank : banks_) {
        if (bank.data == nullptr || address < bank.base) continue;
        const std::size_t offset = address - bank.base;
        if (offset <= bank.size && width <= bank.size - offset)
            return (!write || bank.writable) && (!execute || bank.executable) ? bank.data + offset : nullptr;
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


bool ArmMemoryBus::fetch16(std::uint32_t address, std::uint16_t& value) const noexcept {
    const auto* p = resolve(address, 2U, false, true);
    if (!p) return false;
    value = static_cast<std::uint16_t>(p[0]) |
            static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
    return true;
}

bool ArmMemoryBus::fetch32(std::uint32_t address, std::uint32_t& value) const noexcept {
    const auto* p = resolve(address, 4U, false, true);
    if (!p) return false;
    value = static_cast<std::uint32_t>(p[0]) |
            (static_cast<std::uint32_t>(p[1]) << 8U) |
            (static_cast<std::uint32_t>(p[2]) << 16U) |
            (static_cast<std::uint32_t>(p[3]) << 24U);
    return true;
}

std::size_t ArmMemoryBus::sizeBytes() const noexcept { return sizeBytes_; }

}  // namespace cyber3ds
