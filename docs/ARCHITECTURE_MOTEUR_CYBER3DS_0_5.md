# Architecture initiale du moteur CYBER3DS — version 0.5

## Décision

CYBER3DS évolue vers un moteur d'émulation développé par le projet lui-même. Il ne s'agit pas d'intégrer ou de renommer Citra ou Azahar. Le code du moteur sera écrit séparément, avec une architecture et des tests propres au projet.

Cette décision lance une étude et un prototype logiciel ; elle ne signifie pas qu'un émulateur 3DS fonctionnel existe déjà.

## Réalité matérielle

L'appareil cible relevé est un itel A669W avec Android 14, ABI ARMv7 32 bits, processeur UNISOC SC7731E / Cortex-A7 et 2 Go de RAM. Ces caractéristiques constituent une contrainte majeure. Un moteur original ne peut pas supprimer les limites du processeur, de la mémoire ou des API graphiques.

Le développement commencera par une base compatible avec l'ABI disponible et des tests très légers. Si une dépendance indispensable ou une charge de calcul dépasse les capacités du téléphone, ce résultat sera documenté sans prétendre que les jeux sont compatibles.

## Architecture conceptuelle

Le moteur sera découpé en modules indépendants afin de pouvoir les tester séparément :

1. **CYBER Core** — cycle principal, configuration, gestion des erreurs et synchronisation.
2. **CYBER CPU** — étude et prototype d'interprétation des instructions de la famille ARM utilisée par la console, sans prétendre couvrir le jeu d'instructions complet au départ.
3. **CYBER Memory** — modèle mémoire isolé, limites strictes et suivi des allocations.
4. **CYBER GPU** — couche graphique expérimentale ; commencer par vérifier les capacités OpenGL ES réellement disponibles, puis étudier la représentation graphique de la console.
5. **CYBER Services** — interfaces internes simulant progressivement les services système nécessaires.
6. **CYBER Audio** — architecture audio à faible consommation, à développer après les composants de base.
7. **CYBER Input** — gestion des commandes et des contrôles tactiles.
8. **CYBER Display** — présentation des deux écrans dans l'interface Android.

Ces noms sont des noms de modules de travail, pas des composants déjà implémentés.

## Plan de développement par étapes

### Étape 0.5 — fondations et preuve de compilation
- Séparer clairement l'application Android de la future bibliothèque native du moteur.
- Vérifier la chaîne de compilation Android NDK pour `armeabi-v7a`.
- Créer un noyau natif minimal qui démarre, renvoie son numéro de version et s'arrête proprement.
- Ajouter des tests unitaires simples et mesurer la mémoire consommée.
- Ne pas charger de ROM, firmware, clés ou données système.

### Étape 0.6 — premiers composants isolés
- Définir les interfaces CPU, mémoire et GPU.
- Écrire des tests unitaires pour les fonctions élémentaires.
- Ajouter un écran de diagnostic indiquant quels composants sont réellement compilés et testés.
- Mesurer les temps d'exécution et les allocations sur le téléphone cible.

### Étape 0.7 — prototype de machine abstraite
- Faire fonctionner un petit environnement de test artificiel, sans logiciel Nintendo.
- Vérifier le cycle d'exécution, la mémoire et les erreurs.
- Documenter les limites et les résultats reproductibles.

### Étapes ultérieures
L'étude des formats, services et composants spécifiques à la 3DS ne commencera qu'après validation des fondations et examen des spécifications publiques, des droits applicables et des licences. L'exécution de jeux restera un objectif conditionnel, pas une promesse.

## Critères de réussite de la version 0.5

- [ ] Projet natif NDK configuré pour l'ABI cible.
- [ ] Bibliothèque native compilée dans GitHub Actions.
- [ ] L'application Android peut appeler le noyau natif et afficher sa version.
- [ ] Aucun blocage ni fermeture inattendue au démarrage.
- [ ] Consommation mémoire mesurée sur l'itel A669W.
- [ ] Tests et limites consignés dans un rapport.

## Règles de qualité et de légalité

- Développer une implémentation originale ; ne pas copier le code de Citra ou Azahar.
- Examiner les licences de toute bibliothèque utilisée et conserver les avis requis.
- Utiliser des spécifications et documents obtenus légalement.
- Ne pas inclure ni distribuer de jeux, firmware, clés ou fichiers système protégés.
- Ne pas contourner les protections de la console.
- Ne jamais annoncer une compatibilité avant des tests réels et reproductibles.

## Décision technique immédiate

La première tâche n'est pas de faire démarrer un jeu. C'est de prouver que notre téléphone peut compiler et exécuter une bibliothèque native 32 bits très simple. Ce test décidera de la suite de l'architecture.
