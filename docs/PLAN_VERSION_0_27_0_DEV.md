# CYBER3DS 0.27.0-dev — Plan

## Objectif
Valider les branchements conditionnels ARM A32 B dans le programme borné.

## Changements
- Tester BEQ lorsque le drapeau Z est actif : le PC doit rejoindre la cible.
- Tester BEQ lorsque le drapeau Z est inactif : le branchement doit être ignoré et l'exécution doit continuer à l'adresse séquentielle.
- Vérifier le nombre d'étapes, le PC et le résultat du registre.
- Conserver la limite de 4 096 étapes et l'arrêt sur instruction non prise en charge.

## Limites
Cette version ajoute des tests d'intégration, pas une nouvelle famille d'instructions. Elle ne fournit ni CPU ARM complet, ni Thumb, ni MMU, ni périphériques, ni émulation jouable 3DS.
