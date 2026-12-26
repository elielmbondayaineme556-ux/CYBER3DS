# CYBER3DS — objectif Monster Hunter Generations

Statut : objectif de compatibilité, non validé. Aucun lancement de MHG confirmé.

## Ordre des jalons
1. Terminer et valider les huit étapes ARM décrites dans PLAN_CPU_ARM_8_ETAPES.md.
2. Valider un programme homebrew autorisé : chargement, exécution, affichage et entrées.
3. Implémenter et valider le chargement des titres 3DS et les services nécessaires.
4. Tester une copie du jeu détenue légalement par l'utilisateur sur l'appareil cible.
5. Mesurer stabilité, mémoire et performances ; consigner les blocages.

## Critères de validation
- Identifier le commit, la version Android, l'architecture et la version du test.
- Distinguer compilation APK, tests unitaires, démarrage du titre et jouabilité.
- Ne pas annoncer de compatibilité MHG sur la seule base d'une compilation réussie.
- Ne pas distribuer de jeu, de clés ou de firmware dans le dépôt.
- Préparer l'APK de test demandée après validation des huit étapes ARM ; les artefacts CI intermédiaires ne sont pas cette livraison.

## État
Les fondations ARM et les tests existants ne constituent pas une émulation 3DS complète. Le lancement de MHG et ses performances sur Android 32 bits restent à vérifier.
