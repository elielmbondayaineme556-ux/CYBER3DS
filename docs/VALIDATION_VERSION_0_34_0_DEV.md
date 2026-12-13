# Validation CYBER3DS 0.34.0-dev

État initial : en attente de la CI.

Critères :
- compilation C++ avec -Wall -Wextra -Werror ;
- tests Thumb MOVS, LSL, CMP, ADDS et SUBS ;
- vérification des drapeaux N/Z/C/V et de la conservation du registre pour CMP ;
- refus hors état Thumb et des formats non pris en charge ;
- tests de régression antérieurs ;
- compilation APK Android et téléversement de l'artefact.

Aucune compatibilité d'émulation 3DS n'est déduite de ces tests.
