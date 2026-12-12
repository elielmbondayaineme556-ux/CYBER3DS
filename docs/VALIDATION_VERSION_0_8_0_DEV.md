# CYBER3DS 0.8.0-dev — validation du décodeur ARM A32

## Portée
Cette version ajoute un décodeur expérimental et non exécutant pour un sous-ensemble limité d'instructions ARM A32 de traitement de données : AND, EOR, SUB, ADD, CMP, ORR et MOV, avec opérande immédiat ou registre à décalage immédiat.

Le décodeur :
- extrait les champs de l'encodage ;
- rejette les cibles CPU inconnues, la condition réservée et les familles non prises en charge ;
- ne modifie aucun état CPU ;
- n'exécute aucune instruction ;
- ne charge aucune ROM ni aucun fichier système.

## Vérifications automatisées
- Tests des encodages MOV, ADD et SUB.
- Rejet d'une instruction de branchement hors périmètre.
- Rejet d'une condition réservée et d'une cible inconnue.
- Vérification de déterminisme.
- Compilation native Android armeabi-v7a via CMake.

## Limites
Ce sous-ensemble n'est ni un interpréteur ARM complet, ni une émulation ARM9/ARM11, ni un émulateur Nintendo 3DS. Les instructions Thumb, les décalages par registre, les accès mémoire, les exceptions, les interruptions, le coprocesseur et l'ordonnancement ne sont pas couverts. Les résultats des tests automatisés ne prouvent pas la compatibilité avec des jeux.

## Porte de validation
- [x] CI complète réussie.
- [x] Installation sur l'appareil cible.
- [x] Démarrage et diagnostics vérifiés.
- [x] Aucun ralentissement anormal constaté.
- [x] Validation utilisateur reçue ; extension limitée autorisée, sans prétendre à une émulation complète.
