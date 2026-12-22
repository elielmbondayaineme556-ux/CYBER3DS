#include "cpu_module.h"

#include "arm_interrupt_program_run.h"

namespace cyber3ds {

CpuModule::CpuModule() noexcept
    : state_(CpuModuleState::kNotInitialized),
      target_(CpuTarget::kUnknown) {}

bool CpuModule::initialize(const CpuModuleConfig& config) noexcept {
    if (config.target != CpuTarget::kArm11 &&
        config.target != CpuTarget::kArm9) {
        state_ = CpuModuleState::kUnsupported;
        target_ = CpuTarget::kUnknown;
        return false;
    }

    target_ = config.target;
    state_ = CpuModuleState::kReadyForBoundedExecution;
    return true;
}

void CpuModule::shutdown() noexcept {
    state_ = CpuModuleState::kNotInitialized;
    target_ = CpuTarget::kUnknown;
}

CpuModuleStatus CpuModule::status() const noexcept {
    switch (state_) {
        case CpuModuleState::kReadyForBoundedExecution:
            return {state_, target_,
                    "Module CPU prêt pour exécution bornée expérimentale"};
        case CpuModuleState::kReadyForDiagnostics:
            return {state_, target_, "Module CPU prêt pour diagnostics"};
        case CpuModuleState::kUnsupported:
            return {state_, target_, "Cible CPU inconnue ou non prise en charge"};
        case CpuModuleState::kNotInitialized:
        default:
            return {CpuModuleState::kNotInitialized, CpuTarget::kUnknown,
                    "Module CPU non initialisé"};
    }
}

ArmInterruptRunResult CpuModule::runInterruptAware(
        ArmCpuState& cpu, ArmMemoryBus& memory, ArmExceptionContext& context,
        const ArmInterruptLines* lineSamples, std::uint32_t lineSampleCount,
        std::uint32_t maxCycles, std::uint32_t vectorBase) const noexcept {
    if (state_ != CpuModuleState::kReadyForBoundedExecution) {
        return {ArmInterruptRunStatus::kInvalidArguments, maxCycles, 0U,
                0U, 0U, ArmInterruptStepStatus::kStopped};
    }
    return runArmWithInterrupts(target_, cpu, memory, context, lineSamples,
            lineSampleCount, maxCycles, vectorBase);
}

}  // namespace cyber3ds
