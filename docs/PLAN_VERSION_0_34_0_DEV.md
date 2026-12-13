# CYBER3DS — plan 0.34.0-dev

## Objectif
Ajouter une exécution native strictement limitée aux cinq formats Thumb-1 déjà reconnus par le décodeur 0.33.0-dev.

## Périmètre
- LSL immédiat (registre bas, décalage 0 à 31).
- MOVS immédiat.
- CMP immédiat.
- ADDS immédiat.
- SUBS immédiat.
- Mise à jour ciblée des drapeaux CPSR N/Z/C/V selon l'instruction.
- Refus si CPSR.T n'indique pas Thumb ou si le format n'est pas pris en charge.

## Hors périmètre
Aucun fetch, incrément du PC, branchement, accès mémoire, pipeline, exceptions, mode CPU complet ou compatibilité 3DS. Le module n'est pas un cœur Thumb complet.

## Validation
Compiler le noyau Android, exécuter les tests natifs de régression, puis les tests de chaque instruction et des drapeaux. Générer un APK uniquement si toute la CI réussit.
