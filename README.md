# CYBER3DS

**CYBER3DS** est un projet expérimental d'application Android et de moteur d'émulation Nintendo 3DS original.

> **État réel au 26 décembre 2026 :** prototype natif en développement. Le projet possède des fondations CPU ARM/Thumb, mémoire, chargement de conteneurs et rendu logiciel, ainsi que des tests automatisés. Il ne constitue pas encore un émulateur 3DS complet et aucun jeu commercial 3DS n'a été confirmé comme exécuté.

## État de la branche de développement

Branche : `cyber3ds-1.01.0-arm-arithmetic-ops`  
Commit vérifié : `d74d4131725af105a82684d250ec82acd60215ae`

Au commit indiqué, la porte CI « Parallel compatibility gate » et la compilation Android de débogage ont réussi :
- validation des fondations de chargement des titres et conteneurs ;
- validation des fondations graphiques logicielles ;
- validation des fondations du pont de services système ;
- compilation de l'APK Android de débogage.

Ces résultats prouvent que les tests concernés et la compilation ont réussi. Ils ne prouvent ni le lancement d'un jeu 3DS, ni la compatibilité avec MHG ou Pokémon Y, ni les performances sur le téléphone cible.

- [Porte de compatibilité parallèle](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51868434391)
- [Compilation Android de prototype](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51868434446)

L'APK produite est une **version de débogage expérimentale**, pas une version jouable garantie.

## Mise à jour de validation — commit 970a197

Les 21 workflows associés à ce commit ont terminé leurs tests avec succès ou atteint l'étape de nettoyage après compilation. Le workflow Android a réussi la compilation et l'envoi de l'artefact `CYBER3DS-debug-apk`.

- [Compilation et APK de débogage](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51950050153)
- [Tests de compatibilité parallèle](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51950050211)
- [Tests de l'étape 8 du planificateur ARM](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51950050100)

Ces résultats concernent les tests automatisés du prototype, pas l'exécution d'un jeu commercial. L'APK de débogage n'est pas une version jouable garantie.

## Validation du commit 030583f

Les exécutions GitHub Actions déclenchées pour ce commit ont réussi, notamment :

- [Régression des étapes ARM](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51961340341)
- [Régression Thumb](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51961340162)
- [Compatibilité du planificateur ARM](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51961340222)
- [Porte de compatibilité parallèle](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51961340275)
- [Compilation Android de prototype](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51961340356)

Les contrôles de permission d'exécution ajoutés aux lectures d'instructions ARM9 restent une politique expérimentale optionnelle. Ils ne constituent pas une émulation complète de la mémoire ou des exceptions matérielles. Prochaine priorité : définir et tester le traitement des défauts de lecture d'instruction sans confondre les causes de rejet.

## Composants et limites connus

- **CPU :** sous-ensemble d'instructions ARM/Thumb et exécution bornée ; ce n'est pas une implémentation complète de l'ARM11.
- **Chargement CXI :** validation de la disposition mémoire et préparation de segments non compressés dans des tampons fournis par l'appelant. Le mappage mémoire invité et la création complète d'un processus ne sont pas encore réalisés. Le segment `.code` compressé est explicitement non pris en charge par le planificateur actuel.
- **Graphismes :** banque de registres bornée et fondations de rendu logiciel ; pas d'émulation complète du GPU PICA200.
- **Services système :** interfaces et ponts expérimentaux ; la compatibilité complète des services 3DS reste à construire.
- **Jeux :** aucun lancement réel de jeu 3DS n'est actuellement validé.

Les huit étapes ARM ne doivent pas être déclarées terminées tant que chacune n'a pas son implémentation, ses tests et sa validation.

## Prochaines priorités techniques

1. Consolider le chargement des titres et traiter explicitement les variantes de conteneurs prises en charge.
2. Étendre le chargement des images CXI sans écriture partielle en cas d'erreur et préparer une gestion mémoire invitée contrôlée.
3. Étendre progressivement l'exécution ARM/Thumb avec des tests unitaires ciblés.
4. Relier les services système aux requêtes du processeur invité.
5. Relier les commandes graphiques au rendu logiciel et compléter les tests de cohérence.
6. Valider d'abord un programme homebrew légal et simple, puis seulement étudier la compatibilité de jeux commerciaux que l'utilisateur est autorisé à utiliser.
7. Tester les performances, la mémoire et la stabilité sur l'appareil Android 32 bits.
8. Produire une APK de test après validation des composants retenus.

## Appareil cible et faisabilité

Le téléphone cible indiqué est un itel A669W sous Android 14, ARMv7 / `armeabi-v7a` (32 bits), UNISOC SC7731E / Cortex-A7 et 2 Go de RAM. Ces contraintes rendent l'émulation 3DS particulièrement difficile. Il n'est pas possible de garantir que MHG ou Pokémon Y pourra fonctionner sur cet appareil ; cela devra être établi par des essais réels.

## Utilisation légale

Le dépôt ne distribue pas de jeux, de micrologiciels, de clés ni de données système protégés. Les tests doivent utiliser des fichiers homebrew ou des données que l'utilisateur est légalement autorisé à utiliser. Les licences des composants tiers doivent être respectées.

## Documents techniques

- [Étude préalable de faisabilité 3DS — version 0.4](docs/ETUDE_FAISABILITE_3DS_0_4.md)
- [Architecture initiale du moteur CYBER3DS — version 0.5](docs/ARCHITECTURE_MOTEUR_CYBER3DS_0_5.md)

## Principe de développement

Chaque fonction doit être annoncée comme disponible uniquement après un test reproductible. Une compilation réussie, un test unitaire isolé ou l'installation de l'APK ne suffisent pas à prouver l'émulation d'un jeu.
