# CYBER3DS — plan 0.35.0-dev

## Objectif
Étendre prudemment l'exécution Thumb-1 avec les décalages immédiats LSR et ASR, en complément du LSL déjà pris en charge.

## Périmètre
- Décodage Thumb-1 LSR immédiat sur registres bas.
- Décodage Thumb-1 ASR immédiat sur registres bas.
- Exécution des deux opérations et mise à jour de N/Z/C.
- Gestion de l'encodage spécial de l'immédiat zéro : décalage de 32 bits pour LSR/ASR.
- Décalage arithmétique droit portable sans dépendre du comportement d'un décalage signé négatif en C++.
- Conservation de V pour ces opérations.

## Hors périmètre
Pas de fetch/avance PC, pas de branchement, pas d'accès mémoire Thumb, pas d'exécution Thumb complète, pas de pipeline ni de compatibilité 3DS démontrée.

## Validation
Les tests doivent couvrir le décodage, les résultats, le bit Carry déplacé, les cas immédiat zéro et la conservation des régressions antérieures. L'APK ne sera distribuée qu'après réussite de la CI.
