# CYBER3DS 0.6.0-dev — état de validation

## Modifications de cette étape
- Le noyau natif expose sa version et son état via JNI.
- L'écran Android affiche les informations du noyau natif.
- Le gestionnaire mémoire natif suit un budget logique de démonstration.
- Les tests C++ du budget mémoire sont exécutés dans GitHub Actions.
- La version Android de développement est définie sur versionCode 7 et versionName 0.6.0-dev.

## Validation automatisée
- Compilation Android debug : réussie dans GitHub Actions.
- Tests natifs du gestionnaire mémoire : réussis.
- Artefact généré : CYBER3DS-debug-apk.

## Validation sur appareil
L'utilisateur a installé la version 0.6.0-dev et a confirmé : « Tous fonctionne bien ». Cette confirmation valide le fonctionnement observé de cette version sur son appareil pour les fonctions présentes dans l'application.

## Limites importantes
Le noyau est un socle technique de démonstration. Il ne contient pas encore de processeur 3DS, de système mémoire 3DS, de GPU 3DS ni de moteur d'exécution de jeux. Le suivi mémoire est un compteur logique de démonstration, pas une mesure de la RAM Android réellement libre. La compilation et les tests de l'application ne prouvent donc pas que l'émulation 3DS fonctionne.

## Décision
La fondation 0.6.0-dev est validée comme prototype technique. Conserver cette branche séparée de main jusqu'à une décision explicite de fusion après revue complète.