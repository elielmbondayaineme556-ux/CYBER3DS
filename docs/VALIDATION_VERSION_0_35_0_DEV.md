# Validation CYBER3DS 0.35.0-dev

État initial : en attente de la CI.

Critères :
- Compilation C++ avec -Wall -Wextra -Werror.
- Tests de décodage LSR/ASR immédiats.
- Tests d'exécution LSR/ASR avec décalages non nuls.
- Tests des cas immédiat zéro (équivalent à 32 bits).
- Vérification de N/Z/C et de la conservation de V.
- Réussite des tests natifs A32 et Thumb antérieurs.
- Compilation APK Android et téléversement de l'artefact.

La réussite de ces tests ne démontre pas une compatibilité avec les jeux Nintendo 3DS.
