# CYBER3DS

**CYBER3DS** est un projet expérimental visant à développer une application Android et, à terme, un moteur d'émulation Nintendo 3DS original.

> **État du projet :** développement expérimental 0.97.0-dev. Le socle natif comprend un sous-ensemble d'instructions ARM/Thumb, un bus mémoire borné, un exécuteur de programmes borné qui peut passer entre A32 et Thumb via BX, et des tests automatisés. Ce n'est pas encore un émulateur 3DS complet et aucun jeu 3DS n'est actuellement exécuté.

## Validation de la version 1.01.0-dev

Au commit `846911af97a34872fbb0e42315148c60fcb9fa5a`, les cinq workflows (composition des écrans, relocalisation 3DSX, exécution ARM bornée, composition du rendu et compilation Android) ont réussi. Cette validation CI ne prouve pas la compatibilité des jeux ni le fonctionnement sur appareil. Les huit étapes ARM ne sont pas toutes validées.

Le build de la branche `cyber3ds-1.01.0-arm-arithmetic-ops` au commit `97d599d` a réussi dans GitHub Actions. Les tests natifs et la compilation de l'APK de débogage ont réussi. L'utilisateur a confirmé que l'application fonctionne correctement sur son téléphone ; cela ne constitue pas une validation de l'exécution de jeux 3DS.

Prochaine priorité : relier progressivement les composants du moteur à une machine 3DS testable, puis valider les fonctions sur l'appareil. L'émulation complète et la compatibilité des jeux restent à démontrer.

[Compilation et APK de test](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51066505463)

## État de la version 0.97.0-dev

La version 0.97.0-dev ajoute un exécuteur borné capable d'enchaîner des instructions A32 et Thumb et de suivre les changements d'état effectués par BX. La CI inclut un test natif dédié à cette séquence mixte, à valider avant diffusion de l'APK. Cette étape reste un prototype CPU partiel ; elle ne fournit ni compatibilité complète ARM11, ni GPU PICA200, ni chargement de jeux 3DS. La version 0.96.0-dev a été installée et déclarée fonctionnelle par l'utilisateur ; la 0.97.0-dev doit encore passer les tests CI et un essai sur appareil.

## Validation de l’adaptateur de textures

Le commit 37bc8e12975551c9136bf8e510f27635e8996028 a passé les six workflows de compilation et de régression, dont le build Android de prototype. L’adaptateur accepte cinq formats de textures tuilées et les transmet au rendu logiciel. Cela ne valide ni une émulation PICA200 complète ni l’exécution d’un jeu 3DS. L’APK de prototype ne doit pas être confondue avec une version jouable.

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
