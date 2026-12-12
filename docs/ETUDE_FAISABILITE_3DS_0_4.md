# Étude préalable de faisabilité 3DS — CYBER3DS 0.4

## Objet

Cette étape évalue si le téléphone cible peut raisonnablement accueillir un moteur d'émulation Nintendo 3DS. Elle ne constitue pas une preuve qu'un jeu peut démarrer et ne fournit aucune promesse de compatibilité.

## Matériel cible relevé lors des diagnostics

Les valeurs ci-dessous proviennent des informations communiquées lors des diagnostics du téléphone. Elles devront être confirmées par des tests reproductibles dans l'application.

| Élément | Valeur relevée | Conséquence à étudier |
|---|---|---|
| Appareil | itel A669W | Appareil cible des essais |
| Android | Android 14 | Vérifier la compatibilité des bibliothèques natives |
| Architecture | ARMv7, ABI `armeabi-v7a` | Contrainte majeure : environnement 32 bits |
| Processeur | UNISOC SC7731E, 4 cœurs Cortex-A7 jusqu'à environ 1,3 GHz | Puissance CPU probablement très limitée pour une émulation complexe |
| Mémoire | 2 Go de RAM installée | Marge mémoire faible, variable selon les applications ouvertes |
| GPU | ARM Mali-T820 | Mesurer les capacités et la stabilité graphiques réelles |
| Graphismes | OpenGL ES 3.2 indiqué par le diagnostic antérieur | Ne garantit pas que les fonctions graphiques nécessaires soient disponibles |
| Vulkan | Non confirmé par les informations actuellement disponibles | Ne pas supposer que Vulkan est pris en charge |

## Première évaluation

Le cumul d'un processeur Cortex-A7 ancien, d'une architecture Android 32 bits et de 2 Go de RAM rend l'émulation 3DS particulièrement incertaine et probablement très limitée sur cet appareil.

Le test GPU actuellement présent dans l'application récupère les informations du contexte OpenGL ES créé par l'application. Il ne constitue pas un benchmark de performances et ne vérifie pas à lui seul toutes les fonctions nécessaires à un émulateur.

**Conclusion provisoire : faisabilité à risque élevé.** Il faut effectuer des vérifications techniques avant de choisir ou d'intégrer un moteur. Il serait prématuré d'annoncer que CYBER3DS pourra exécuter des jeux 3DS sur ce téléphone.

## Vérification d'un moteur candidat : Azahar

La documentation officielle du projet Azahar indique pour Android : Android 10 ou supérieur en 64 bits, un SoC Snapdragon 835 ou supérieur, OpenGL ES 3.2 ou Vulkan 1.1, et 2 Go de RAM minimum (4 Go recommandés).

Référence officielle : https://github.com/azahar-emu/azahar

Comparaison avec le téléphone cible :
- Architecture : le téléphone diagnostiqué utilise ARMv7 / `armeabi-v7a` (32 bits), alors que l'exigence Android publiée par Azahar est 64 bits.
- Processeur : le SC7731E relevé ne correspond pas au Snapdragon 835 ou supérieur demandé.
- Graphismes : OpenGL ES 3.2 a été relevé, mais cela ne compense pas les écarts d'architecture et de processeur.
- Mémoire : 2 Go installés atteignent seulement le minimum annoncé, sans marge confortable ; 4 Go sont recommandés.

**Décision pour ce candidat : Azahar n'est pas compatible avec la configuration cible selon les exigences Android officielles publiées.** Ne pas tenter de l'intégrer comme moteur CYBER3DS sur cet appareil. Cette conclusion concerne ce candidat et ne prouve pas qu'aucune autre approche technique ne puisse exister.

## Vérification complémentaire : Citra

La FAQ archivée du site officiel de Citra indique que son support Android vise un système 64 bits et qu'aucun support officiel des systèmes 32 bits n'était prévu. Elle mentionne également OpenGL ES 3.2 ou Vulkan 1.1 pour Android.

Référence : https://citra.azahar-emu.org/wiki/faq/

Cela confirme que Citra officiel n'est pas une solution adaptée à l'architecture 32 bits relevée sur le téléphone. Les versions non officielles ou anciennes ne doivent pas être considérées comme compatibles sans preuve technique fiable, maintenance active et vérification des licences.

## Vérifications nécessaires avant tout moteur

1. Confirmer les ABI réellement prises en charge par Android et la disponibilité d'un environnement natif compatible 32 bits.
2. Vérifier les exigences minimales, l'architecture et les licences de tout moteur candidat à partir de sa documentation officielle.
3. Mesurer la mémoire disponible au démarrage et pendant un test graphique contrôlé.
4. Vérifier les fonctions OpenGL ES réellement disponibles ; tester Vulkan séparément si le système l'annonce.
5. Faire un prototype technique isolé, sans jeu ni fichier système fourni par le projet, pour mesurer stabilité, consommation mémoire et performances.
6. Décider ensuite si l'intégration est raisonnable ou si le projet doit rester un outil de diagnostic sur cet appareil.

## Garde-fous du projet

- Ne pas distribuer de jeux, micrologiciels, clés ou fichiers système protégés.
- N'utiliser que des fichiers que l'utilisateur est légalement autorisé à utiliser.
- Examiner les licences et obligations de tout composant tiers avant intégration.
- Ne pas contourner les protections d'une console ou d'un jeu.
- Ne pas confondre une application qui s'installe avec un émulateur fonctionnel.

## Critères de décision

Le passage à un prototype d'émulation ne sera envisagé que si un moteur candidat prend officiellement en charge l'architecture cible, si ses dépendances peuvent être compilées pour cette ABI et si les premiers tests démontrent une stabilité et une consommation mémoire acceptables.

À défaut, la décision responsable sera de documenter l'incompatibilité ou les limites de l'appareil plutôt que de promettre une fonction irréalisable.

## État de cette étape

- [x] Informations matérielles de départ rassemblées.
- [x] Risques principaux documentés.
- [x] Exigences officielles d'Azahar vérifiées : le téléphone ne satisfait pas les exigences Android publiées.
- [x] Citra officiel vérifié : sa FAQ archivée indique Android 64 bits et l'absence de projet de support officiel 32 bits.
- [ ] Compatibilité native 32 bits démontrée.
- [ ] Prototype d'émulation évalué sur l'appareil cible.
