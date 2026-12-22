# CYBER3DS — Feuille de route du processeur ARM en 8 étapes

## Portée
Cette feuille de route découpe le travail CPU en huit chantiers vérifiables pour les cibles ARM9 et ARM11. Les deux processeurs peuvent être développés en parallèle lorsque leurs interfaces sont indépendantes, mais leur intégration et leurs tests de bout en bout restent séquentiels.

**Important :** la présence d'un module ou la réussite d'un test unitaire ne signifie pas que le processeur est complet. Cette feuille de route ne constitue pas une déclaration de compatibilité avec les jeux 3DS.

## Les huit étapes

| Étape | Chantier | État technique constaté |
|---|---|---|
| 1 | État CPU, registres, CPSR/SPSR et banques de registres | Fondations présentes avec tests d'état et de banques. Vérifier encore les interactions entre modes et les cas limites. |
| 2 | Décodage des instructions A32 | Sous-ensemble de traitement de données décodé; encodages invalides et non pris en charge rejetés. Le jeu d'instructions complet reste absent. |
| 3 | ALU, calculs arithmétiques et indicateurs NZCV | Opérations arithmétiques et tests de limites présents. Le test exhaustif des 16 combinaisons NZCV et des conditions A32 complémentaires a réussi dans le job CI 51185220998 (étape native ARM condition evaluator, succès); la compilation APK de ce même run reste en cours. L'intégration complète des indicateurs dans toutes les instructions reste à vérifier. |
| 4 | Instructions A32 de traitement de données et barrel shifter | Sous-ensemble présent : opérations logiques et arithmétiques, immédiats, registres et décalages. Les instructions non prises en charge doivent rester explicitement rejetées. |
| 5 | Bus mémoire, lectures/écritures et transferts multiples | Bus et sous-ensemble de transferts présents; les règles mémoire réelles de la 3DS, les permissions et l'intégration MMU restent à établir. |
| 6 | Branchements, PC, appels et retours | Branchements A32 et plusieurs formes Thumb/interworking présents; pipeline et toutes les règles architecturales doivent encore être vérifiés. |
| 7 | Thumb, interworking, exceptions et interruptions | Plusieurs briques et tests existent. Une boucle bornée échantillonne les lignes d'interruption et compte cycles, instructions et exceptions. Le test d'intégration IRQ dual-CPU (livraison ARM9 et exécution indépendante ARM11) a réussi en CI; le test d'une FIQ masquée a réussi en CI; le test de priorité simultanée FIQ/IRQ a réussi en CI (102/102 vérifications). La couverture architecturale complète reste à consolider. |
| 8 | Boucle d'exécution, ordonnanceur ARM9/ARM11 et intégration | Exécuteurs séquentiels et ordonnanceur à deux CPU présents sous forme expérimentale. L'adaptateur dual-CPU est relié aux modules ARM9/ARM11; l'alternance, les états séparés et la livraison IRQ isolée ont passé les tests CI. Le test FIQ masquée a réussi; le test de priorité simultanée FIQ/IRQ a réussi en CI; le test de visibilité d'une RAM partagée entre deux vues de bus a réussi en CI (102/102 vérifications); le test STR/LDR inter-CPU sur RAM partagée a réussi en CI (102/102 vérifications), y compris le scénario inverse ARM11 vers ARM9 après séparation des flux d'instructions dans la RAM partagée (CI 51184561229 : 102/102 étapes réussies et compilation APK Debug réussie); un test d'ordonnanceur à quatre tranches alternant ARM9 et ARM11 a également réussi; les transferts multiples LDMIB/STMDB et leur atomicité en cas d'erreur mémoire sont couverts par des tests CI réussis. Les accès LDM/STM sans writeback aux deux extrémités de l'espace d'adressage 32 bits, ainsi que le rejet du writeback qui déborderait, ont également réussi en CI (102/102 vérifications). Ces résultats valident les comportements ciblés uniquement : ils ne démontrent ni arbitrage de bus, ni timing matériel, ni cohérence complète des périphériques. La synchronisation matérielle et la validation de bout en bout restent à démontrer. |

## Règles de validation

