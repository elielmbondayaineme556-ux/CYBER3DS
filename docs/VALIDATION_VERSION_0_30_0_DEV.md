# CYBER3DS 0.30.0-dev — Validation

## Tests à exécuter dans GitHub Actions
- Compilation C++ avec -Wall -Wextra -Werror.
- Transfert LDR/STR immédiat existant.
- Transfert par registre sans décalage.
- Transfert par registre avec LSL immédiat.
- Décalage soustractif.
- Rejet des autres types de décalage et des décalages spécifiés par registre.
- Régression du runner ARM borné.
- Compilation de l'APK Android debug et téléversement de l'artefact.

La validation CI ne remplace pas le test d'installation sur appareil réel. Cette version reste un prototype d'instructions ARM A32 et non un émulateur 3DS complet.
