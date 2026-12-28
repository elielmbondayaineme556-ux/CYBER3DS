# CYBER3DS

CYBER3DS est un prototype expérimental d'émulateur Nintendo 3DS pour Android.

> **État vérifié au 27 décembre 2026 :** les fondations d'exécution ARM/Thumb, de chargement 3DSX/CXI lisible, de mémoire bornée et de registre de services expérimental sont en développement. Les tests de régression du registre de services sur le commit courant ont réussi, y compris la variante AddressSanitizer/UndefinedBehaviorSanitizer. La compilation Android du commit courant est encore en cours au dernier contrôle. Aucun jeu commercial n'a été confirmé comme lancé.

## Branche active

- Branche : `cyber3ds-1.04.0-tcm-boundaries`
- Dernier commit vérifié : `b38968672358189a882ed5198817eb2dbb74cfbc`
- [Historique des commits](https://github.com/elielmbondayaineme556-ux/CYBER3DS/commits/cyber3ds-1.04.0-tcm-boundaries)
- [Actions CI](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions)

## Test synthétique des deux écrans

Le bouton « Tester l’affichage 3DSX intégré » lance un programme synthétique intégré au prototype. Il sert à vérifier le chemin d’exécution et l’affichage de formes sur les deux écrans virtuels. Ce test ne valide pas le GPU PICA200 ni la compatibilité des jeux commerciaux. La disponibilité du nouvel APK dépend de la réussite de la compilation Android.

## Test rapide disponible dans l'application

L'écran d'accueil propose déjà **« Ouvrir un fichier 3DSX »**. Cette voie sert à faire un premier essai technique avec un homebrew 3DSX légal et compatible :

1. Ouvrir CYBER3DS et choisir « Ouvrir un fichier 3DSX ».
2. Sélectionner un fichier homebrew 3DSX de confiance.
3. Lire le rapport de validation, de préparation et d'exécution ARM.
4. Vérifier le résultat : sortie du programme, SVC non pris en charge, budget d'instructions atteint ou accès non pris en charge.

Ce test est un diagnostic d'exécution CPU bornée, **pas encore une session de jeu 3DS complète**. Un résultat « fichier valide » ne signifie pas que le programme fonctionne intégralement ou qu'il est rendu à l'écran.

## Limites importantes

- Le processeur ARM/Thumb ne couvre pas encore toute l'architecture ARM11.
- Le chargement CXI actuel vise des partitions déjà lisibles ; il ne réalise pas le déchiffrement.
- Le registre de services est une fondation expérimentale et ne constitue pas le gestionnaire de services Nintendo 3DS.
- Le noyau, les services système, l'IPC réel, le GPU PICA200 et la chaîne audio 3DS ne sont pas complets.
- Les jeux commerciaux CCI/CIA/CXI, dont Monster Hunter Generations, ne sont pas encore pris en charge de façon validée.

## Compatibilité matérielle visée

Le téléphone cible indiqué pour les essais est un itel A669W sous Android 14, ARMv7 / `armeabi-v7a`, avec 2 Go de RAM. Ces ressources rendent l'émulation 3DS exigeante. La compilation d'un APK ARM 32 bits ne garantit ni les performances ni la compatibilité d'un jeu.

## Prochaines étapes

1. Faire aboutir et vérifier la compilation Android du commit courant.
2. Exécuter un test homebrew 3DSX reproductible sur l'appareil cible.
3. Étendre les services système et leur liaison avec le processeur invité.
4. Compléter progressivement l'exécution ARM/Thumb et les accès mémoire.
5. Construire les fondations du GPU PICA200 et du rendu 3DS.
6. Refaire les tests de stabilité, mémoire et performances avant d'annoncer une compatibilité.

Les essais doivent utiliser des homebrews ou des fichiers que l'utilisateur est autorisé à utiliser. Le dépôt ne fournit pas de jeux, de clés, de micrologiciels ni de données système protégés.
