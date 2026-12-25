#include "arm_decoder.h"
#include "arm_cpu_profile.h"

#include <iostream>

namespace {
bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "ÉCHEC : " << label << '\n';
    else std::cout << "OK : " << label << '\n';
    return condition;
}
}

int main() {
    using namespace cyber3ds;
    bool ok = true;

    const auto mov = decodeArmA32(0xE3A00001U, CpuTarget::kArm11);
    ok &= check(mov.status == ArmDecodeStatus::kDecoded, "MOV immédiat reconnu");
    ok &= check(mov.operation == ArmDataOperation::kMov && mov.rd == 0 &&
                mov.immediate_operand && mov.immediate == 1,
                "champs MOV immédiat extraits");

    const auto add = decodeArmA32(0xE2821003U, CpuTarget::kArm9);
    ok &= check(add.status == ArmDecodeStatus::kDecoded &&
                add.operation == ArmDataOperation::kAdd &&
                add.rn == 2 && add.rd == 1 && add.immediate == 3,
                "ADD immédiat reconnu et champs extraits");

    const auto sub = decodeArmA32(0xE0443005U, CpuTarget::kArm11);
    ok &= check(sub.status == ArmDecodeStatus::kDecoded &&
                sub.operation == ArmDataOperation::kSub &&
                !sub.immediate_operand && sub.rn == 4 &&
                sub.rd == 3 && sub.rm == 5,
                "SUB registre reconnu");

    const auto cmp = decodeArmA32(0xE3500001U, CpuTarget::kArm11);
    ok &= check(cmp.status == ArmDecodeStatus::kDecoded &&
                cmp.operation == ArmDataOperation::kCmp && cmp.set_flags,
                "CMP immédiat reconnu");

    const auto tst = decodeArmA32(0xE3100001U, CpuTarget::kArm11);
    ok &= check(tst.status == ArmDecodeStatus::kDecoded &&
                tst.operation == ArmDataOperation::kTst && tst.set_flags,
                "TST immédiat reconnu");

    const auto teq = decodeArmA32(0xE3300001U, CpuTarget::kArm11);
    ok &= check(teq.status == ArmDecodeStatus::kDecoded &&
                teq.operation == ArmDataOperation::kTeq && teq.set_flags,
                "TEQ immédiat reconnu");

    const auto malformedTst = decodeArmA32(0xE3101001U, CpuTarget::kArm11);
    ok &= check(malformedTst.status == ArmDecodeStatus::kUnsupportedEncoding,
                "TST avec Rd non nul rejeté");

    const auto malformedTestFlags = decodeArmA32(0xE3000001U, CpuTarget::kArm11);
    ok &= check(malformedTestFlags.status == ArmDecodeStatus::kUnsupportedEncoding,
                "TST sans mise à jour des indicateurs rejeté");

    const auto malformedRegister = decodeArmA32(0xE0000090U, CpuTarget::kArm11);
    ok &= check(malformedRegister.status == ArmDecodeStatus::kUnsupportedEncoding,
                "encodage registre réservé rejeté");

    const auto malformedMov = decodeArmA32(0xE3A11001U, CpuTarget::kArm11);
    ok &= check(malformedMov.status == ArmDecodeStatus::kUnsupportedEncoding,
                "champ Rn non nul de MOV rejeté");

    const auto shiftedRegister = decodeArmA32(0xE0810102U, CpuTarget::kArm11);
    ok &= check(shiftedRegister.status == ArmDecodeStatus::kDecoded,
                "registre avec décalage immédiat reconnu");

    const auto registerControlledShift = decodeArmA32(0xE0810312U, CpuTarget::kArm11);
    ok &= check(registerControlledShift.status == ArmDecodeStatus::kDecoded,
                "décalage piloté par registre reconnu");

    const auto malformedRegisterControlledShift =
            decodeArmA32(0xE08103B2U, CpuTarget::kArm11);
    ok &= check(malformedRegisterControlledShift.status ==
                        ArmDecodeStatus::kUnsupportedEncoding,
                "décalage piloté par registre avec bit réservé rejeté");

    const auto swap = decodeArmA32(0xE1000090U, CpuTarget::kArm11);
    ok &= check(swap.status == ArmDecodeStatus::kUnsupportedEncoding,
                "instruction SWP hors du sous-ensemble rejetée");

    const auto branch = decodeArmA32(0xEA000000U, CpuTarget::kArm11);
    ok &= check(branch.status == ArmDecodeStatus::kUnsupportedEncoding,
                "branche hors du sous-ensemble rejetée");

    const auto invalidCondition = decodeArmA32(0xF3A00001U, CpuTarget::kArm11);
    ok &= check(invalidCondition.status == ArmDecodeStatus::kInvalidCondition,
                "condition réservée rejetée");

    const auto invalidTarget = decodeArmA32(0xE3A00001U, CpuTarget::kUnknown);
    ok &= check(invalidTarget.status == ArmDecodeStatus::kUnsupportedTarget,
                "cible inconnue rejetée");

    ArmCpuProfile arm9Profile{};
    ArmCpuProfile arm11Profile{};
    ok &= check(armCpuProfileForTarget(CpuTarget::kArm9, &arm9Profile) &&
                arm9Profile.architecture == ArmArchitecture::kArmv5TE,
                "profil ARM9 identifié ARMv5TE");
    ok &= check(armCpuProfileForTarget(CpuTarget::kArm11, &arm11Profile) &&
                arm11Profile.architecture == ArmArchitecture::kArmv6K,
                "profil ARM11 identifié ARMv6K");
    ok &= check(!armCpuProfileForTarget(CpuTarget::kUnknown, &arm9Profile) &&
                !armCpuProfileForTarget(CpuTarget::kArm9, nullptr),
                "profil CPU inconnu ou pointeur nul rejeté");

    const auto arm9Common = decodeArmA32(0xE0810102U, CpuTarget::kArm9);
    const auto arm11Common = decodeArmA32(0xE0810102U, CpuTarget::kArm11);
    ok &= check(arm9Common.status == ArmDecodeStatus::kDecoded &&
                arm11Common.status == ArmDecodeStatus::kDecoded &&
                arm9Common.operation == arm11Common.operation &&
                arm9Common.rn == arm11Common.rn &&
                arm9Common.rd == arm11Common.rd &&
                arm9Common.rm == arm11Common.rm,
                "instruction A32 commune décodée de façon cohérente sur ARM9 et ARM11");

    const auto profiledArm9 = decodeArmA32(0xE3A00001U, arm9Profile);
    const auto profiledArm11 = decodeArmA32(0xE3A00001U, arm11Profile);
    ok &= check(profiledArm9.status == ArmDecodeStatus::kDecoded &&
                profiledArm11.status == ArmDecodeStatus::kDecoded,
                "décodage A32 via profils ARM9 et ARM11 validés");
    ArmCpuProfile mismatchedProfile = arm9Profile;
    mismatchedProfile.architecture = ArmArchitecture::kArmv6K;
    ok &= check(decodeArmA32(0xE3A00001U, mismatchedProfile).status ==
                        ArmDecodeStatus::kUnsupportedTarget,
                "profil dont l'architecture contredit la cible rejeté");

    const auto repeat = decodeArmA32(0xE3A00001U, CpuTarget::kArm11);
    ok &= check(repeat.status == mov.status && repeat.operation == mov.operation &&
                repeat.rd == mov.rd && repeat.immediate == mov.immediate,
                "décodage déterministe");


    const auto andImmediate = decodeArmA32(0xE2000001U, CpuTarget::kArm11);
    ok &= check(andImmediate.status == ArmDecodeStatus::kDecoded &&
                andImmediate.operation == ArmDataOperation::kAnd &&
                andImmediate.immediate_operand,
                "AND immédiat reconnu");

    const auto eorImmediate = decodeArmA32(0xE2200001U, CpuTarget::kArm11);
    ok &= check(eorImmediate.status == ArmDecodeStatus::kDecoded &&
                eorImmediate.operation == ArmDataOperation::kEor,
                "EOR immédiat reconnu");

    const auto orrImmediate = decodeArmA32(0xE3800001U, CpuTarget::kArm9);
    ok &= check(orrImmediate.status == ArmDecodeStatus::kDecoded &&
                orrImmediate.operation == ArmDataOperation::kOrr,
                "ORR immédiat reconnu");

    const auto bicImmediate = decodeArmA32(0xE3C01005U, CpuTarget::kArm11);
    ok &= check(bicImmediate.status == ArmDecodeStatus::kDecoded &&
                bicImmediate.operation == ArmDataOperation::kBic,
                "BIC immédiat reconnu");

    const auto mvnImmediate = decodeArmA32(0xE3E02000U, CpuTarget::kArm11);
    ok &= check(mvnImmediate.status == ArmDecodeStatus::kDecoded &&
                mvnImmediate.operation == ArmDataOperation::kMvn,
                "MVN immédiat reconnu");

    const auto malformedMvn = decodeArmA32(0xE3E12000U, CpuTarget::kArm11);
    ok &= check(malformedMvn.status == ArmDecodeStatus::kUnsupportedEncoding,
                "champ Rn non nul de MVN rejeté");

    const auto conditionalMov = decodeArmA32(0x03A00001U, CpuTarget::kArm11);
    ok &= check(conditionalMov.status == ArmDecodeStatus::kDecoded &&
                conditionalMov.condition == 0,
                "condition EQ extraite");

    const auto rotatedMov = decodeArmA32(0xE3A00401U, CpuTarget::kArm11);
    ok &= check(rotatedMov.status == ArmDecodeStatus::kDecoded &&
                rotatedMov.rotate == 4 && rotatedMov.immediate == 0x401,
                "champ rotation immédiate extrait");

    const auto rsb = decodeArmA32(0xE2610005U, CpuTarget::kArm11);
    ok &= check(rsb.status == ArmDecodeStatus::kDecoded &&
                rsb.operation == ArmDataOperation::kRsb,
                "RSB immédiat reconnu");

    const auto adc = decodeArmA32(0xE2B10005U, CpuTarget::kArm11);
    ok &= check(adc.status == ArmDecodeStatus::kDecoded &&
                adc.operation == ArmDataOperation::kAdc,
                "ADC immédiat reconnu");

    const auto sbc = decodeArmA32(0xE2D10005U, CpuTarget::kArm11);
    ok &= check(sbc.status == ArmDecodeStatus::kDecoded &&
                sbc.operation == ArmDataOperation::kSbc,
                "SBC immédiat reconnu");

    const auto rsc = decodeArmA32(0xE2F10005U, CpuTarget::kArm11);
    ok &= check(rsc.status == ArmDecodeStatus::kDecoded &&
                rsc.operation == ArmDataOperation::kRsc,
                "RSC immédiat reconnu");

    const auto cmn = decodeArmA32(0xE3710005U, CpuTarget::kArm11);
    ok &= check(cmn.status == ArmDecodeStatus::kDecoded &&
                cmn.operation == ArmDataOperation::kCmn,
                "CMN immédiat reconnu");

    const auto malformedCmn = decodeArmA32(0xE3711005U, CpuTarget::kArm11);
    ok &= check(malformedCmn.status == ArmDecodeStatus::kUnsupportedEncoding,
                "CMN avec Rd non nul rejeté");

    const auto reverseSubtract = decodeArmA32(0xE0600001U, CpuTarget::kArm11);
    ok &= check(reverseSubtract.status == ArmDecodeStatus::kDecoded &&
                reverseSubtract.operation == ArmDataOperation::kRsb,
                "RSB registre reconnu");

    return ok ? 0 : 1;
}
