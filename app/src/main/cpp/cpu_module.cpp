#include "cpu_module.h"
#include "arm_cpu_profile.h"
#include "arm_mixed_program_run.h"


namespace cyber3ds {

ArmMixedProgramRunResult CpuModule::runMixed(
        ArmCpuState& cpu, ArmMemoryBus& memory,
        std::uint32_t maxSteps) const noexcept {
    if (state_ != CpuModuleState::kReadyForBoundedExecution) {
        ArmMixedProgramRunResult result{};
        result.status = ArmMixedProgramRunStatus::kInvalidTarget;
        result.requestedSteps = maxSteps;
        return result;
    }
    return runArmMixedProgram(target_, cpu, memory, maxSteps);
}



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

bool CpuModule::architectureProfile(ArmCpuProfile& profile) const noexcept {
    if (state_ != CpuModuleState::kReadyForBoundedExecution) return false;
    return armCpuProfileForTarget(target_, &profile);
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


}  // namespace cyber3ds
