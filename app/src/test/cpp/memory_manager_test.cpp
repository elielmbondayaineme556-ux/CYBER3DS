#include "memory_manager.h"

#include <cstddef>
#include <iostream>
#include <limits>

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
    cyber3ds::MemoryBudget budget(100U);

    ok &= check(budget.limitBytes() == 100U, "limite initiale");
    ok &= check(budget.reservedBytes() == 0U, "aucune réservation initiale");
    ok &= check(budget.availableBytes() == 100U, "disponible initial");

    ok &= check(budget.tryReserve(0U), "réservation nulle");
    ok &= check(budget.tryReserve(60U), "réservation dans la limite");
    ok &= check(budget.reservedBytes() == 60U, "compteur après réservation");
    ok &= check(budget.availableBytes() == 40U, "disponible après réservation");
    ok &= check(!budget.tryReserve(41U), "refus au-delà du budget");
    ok &= check(budget.reservedBytes() == 60U, "refus sans modifier le compteur");

    ok &= check(budget.tryRelease(20U), "libération contrôlée partielle");
    ok &= check(budget.reservedBytes() == 40U, "compteur après libération contrôlée");
    ok &= check(budget.availableBytes() == 60U, "disponible après libération contrôlée");
    ok &= check(!budget.tryRelease(41U), "refus de libération excessive");
    ok &= check(budget.reservedBytes() == 40U, "refus de libération sans effet");
    budget.release(100U);
    ok &= check(budget.reservedBytes() == 0U, "libération excessive bornée à zéro");
    ok &= check(budget.availableBytes() == 100U, "budget entièrement disponible après remise à zéro");
    ok &= check(budget.tryRelease(0U), "libération nulle autorisée");
    ok &= check(!budget.tryRelease(1U), "libération positive refusée lorsque vide");

    cyber3ds::MemoryBudget tiny(1U);
    ok &= check(!tiny.tryReserve(std::numeric_limits<std::size_t>::max()),
                "refus d'une demande maximale sans débordement");

    cyber3ds::MemoryBudget zero(0U);
    ok &= check(zero.tryReserve(0U), "budget nul et réservation nulle");
    ok &= check(!zero.tryReserve(1U), "budget nul refuse une réservation positive");

    return ok ? 0 : 1;
}
