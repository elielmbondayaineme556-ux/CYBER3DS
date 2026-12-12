# CYBER3DS 0.9.0-dev — validation du décodeur ARM

## Objectif
Renforcer la validation du petit décodeur ARM A32 déjà présent, sans prétendre construire un processeur ARM9/ARM11 complet.

## Périmètre
- Ajouter des tests de régression pour AND, EOR, ORR et les champs condition/rotation.
- Vérifier explicitement le rejet d'une opération hors du sous-ensemble.
- Conserver le décodeur comme composant d'analyse : aucune instruction n'est exécutée et aucun état CPU n'est modifié.
- Mettre à jour l'identifiant de version Android et le libellé du noyau natif.
- Faire exécuter les tests et la compilation APK par GitHub Actions.

## Hors périmètre
- Pas d'émulation ARM9 ou ARM11 complète.
- Pas d'exécution de jeux 3DS, de chargement de ROM, de firmware ou de clés.
- Pas de promesse de compatibilité sur les appareils 32 bits à faible mémoire.

## Critères de validation
1. Les tests mémoire, cycle de vie CPU et décodeur ARM passent.
2. L'APK debug est généré par CI.
3. Installation et démarrage sont vérifiés manuellement sur l'appareil avant toute conclusion sur la stabilité.

## Protection des versions
La branche stable `main` et la branche 0.8.2-dev ne sont pas modifiées. Cette version reste sur `cyber3ds-0.9.0-decoder-validation` jusqu'à validation.
