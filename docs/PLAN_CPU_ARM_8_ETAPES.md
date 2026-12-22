# CYBER3DS — Feuille de route du processeur ARM en 8 étapes

## Portée
Cette feuille de route découpe le travail CPU en huit chantiers vérifiables pour les cibles ARM9 et ARM11. Les deux processeurs peuvent être développés en parallèle lorsque leurs interfaces sont indépendantes, mais leur intégration et leurs tests de bout en bout restent séquentiels.

**Important :** la présence d'un module ou la réussite d'un test unitaire ne signifie pas que le processeur est complet. Cette feuille de route ne constitue pas une déclaration de compatibilité avec les jeux 3DS.

## Les huit étapes

| Étape | Chantier | État technique constaté |
|---|---|---|
| 1 | État CPU, registres, CPSR/SPSR et banques de registres | Fondations présentes avec tests d'état et de banques. Vérifier encore les interactions entre modes et les cas limites. |
| 2 | Décodage des instructions A32 | Sous-ensemble de traitement de données décodé; encodages invalides et non pris en charge rejetés. Le jeu d'instructions complet reste absent. |
| 3 | ALU, calculs arithmétiques et indicateurs NZCV | Opérations arithmétiques et tests de limites présents; poursuite des vérifications des indicateurs. |
| 4 | Instructions A32 de traitement de données et barrel shifter | Sous-ensemble présent : opérations logiques et arithmétiques, immédiats, registres et décalages. Les instructions non prises en charge doivent rester explicitement rejetées. |
| 5 | Bus mémoire, lectures/écritures et transferts multiples | Bus et sous-ensemble de transferts présents; les règles mémoire réelles de la 3DS, les permissions et l'intégration MMU restent à établir. |
| 6 | Branchements, PC, appels et retours | Branchements A32 et plusieurs formes Thumb/interworking présents; pipeline et toutes les règles architecturales doivent encore être vérifiés. |
| 7 | Thumb, interworking, exceptions et interruptions | Plusieurs briques et tests existent. Une boucle bornée échantillonne les lignes d'interruption et compte cycles, instructions et exceptions. Le test CI d'intégration avec le module CPU a réussi sur le commit vérifié; la couverture architecturale complète reste à consolider. |
| 8 | Boucle d'exécution, ordonnanceur ARM9/ARM11 et intégration | Exécuteurs séquentiels et ordonnanceur à deux CPU présents sous forme expérimentale. L'adaptateur d'exécution avec interruptions est relié au module CPU principal et son test d'intégration ARM9/ARM11 ciblé a réussi en CI. L'ordonnanceur dual-CPU n'est pas encore connecté à ces adaptateurs; synchronisation matérielle, périphériques et validation de bout en bout restent à démontrer. |

## Règles de validation

1. Ne marquer une étape comme terminée qu'après tests ciblés réussis et revue des limites.
2. Une compilation APK réussie vérifie la construction de l'application, pas la fidélité de l'émulation.
3. Les tests natifs doivent couvrir les cas normaux, limites, encodages invalides et erreurs mémoire.
4. Les tests sur appareil Android 32 bits doivent mesurer démarrage, mémoire et stabilité sans supposer qu'une exécution réussie prouve la compatibilité des jeux.
5. Aucun jeu ne doit être déclaré compatible sans test reproductible et légalement fourni par l'utilisateur.

## Prochaine priorité

Connecter l'ordonnanceur dual-CPU aux adaptateurs ARM9/ARM11 avec budgets bornés et états séparés; tester l'alternance, l'arrêt sur erreur et l'isolation des interruptions. Vérifier ensuite la synchronisation avec mémoire et périphériques. Ne pas présenter cette étape comme achevée avant les tests de bout en bout.

## Limites matérielles

La cible Android de référence est un appareil ARM 32 bits avec 2 Go de RAM. Cette contrainte impose des mesures sur appareil réel. Elle ne permet pas, à elle seule, de conclure qu'une émulation 3DS complète sera suffisamment rapide ou compatible.
