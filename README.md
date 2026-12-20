# CYBER3DS

**CYBER3DS** est un projet expérimental visant à développer une application Android et, à terme, un moteur d'émulation Nintendo 3DS original.

> **État du projet :** développement expérimental 0.91.0-dev. Le socle natif comprend un sous-ensemble d'instructions ARM/Thumb, un bus mémoire borné et des tests automatisés. Ce n'est pas encore un émulateur 3DS complet et aucun jeu 3DS n'est actuellement exécuté.

## Objectif

Construire progressivement :
- une interface Android propre à CYBER3DS ;
- des diagnostics matériels fiables ;
- une bibliothèque native originale, développée et testée séparément ;
- à terme, des composants d'émulation 3DS, uniquement si la faisabilité est démontrée.

## Contraintes matérielles

Le téléphone cible relevé est un itel A669W avec Android 14, ARMv7 / `armeabi-v7a` (32 bits), UNISOC SC7731E / Cortex-A7 et 2 Go de RAM. Ces caractéristiques rendent le projet particulièrement difficile. Le développement d'un moteur original ne garantit pas que le téléphone pourra exécuter des jeux 3DS.

## Feuille de route

1. **Diagnostic matériel** — ABI, processeur, GPU, mémoire et API graphiques.
2. **Prototype Android** — application minimale et tests de stabilité.
3. **Étude de faisabilité** — contraintes du téléphone et exigences des moteurs existants.
4. **Fondations du moteur original (0.5)** — vérifier la compilation NDK 32 bits et créer un noyau natif minimal.
5. **Composants isolés (0.6+)** — interfaces CPU, mémoire et GPU, avec tests unitaires.
6. **Prototype de machine abstraite** — tester le cycle d'exécution sans jeux Nintendo.
7. **Étude des composants spécifiques 3DS** — seulement après validation des fondations, des spécifications et des licences.

## Documents techniques

- [Étude préalable de faisabilité 3DS — version 0.4](docs/ETUDE_FAISABILITE_3DS_0_4.md)
- [Architecture initiale du moteur CYBER3DS — version 0.5](docs/ARCHITECTURE_MOTEUR_CYBER3DS_0_5.md)

## Utilisation légale

Le projet ne distribuera pas de jeux, micrologiciels, clés ou données système protégés. L'utilisateur devra fournir uniquement les fichiers qu'il est légalement autorisé à utiliser. Les composants tiers devront respecter leurs licences.

## Principe de développement

La priorité est de prouver chaque étape sur le matériel cible avant d'annoncer une fonction d'émulation. La version 0.5 est une étape d'architecture et de preuve de compilation, pas une version jouable.
