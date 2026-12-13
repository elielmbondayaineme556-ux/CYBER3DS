# CYBER3DS 0.26.0-dev — Validation

## Test ajouté
Le programme démarre à l'adresse 12, exécute un B vers l'adresse 8, puis doit charger et exécuter l'ADD à l'adresse 8.

## Résultats attendus
- Deux étapes terminées exactement.
- La deuxième étape commence à l'adresse 8.
- R0 vaut 13 après l'ADD.
- Le PC final vaut 12.

## Validation CI
Déclenchement du workflow GitHub Actions demandé après intégration de la configuration de branche. L'APK ne doit être distribuée qu'après réussite de tous les tests natifs et de la compilation Android.
