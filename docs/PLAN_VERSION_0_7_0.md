# CYBER3DS 0.7.0 — plan du module CPU

## Objectif
Préparer un premier module CPU natif clairement séparé du noyau général. Cette étape est une fondation logicielle et un banc de tests ; elle ne promet pas encore l'exécution de jeux Nintendo 3DS.

## Périmètre proposé
1. Définir une structure de configuration CPU indépendante de l'interface Android.
2. Définir des états explicites : non initialisé, prêt pour diagnostic, non pris en charge et erreur.
3. Ajouter une initialisation et un arrêt répétables, sans allocation massive.
4. Écrire des tests unitaires déterministes sur les états, les paramètres et les erreurs.
5. Documenter la séparation entre architecture cible, interpréteur éventuel et backend d'exécution.
6. Vérifier que le module compile pour ARMv7 32 bits et qu'il ne ralentit pas le démarrage de l'application.

## Hors périmètre
- Pas d'exécution de jeux.
- Pas de chargement de ROM ou de fichiers système.
- Pas d'affirmation de compatibilité 3DS.
- Pas de modification de main ni de fusion automatique.

## Contraintes de l'appareil cible
L'appareil de test est un Android ARMv7 32 bits avec 2 Go de RAM. Le coût CPU et mémoire doit donc être mesuré avant toute fonction plus ambitieuse. Les limites matérielles peuvent imposer un périmètre réduit.

## Critères d'acceptation
- Compilation Android réussie.
- Tests natifs réussis.
- Initialisation et arrêt répétables sans plantage.
- Aucun test lourd exécuté au démarrage.
- Diagnostic honnête si une capacité n'est pas prise en charge.
- Installation et test utilisateur avant toute fusion.

## Décision de version
La version 0.7.0 ne sera déclarée prête qu'après les contrôles automatisés et le test sur l'appareil.