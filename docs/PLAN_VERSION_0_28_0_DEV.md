# CYBER3DS 0.28.0-dev — Plan

## Objectif
Vérifier l'intégration de BL conditionnel dans le programme ARM A32 borné.

## Changements
- BLNE pris lorsque Z=0 : vérifier le saut vers la cible et l'écriture de LR.
- BLNE ignoré lorsque Z=1 : vérifier que LR reste inchangé et que l'exécution continue séquentiellement.
- Vérifier PC, LR, R0 et le nombre d'étapes terminées.
- Conserver la limite d'exécution bornée existante.

## Limites
Cette version ajoute des tests d'intégration pour une instruction déjà partiellement prise en charge. Elle ne fournit pas un CPU ARM complet, Thumb, MMU, périphériques ou émulation jouable Nintendo 3DS.
