# CYBER3DS

**CYBER3DS** est un projet expérimental visant à étudier la faisabilité d'une application Android indépendante d'émulation Nintendo 3DS.

> **État du projet :** version 0.3.1 — diagnostic matériel fonctionnel. L'étude de faisabilité 3DS de la version 0.4 est en cours. La compatibilité et les performances sur chaque appareil ne sont pas garanties.

## Objectif

Construire progressivement une application Android avec :
- une interface propre à CYBER3DS ;
- une détection des capacités matérielles de l'appareil ;
- une base technique permettant d'évaluer l'émulation 3DS ;
- une bibliothèque pour organiser les fichiers de jeux fournis légalement par l'utilisateur.

## Contraintes à vérifier

Avant de développer un moteur d'émulation, il faut identifier précisément :
- l'architecture Android disponible (ABI 32 ou 64 bits) ;
- le processeur et le GPU ;
- les API graphiques prises en charge ;
- la mémoire disponible et les performances réelles.

Les appareils avec peu de mémoire ou une architecture 32 bits peuvent être fortement limités. Aucun résultat de compatibilité ne doit être annoncé avant les tests.

## Feuille de route

1. **Diagnostic matériel** — relever l'ABI, le SoC, le GPU et les API graphiques.
2. **Prototype Android** — créer une application minimale qui s'installe et démarre.
3. **Tests de stabilité** — mesurer mémoire, affichage et performances.
4. **Étude de faisabilité 3DS** — examiner les contraintes du téléphone cible, les exigences des moteurs candidats et leurs licences.
5. **Prototype d'émulation** — uniquement si la compatibilité technique est démontrée.
6. **Intégration progressive** — ajouter les fonctions seulement si les tests le permettent.

## Documents techniques

- [Étude préalable de faisabilité 3DS — version 0.4](docs/ETUDE_FAISABILITE_3DS_0_4.md)

## Utilisation légale

CYBER3DS ne doit pas distribuer de jeux, micrologiciels, clés ou données système protégés. L'utilisateur doit fournir uniquement les fichiers qu'il est légalement autorisé à utiliser. Les composants tiers doivent respecter leurs licences.

## Principe de développement

La priorité est de prouver la faisabilité sur le matériel cible avant de promettre une expérience de jeu complète.
