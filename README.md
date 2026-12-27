# CYBER3DS

**CYBER3DS** est un projet expérimental d'application Android et de moteur d'émulation Nintendo 3DS original.

> **État réel au 27 décembre 2026 :** prototype natif en développement. Le projet possède des fondations CPU ARM/Thumb, mémoire, chargement de conteneurs, rendu logiciel et exécution CXI ARM11 bornée en tranches reprenables. La compilation Android de débogage a réussi sur la branche ci-dessous. Il ne constitue pas encore un émulateur 3DS complet et aucun jeu commercial 3DS n'a été confirmé comme exécuté.

## État de la branche de développement

Branche : `cyber3ds-1.04.0-tcm-boundaries`  
Commit vérifié : `84345b2f9dcaa60c801fc9eee89583e1a0692648`

Au commit indiqué, les tests de régression associés et la compilation Android de débogage ont réussi. La dernière exécution de compilation a terminé avec succès (123 étapes de workflow, aucune étape en échec) :
- validation des fondations de chargement des titres et conteneurs ;
- validation des fondations graphiques logicielles ;
- validation des fondations du pont de services système ;
- compilation de l'APK Android de débogage.

Ces résultats prouvent que les tests concernés et la compilation ont réussi. Ils ne prouvent ni le lancement d'un jeu 3DS, ni la compatibilité avec MHG ou Pokémon Y, ni les performances sur le téléphone cible.

- [Commit de l'exécution CXI ARM11 en tranches bornées](https://github.com/elielmbondayaineme556-ux/CYBER3DS/commit/84345b2f9dcaa60c801fc9eee89583e1a0692648)
- [Compilation Android réussie — run 52125353930](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/52125353930)

L'APK produite est une **version de débogage expérimentale**. L'archive contient `lib/armeabi-v7a/libcyber3ds_core.so` (ARM 32 bits). Cela confirme l'architecture du paquet, pas son installation ni son fonctionnement sur l'appareil cible.

## Vérifications du prototype ARM

Pour le commit `8417f98e78570f60f3167b1f75e1257c7a5a60d4`, les 21 contrôles de régression observés ont réussi. La [compilation Android](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/52115281356) était encore en cours lors de la vérification. Ces résultats ne valident pas le lancement d’un jeu commercial. La prochaine priorité est l’intégration de la boucle d’exécution et des services système, puis un essai homebrew reproductible.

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
