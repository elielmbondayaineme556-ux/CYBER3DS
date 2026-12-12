# CYBER3DS 0.12.0-dev — état des registres ARM

## Objectif
Introduire une représentation native, déterministe et testable de l'état architectural ARM A32 : R0 à R15, avec R15 utilisé comme compteur de programme (PC), et les indicateurs N/Z/C/V du CPSR.

## Périmètre
- Structure d'état initialisée à zéro.
- Lecture et écriture bornées des 16 registres.
- Lecture et modification isolée des indicateurs N, Z, C et V.
- Tests natifs indépendants et compilation Android armeabi-v7a.

## Hors périmètre
- Aucune exécution d'instruction.
- Aucun interpréteur ARM complet, aucune MMU, aucun accès mémoire de jeu.
- Aucune compatibilité de jeu 3DS promise ou démontrée.

## Critères d'acceptation
- Accès aux indices 0 à 15 vérifiés.
- Rejet des indices hors limites sans modifier la valeur de sortie.
- Tests des indicateurs CPSR sans altération des autres bits.
- Compilation stricte avec -Wall -Wextra -Werror.
- APK de diagnostic construit par CI.
