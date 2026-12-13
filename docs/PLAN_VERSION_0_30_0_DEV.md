# CYBER3DS 0.30.0-dev — Plan

## Objectif
Étendre l'adressage mémoire ARM A32 par registre en ajoutant un décalage logique à gauche (LSL) spécifié immédiatement.

## Inclus
- LDR/STR mot avec offset Rm ou Rm LSL #imm (0 à 31).
- Offset additif et soustractif.
- Vérifications d'alignement, de débordement et de limites du bus mémoire.
- Tests directs pour LDR/STR non décalé et décalé, et rejets explicites des formes non prises en charge.
- Conservation du runner borné.

## Limites
Pas de LSR, ASR, ROR, décalage spécifié par registre, post-indexation, write-back, transferts octet, PC comme base/décalage, MMU, carte mémoire 3DS, exécution complète ARM9/ARM11 ni lancement de jeux.
