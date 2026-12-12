# CYBER3DS 0.4.0 — rapport de version

## Changements de cette version

- L'application affiche maintenant une évaluation préliminaire de faisabilité 3DS.
- Elle indique si Android annonce une ABI 64 bits.
- Elle affiche la RAM totale détectée et signale une marge mémoire potentiellement limitée sous 4 Go.
- Le texte précise que ces indicateurs ne garantissent ni compatibilité ni performances d'émulation.
- Le diagnostic GPU reste lancé uniquement à la demande afin de préserver le démarrage.

## Limites

Ce rapport n'est pas un benchmark et ne teste pas un moteur d'émulation. Il ne lance aucun jeu et ne modifie aucun fichier de l'utilisateur. Les exigences officielles des moteurs candidats doivent être vérifiées séparément.

## Test attendu sur l'appareil

Après installation de l'APK 0.4.0, vérifier :
1. L'application démarre sans ralentissement notable.
2. Le rapport indique correctement l'architecture 32 bits sur l'itel A669W.
3. La RAM totale affichée est cohérente avec les diagnostics précédents (environ 2 Go).
4. Le bouton « Actualiser le diagnostic » met à jour les informations.
5. Le bouton « Tester le GPU » fonctionne toujours lorsqu'il est activé manuellement.

## État de validation

- [x] Code de l'évaluation préliminaire ajouté.
- [x] Version Android définie à 0.4.0 (versionCode 5).
- [x] Compilation GitHub Actions réussie avec versionCode 5 et versionName 0.4.0 (run 48993712895 ; artefact 16625286070).
- [ ] Installation et test utilisateur sur le téléphone.
