# CYBER3DS 0.26.0-dev — Plan

## Objectif
Renforcer la validation de l'exécution bornée A32 lorsque B revient vers une adresse d'instruction antérieure.

## Portée
- Ajouter un test d'intégration du branchement immédiat arrière B dans le programme borné.
- Vérifier que le PC mis à jour pilote bien la prochaine lecture d'instruction.
- Vérifier le nombre exact d'étapes et l'état final des registres.
- Conserver la limite de 4 096 étapes et l'arrêt sur instruction non prise en charge.

## Hors portée
Pas de Thumb, BX/BLX, exceptions, MMU, périphériques, CPU ARM complet ni émulation jouable 3DS. Cette version ne prouve pas la compatibilité avec le téléphone.
