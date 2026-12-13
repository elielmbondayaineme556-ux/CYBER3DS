# CYBER3DS 0.27.0-dev — Validation

## Tests ajoutés
- BEQ pris avec Z=1 : le programme doit exécuter l'instruction à la cible.
- BEQ ignoré avec Z=0 : le programme doit exécuter l'instruction suivante.
- Vérification des étapes terminées, du PC final et du registre R0.

## Validation attendue
- Compilation native avec les avertissements traités comme erreurs.
- Réussite de l'ensemble des tests natifs.
- Construction de l'APK Android debug.

## Limites
Les tests valident uniquement le sous-ensemble expérimental d'instructions A32 déjà implémenté. Ils ne démontrent pas la compatibilité ni les performances d'une émulation Nintendo 3DS sur un téléphone donné.
