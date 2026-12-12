# Plan — CYBER3DS 0.17.0-dev

## Objectif
Créer un point d'entrée natif unique qui décode puis exécute exactement une instruction ARM A32 appartenant au sous-ensemble déjà pris en charge.

## Travaux
- Ajouter `executeArmA32Instruction` comme façade entre le décodeur et l'exécuteur limité.
- Préserver séparément le résultat du décodage et le résultat d'exécution.
- Vérifier un ADD, un CMP, une instruction conditionnelle ignorée et une cible CPU non prise en charge.
- Compiler le nouveau module dans la bibliothèque Android et dans un test natif de bout en bout.

## Limites
Ce module n'ajoute ni boucle de récupération des instructions, ni gestion mémoire d'instructions, ni branchement, ni exceptions, ni Thumb, ni coprocesseur. Il ne constitue pas un processeur ARM complet et ne démontre pas la compatibilité avec les jeux Nintendo 3DS.

Aucun firmware, clé, BIOS ou jeu n'est fourni. Utiliser uniquement les fichiers système et jeux obtenus légalement par l'utilisateur.
