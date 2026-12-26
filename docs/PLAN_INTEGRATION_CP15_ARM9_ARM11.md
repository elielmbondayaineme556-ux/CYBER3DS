# Plan d'intégration CP15 — CYBER3DS

Statut : **sous-ensemble CP15 en lecture seule implémenté ; CI du dernier commit en attente**.

## 1. Sous-ensemble présent

Le décodeur A32 MRC/MCR p15 est relié au dispatcher ARM unifié. Les banques de registres sont distinctes pour ARM946E-S et ARM11 MPCore.

### ARM946E-S / ARM9

Lectures prises en charge dans c0,c0 :
- opcode2=0 ou 3 à 7 : ID Code
- opcode2=1 : Cache Type
- opcode2=2 : TCM Size

### ARM11 MPCore

Lectures prises en charge dans c0,c0 :
- opcode2=0 : Main ID
- opcode2=1 : Cache Type
- opcode2=3 : TLB Type

Toutes ces valeurs sont injectées explicitement par la configuration de la machine. Le cœur CPU ne fabrique pas de caractéristiques matérielles.

### Registres de contrôle c1

La lecture MRC de c1,c0,0 est prise en charge pour les deux cibles, avec des valeurs configurées indépendamment. Les tests couvrent les deux chemins.

Les bits c1 ne produisent pas encore leurs effets architecturaux : caches/TCM, unité de protection ARM9, MMU ARM11, endianness et vecteurs d'exception restent inactifs dans ce sous-ensemble. Les écritures MCR restent volontairement refusées tant que les masques, valeurs de reset et effets exacts ne sont pas établis pour la configuration matérielle 3DS visée.

## 2. Contrôles et limites d'exécution

- L'évaluation de la condition A32 précède l'exécution CP15.
- Les accès depuis le mode utilisateur sont refusés.
- Les écritures MCR sont refusées.
- Les sélecteurs non implémentés et les registres non configurés renvoient un statut explicite.
- Les sélecteurs ARM946E-S non documentés ne sont pas traités comme des alias du registre ID.
- Le chemin complet d'exception Undefined n'est pas encore intégré.

## 3. Tests et validation

Le test de dispatch couvre les lectures ARM9 ID/Cache Type/TCM Size/Control et ARM11 Main ID/Cache Type/TLB Type/Control, ainsi que les accès non privilégiés, les écritures interdites et les sélecteurs non pris en charge.

Workflow : `.github/workflows/cp15-decoder-regression.yml`.

Dernier commit de code : `d87556e4c2bc6c087495020f969b4a16a72c1d11` (« Allow documented c0 opcode2 selectors alongside c1 control reads »). Exécution CI : [run 51929740251](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51929740251), état observé : **queued** ; aucun succès de test n'est revendiqué.

## 4. Travail restant

1. Obtenir un résultat CI vert sur le dernier commit et corriger toute régression.
2. Relier les valeurs CP15 à une configuration matérielle 3DS documentée.
3. Établir les valeurs de reset et masques c1 exacts pour chaque cible matérielle avant d'ajouter MCR.
4. Implémenter séparément la protection ARM9, la MMU ARM11, les TLB, les fautes et les caches.
5. Ajouter le mécanisme d'exception Undefined et ses tests.
6. Vérifier la compilation Android `armeabi-v7a` et réaliser des essais sur appareil.

## 5. Limites du projet

Ce sous-ensemble CP15 n'est pas une MMU fonctionnelle, n'active pas les caches et ne prouve pas la compatibilité d'un jeu 3DS. Les services système, le GPU, l'audio et d'autres dépendances doivent encore être développés et testés. Aucune compatibilité avec Monster Hunter Generations n'est confirmée à ce stade.

## 6. Suivi du 26 décembre 2026

Pour le commit `1753ac9`, les 19 autres workflows observés ont réussi ; les workflows Android prototype build (51959479633) et Parallel compatibility gate (51959479809) étaient encore en cours lors de la vérification. Ces résultats ne valident pas une émulation complète.

Prochaine tâche : établir les valeurs matérielles documentées et les effets des écritures CP15 avant d'activer MCR. Ne pas assimiler les lectures de registres à une MMU fonctionnelle.

## 7. Vérification du commit 4703184

Le 26 décembre 2026, la régression CP15 (run 51959701992) et 20 autres workflows ont terminé avec succès. La compilation Android (51959701314) et la porte de compatibilité parallèle (51959701344) étaient encore en cours au moment de la vérification. Ces résultats ne démontrent pas la compatibilité d'un jeu commercial.

## 8. Résultat final de la CI du commit 4703184

- [Compilation Android](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51959701314) : terminée avec succès.
- [Compatibilité parallèle](https://github.com/elielmbondayaineme556-ux/CYBER3DS/actions/runs/51959701344) : terminée avec succès.

Ces résultats concernent le commit indiqué, pas les modifications ultérieures. Ils ne constituent pas une validation sur téléphone ni une preuve de fonctionnement d'un jeu. La MMU et les écritures CP15 restent à implémenter et à valider.

## 9. Prochaine tranche : contrat de gestion mémoire

Avant de modifier le bus, séparer explicitement les responsabilités :

- ARM9 : protection mémoire propre au profil ARM946E-S, sans lui attribuer la MMU ARM11.
- ARM11 : traduction d'adresses et permissions propres au profil ARMv6K.
- Bus : accès physiques et limites des banques ; ne pas confondre erreur de bus et faute de traduction.
- CPU : propagation des fautes vers les exceptions appropriées, sans modifier les registres lors d'un accès refusé.

Critères de validation prévus : accès autorisé et refusé, limites de banques, isolation des deux profils, état CPU préservé en cas de faute, puis intégration avec le chemin d'exécution existant. Les valeurs de reset et les masques doivent être documentés avant toute activation des écritures CP15.

Ce contrat est une préparation de travail, pas une implémentation de la MMU. Aucun nouveau support de jeu n'est revendiqué.

## 10. Vérification des tests d'écriture CP15

Commit `e1c142a` : les tests de l'instruction MCR conditionnelle ignorée et de l'accès utilisateur refusé ont été ajoutés au test du dispatcher. La régression CP15 a réussi dans la CI. Les 20 autres workflows terminés ont également réussi ; la compilation Android et la porte de compatibilité parallèle étaient encore en cours lors de cette vérification.

La prochaine implémentation doit isoler la protection ARM9 de la traduction ARM11 et conserver l'état CPU en cas de faute. Les tests ci-dessus ne valident pas une MMU ni un jeu commercial.
