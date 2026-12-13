# CYBER3DS 0.28.0-dev — Validation

## Tests ajoutés
- BLNE pris avec Z=0 : LR reçoit l'adresse de retour et le programme reprend à la cible.
- BLNE ignoré avec Z=1 : LR conserve sa valeur initiale et l'étape suivante est séquentielle.
- Vérification des registres, du PC et des étapes terminées.

## Validation attendue
- Compilation native avec -Wall -Wextra -Werror.
- Réussite du test d'intégration BL conditionnel.
- Construction de l'APK Android debug et publication de l'artefact.

## Limites
Ces tests vérifient uniquement le sous-ensemble ARM A32 déjà implémenté. Ils ne démontrent pas que CYBER3DS peut lancer des jeux 3DS ni que le téléphone cible peut les émuler.