1. Ne marquer une étape comme terminée qu'après tests ciblés réussis et revue des limites.
2. Une compilation APK réussie vérifie la construction de l'application, pas la fidélité de l'émulation.
3. Les tests natifs doivent couvrir les cas normaux, limites, encodages invalides et erreurs mémoire.
4. Les tests sur appareil Android 32 bits doivent mesurer démarrage, mémoire et stabilité sans supposer qu'une exécution réussie prouve la compatibilité des jeux.
5. Aucun jeu ne doit être déclaré compatible sans test reproductible et légalement fourni par l'utilisateur.

## Prochaine priorité

Le pipeline 3DSX combiné inspection/copie/relocations absolue et relative sur image synthétique a réussi en CI 51189629028, ainsi que la compilation APK Debug. Un pont non propriétaire relie maintenant les segments chargés au bus ARM borné; le test CI 51189997049 a validé le mapping Code/ROData/Data, les permissions, et l'exécution d'une instruction A32 depuis Code, puis la compilation APK Debug. Le test renforcé enchaînant inspection, chargement, relocations, mapping, initialisation BSS et exécution d'une instruction A32 depuis une image 3DSX synthétique a réussi dans le workflow CI 51190456826; le workflow documentaire 51190511710 a également réussi. Le test démontre une exécution unitaire depuis le code chargé, pas une boucle de programme, un point d'entrée de titre ni un jeu. Prochaine priorité : construire une exécution multi-instructions strictement bornée avec tests d'arrêt et d'erreurs, puis relier prudemment ce chemin au flux applicatif. Le vrai espace mémoire/adressage du titre, les services système et la synchronisation explicite ARM9/ARM11/périphériques restent à concevoir et valider. Les tests STR/LDR inter-CPU et d'ordonnancement borné sont réussis, mais la visibilité d'une zone RAM partagée ne démontre ni arbitrage de bus ni timing matériel. Ne pas présenter ces chantiers comme achevés avant les tests de bout en bout.

### Bus mémoire ARM multi-régions (mise à jour)

