#include "cpu_module.h"

#include <iostream>

namespace {

bool check(bool condition, const char* label) {
    if (!condition) {
        std::cerr << "ÉCHEC : " << label << '\n';
        return false;
    }
    std::cout << "OK : " << label << '\n';
    return true;
}

}  // namespace

int main() {
    bool ok = true;
    cyber3ds::CpuModule module;

    auto status = module.status();
    ok &= check(status.state == cyber3ds::CpuModuleState::kNotInitialized,
                "état initial non initialisé");

    ok &= check(module.initialize({cyber3ds::CpuTarget::kArm11}),
                "initialisation cible ARM11");
    status = module.status();
    ok &= check(status.state == cyber3ds::CpuModuleState::kReadyForBoundedExecution,
                "état prêt pour exécution bornée");
    ok &= check(status.target == cyber3ds::CpuTarget::kArm11,
                "cible ARM11 conservée");

    ok &= check(module.initialize({cyber3ds::CpuTarget::kArm9}),
                "réinitialisation cible ARM9");
    status = module.status();
    ok &= check(status.target == cyber3ds::CpuTarget::kArm9,
                "cible ARM9 conservée");

    ok &= check(!module.initialize({cyber3ds::CpuTarget::kUnknown}),
                "refus d'une cible inconnue");
    status = module.status();
    ok &= check(status.state == cyber3ds::CpuModuleState::kUnsupported,
                "état non pris en charge explicite");

    module.shutdown();
    status = module.status();
    ok &= check(status.state == cyber3ds::CpuModuleState::kNotInitialized,
                "arrêt et remise à zéro");
    module.shutdown();
    ok &= check(module.status().state ==
                    cyber3ds::CpuModuleState::kNotInitialized,
                "arrêt répétable");

    return ok ? 0 : 1;
}
