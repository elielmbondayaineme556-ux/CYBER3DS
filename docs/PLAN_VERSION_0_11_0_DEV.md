# CYBER3DS 0.11.0-dev — Évaluateur des conditions ARM

## Objectif

Ajouter un composant pur qui évalue les conditions ARM A32 à partir des drapeaux N, Z, C et V. Cette étape prépare l'architecture d'un futur interpréteur, sans exécuter d'instruction.

## Changements

- Définition d'une structure de drapeaux explicite.
- Évaluation des conditions EQ, NE, CS/HS, CC/LO, MI, PL, VS, VC, HI, LS, GE, LT, GT, LE et AL.
- Rejet de la condition réservée NV (0xF).
- Tests déterministes pour les conditions et plusieurs combinaisons de drapeaux.
- Compilation du nouveau composant dans la bibliothèque native Android et dans la CI.

## Garanties et limites

- L'évaluateur ne modifie aucun état CPU.
- Il ne décode pas et n'exécute aucune instruction.
- Aucun cœur ARM9/ARM11 complet ni aucune compatibilité avec les jeux 3DS n'est fourni.
- La condition 0xF retourne false et n'est pas considérée comme une condition d'exécution valide dans ce sous-ensemble.

## Validation requise

1. Tous les tests natifs existants et les nouveaux tests de conditions passent.
2. La compilation de l'APK Android armeabi-v7a réussit.
3. Installer l'APK sur l'appareil et vérifier le démarrage et l'écran de diagnostic.
4. Ne pas fusionner dans main avant validation explicite.

## Sécurité du projet

Aucun firmware, clé, BIOS ou jeu n'est inclus. Utiliser uniquement les fichiers système et jeux obtenus légalement.
