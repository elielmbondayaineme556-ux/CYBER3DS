# CYBER3DS — plan de travail parallèle

Ce document est un plan, pas une déclaration de compatibilité ou de réalisation. Les huit chantiers peuvent avancer en parallèle ; leur intégration dépend de tests communs.

| Chantier | Prochain travail | Validation attendue |
|---|---|---|
| CPU ARM11 / Thumb | Inventorier les instructions et les cas limites manquants | Tests unitaires des résultats, indicateurs et branchements |
| Mémoire | Vérifier limites, alignement et erreurs d'accès | Tests des accès valides et invalides |
| GPU PICA200 | Définir les commandes et étudier les spécifications publiques | Rendu de scènes de test de référence |
| Services système | Inventorier les appels nécessaires au homebrew | Tests de réponses et erreurs explicites |
| Chargement 3DSX | Vérifier lecture, segments et relocations | Charger des fichiers de test légitimes et rejeter les fichiers invalides |
| Audio DSP | Étudier les formats et définir une sortie audio | Signal de test et mesure de latence |
| Entrées et écrans | Relier commandes tactiles et affichage double | Vérifier les deux écrans et les entrées sur Android |
| Intégration et performance | Exécuter les tests et mesurer mémoire et vitesse | Compilation ARMv7 et essais sur itel A669W |

## Ordre des jalons
1. Vérifier les tests existants et documenter les résultats de compilation.
2. Exécuter un programme homebrew légal minimal avec sortie observable.
3. Relier progressivement CPU, mémoire, chargement, services et affichage.
4. Tester un jeu homebrew compatible et mesurer les performances.
5. Publier une APK de test seulement après compilation réussie ; distinguer les tests sur ordinateur de ceux sur téléphone.

## Règles
- Ne pas annoncer un chantier terminé sans preuve reproductible.
- Ne pas distribuer de jeux commerciaux, clés ou micrologiciels protégés.
- Le mini-jeu Android ne prouve pas l'émulation 3DS.
- La compatibilité et les performances sur 2 Go de RAM restent à mesurer.

## Validation CI — commit f3a7e6f4

Les trois workflows associés à ce commit ont terminé avec succès :
- 3DSX bounded ARM execution integration
- 3DSX relocation regression
- Android prototype build

Ces résultats valident les tests automatisés et la compilation du prototype, pas le fonctionnement d'un jeu 3DS sur téléphone. Aucun jeu commercial ni homebrew complet n'est confirmé par ces seuls résultats. Prochaine priorité : une sortie observable d'un programme homebrew légal, puis l'intégration des services et de l'affichage.
