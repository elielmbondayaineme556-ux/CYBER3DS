# CYBER3DS 0.13.0-dev — liaison CPSR / conditions ARM

## Objectif
Relier l'état N/Z/C/V du CPSR à l'évaluateur pur des conditions ARM A32.

## Travail
- Extraire N, Z, C et V depuis ArmCpuState.
- Évaluer une condition en utilisant les indicateurs actuels.
- Vérifier les cas EQ/NE, HI/LS, GE/LT et le code réservé NV.
- Vérifier qu'une évaluation ne modifie aucun registre ni le CPSR.

## Limites
- Pas d'exécution d'instruction.
- Pas de pipeline ARM9/ARM11, de MMU ou de compatibilité de jeu 3DS.
- Cette étape est une liaison de composants et une validation native.
