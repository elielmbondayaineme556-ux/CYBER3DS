# Validation — CYBER3DS 0.17.0-dev

## Validation automatisée
- [ ] Le test natif du pipeline A32 (décodage puis exécution d'un pas) réussit.
- [ ] Les tests natifs existants continuent de réussir.
- [ ] CMake compile le nouveau module dans `cyber3ds_core`.
- [ ] La bibliothèque Android `armeabi-v7a` et l'APK debug se compilent.
- [ ] L'artefact APK est publié par GitHub Actions.

## Validation sur appareil
- [ ] L'APK s'installe sur l'itel A669W.
- [ ] L'application s'ouvre et reste réactive.
- [ ] L'écran affiche la version 0.17.0-dev.
- [ ] Signaler tout plantage ou message inattendu.

## Portée
Le pipeline traite un seul mot d'instruction à la fois et uniquement pour le sous-ensemble documenté. Il ne s'agit pas d'un émulateur 3DS fonctionnel et aucun lancement de jeu n'est pris en charge.