- Le bus ARM accepte une région primaire et jusqu'à deux banques additionnelles, avec bases d'adresses virtuelles distinctes, vérification des chevauchements hôte/invité et permissions lecture/écriture par région.
- Le test de trois régions indépendantes (Code lecture seule, ROData lecture seule, Data modifiable) a réussi dans les workflows CI 51189387541 et 51189406062.
- Le pont `ThreeDsxArmMemoryView` relie les segments 3DSX déjà chargés au bus. Il valide les bases alignées, les plages virtuelles et le non-chevauchement des tampons hôtes avant d'exposer une vue mémoire. Le workflow 51189997049 a réussi le test du pont et de l'exécution d'une instruction A32 depuis le segment Code, puis la compilation et l'artefact APK Debug.
- Les workflows 51189927306 et 51189978593 ont échoué à l'édition de liens à cause de dépendances natives absentes dans leur commande de test; la commande CI a été corrigée dans les commits suivants. Le workflow 51189997049 a ensuite passé le test du pont.
- Le test complet sur image 3DSX synthétique (inspection, chargement, relocations, BSS, mapping et exécution d'une instruction A32) a réussi dans le workflow 51190456826; le workflow documentaire 51190511710 a également réussi. Il reste un test synthétique unitaire, pas un lancement de homebrew.
- Cette évolution fournit une primitive de mapping bornée; elle ne réalise pas encore un mapping officiel de l'espace mémoire Nintendo 3DS, une MMU, une protection par pages ni un environnement système de titre.

## Limites matérielles

La cible Android de référence est un appareil ARM 32 bits avec 2 Go de RAM. Cette contrainte impose des mesures sur appareil réel. Elle ne permet pas, à elle seule, de conclure qu'une émulation 3DS complète sera suffisamment rapide ou compatible.

## Plan du premier test de jeu (nouveau jalon)

Le premier essai doit être préparé comme un jalon distinct : il ne sera pas confondu avec les tests unitaires ARM ni avec la simple compilation de l'APK.

### État préalable constaté

- L'application Android affiche encore explicitement « aucune émulation de jeu pour le moment » dans `MainActivity`.
- Le seul chargeur identifié (`arm_raw_program_loader.h`) copie un programme ARM brut de test dans une mémoire fournie par l'appelant. Son commentaire précise qu'il ne parse pas un exécutable 3DS.
- Un inspecteur de métadonnées 3DSX, un chargeur de segments borné et un premier processeur de relocations ont été ajoutés. Le chargeur copie Code/ROData/Data vers des tampons fournis par l'appelant et initialise la queue BSS à zéro. Le workflow CI 51188041422 a réussi après correction des tampons du test de relocation : tests de l'inspecteur, du chargeur et des relocations réussis, compilation de l'APK Debug et téléversement de l'artefact réussis. Cet artefact CI n'est pas encore le paquet de test utilisateur : le processeur ne gère que les deux premières catégories standard de relocation et aucune exécution homebrew n'a été validée. Le parseur NCCH/NCSD et la chaîne de démarrage restent absents.
- Le compositeur double écran et les modules GPU actuels sont des fondations/prototypes, pas une implémentation complète du GPU PICA200.

### Jalons obligatoires avant un premier jeu 3DS

1. Définir un format de test légal et reproductible, sans firmware, clés ni jeu commercial distribués par le projet.
2. Ajouter la sélection de fichier Android et une détection de format qui refuse clairement les fichiers non pris en charge.
3. Implémenter et tester le chargement du format homebrew retenu, avec validation des tailles, adresses, segments et points d'entrée.
4. Fournir l'environnement d'exécution requis : mémoire, exceptions, interruptions, entrées et services système minimaux explicitement documentés.
5. Relier le programme chargé au CPU ARM9/ARM11 et à un chemin graphique réellement alimenté par le programme, sans afficher un aperçu synthétique comme s'il s'agissait du jeu.
6. Réaliser un test sur appareil Android 32 bits avec un homebrew que l'utilisateur est autorisé à utiliser; enregistrer le nom/version du test, les étapes, les journaux, le résultat et les limites.

### État du chargeur 3DSX (mise à jour)
- Inspection de l'en-tête et validation des bornes : présente.
- Copie des segments Code, ROData et Data vers des tampons bornés : implémentée; BSS initialisée à zéro.
- Validation de toutes les capacités de sortie avant la première écriture : implémentée.
- Un premier processeur de relocations absolues et relatives a été ajouté dans `three_dsx_relocation.h`. Il valide d'abord toutes les entrées, puis applique les modifications dans un second passage. Il contrôle les limites des segments, les bases virtuelles alignées sur 4 Kio, les chevauchements mémoire et les types de relocation pris en charge. Les tests natifs correspondants ont réussi dans le workflow CI 51188041422, tout comme la compilation et le téléversement de l'APK Debug. Les champs de relocation additionnels sont seulement bornés puis ignorés; les règles exactes et l'intégration complète restent à vérifier.
- Alignement des segments, espace d'adressage 3DS, point d'entrée exécutable et environnement système : non implémentés.
- Le chargeur exige des tampons de destination distincts et non chevauchants, fournis par l'appelant. L'application des relocations est une étape séparée, appelée après la copie des segments. Les tables additionnelles au-delà des deux tables standard sont bornées et ignorées, pas interprétées. Aucun processus 3DS ni environnement système n'est créé; aucune exécution de homebrew n'est revendiquée à ce stade.

### Critères de réussite du premier essai

- Le fichier est reconnu ou rejeté avec un motif explicite.
- Le programme démarre depuis son point d'entrée attendu et exécute des instructions observables.
- L'affichage et les entrées proviennent de l'exécution du programme, et non d'une image de démonstration codée en dur.
- Aucun crash ni corruption mémoire pendant le scénario défini; les performances sont mesurées sur l'appareil cible.
- Le rapport distingue « programme homebrew de test démarré » de « compatibilité générale des jeux 3DS ».

**État actuel : non prêt pour un test de jeu 3DS.** Le jalon est ajouté à la feuille de route, mais aucun jeu n'a été lancé et aucun parseur/chargeur de titre 3DS n'est présent dans l'état de code inspecté. Le premier test doit attendre la mise en place et la validation de ces composants.