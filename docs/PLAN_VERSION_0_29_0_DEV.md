# CYBER3DS 0.29.0-dev — Plan

## Objectif
Étendre prudemment les transferts mémoire ARM A32 avec l'adressage pré-indexé par registre pour les mots LDR/STR.

## Fonctionnalités incluses
- LDR/STR mot avec décalage fourni par un registre Rm non décalé (LSL #0).
- Décalage additif ou soustractif selon le bit U.
- Conservation des contrôles de condition, alignement, débordement et limites du bus mémoire.
- Intégration au répartiteur A32 et au programme borné existant.
- Tests natifs directs et test d'intégration du chargement dans le programme borné.

## Limites explicites
Pas de décalage LSL/LSR/ASR/ROR, pas de Rm=PC, pas de transfert octet, pas de write-back, pas de post-indexation, pas de MMU, pas de carte mémoire 3DS, pas d'exécution complète ARM9/ARM11 et pas d'émulation de jeu.
