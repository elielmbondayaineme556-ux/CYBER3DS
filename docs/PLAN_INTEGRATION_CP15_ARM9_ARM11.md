# Plan d'intégration CP15 — CYBER3DS

Statut : **premier sous-ensemble CP15 implémenté ; validation CI en attente**.

## 1. État vérifié du code

Sur la branche `cyber3ds-1.01.0-arm-arithmetic-ops`, le code comprend maintenant :

- `arm_cp15_decoder.*` : reconnaissance des transferts A32 MRC/MCR vers p15 et extraction des champs.
- `arm_cp15_state.h` : banques d'état séparées ARM946E-S et ARM11 MPCore.
- `arm_cp15_execution.*` : lecture limitée de registres en lecture seule.
- `arm_unified_step.cpp` : dispatch CP15 après évaluation de la condition ARM.
- `arm_unified_step_test.cpp` : tests de lecture, privilèges et rejets.

## 2. Sous-ensemble actuellement modélisé

### ARM946E-S / ARM9

- Lecture du registre ID CP15 c0,c0 avec opcode2 autre que 1 ou 2.
- La valeur de l'ID doit être fournie explicitement par la configuration de la machine.
- Cache Type (opcode2=1), TCM Size (opcode2=2), registres de contrôle, protection et opérations de cache restent non implémentés.

### ARM11 MPCore

- Lecture du Main ID Register : c0,c0,0.
- Lecture du TLB Type Register : c0,c0,3.
- Les deux valeurs doivent être fournies explicitement par la configuration de la machine.
- Registre de contrôle c1, MMU, TLB opérationnel, fautes, caches et autres registres restent non implémentés.

Les banques de registres ARM9 et ARM11 sont séparées. Les valeurs de registres dépendant de l'implémentation ne sont pas inventées par le moteur.

## 3. Contrôles et limites

- Condition A32 échouée : l'instruction est ignorée sans modifier les registres.
- Mode utilisateur : accès CP15 refusé.
- MCR vers les registres d'identité en lecture seule : refusé.
- Sélecteur non pris en charge ou valeur non configurée : résultat explicite, sans mutation.
- Le chemin d'exception Undefined n'est pas encore intégré à ce sous-ensemble : le refus ne doit pas être confondu avec une entrée complète dans l'exception ARM.

## 4. Tests et validation

Le workflow `.github/workflows/cp15-decoder-regression.yml` compile le décodeur et le dispatcher unifié avec les sources ARM, puis exécute les tests.

Dernier commit portant ces changements : `54129265df078c6a6acc6fd0b4041b55e321c734`.

Dernière exécution observée : run `51929268850`, statut **queued**. Aucun résultat vert ne peut encore être annoncé.

## 5. Étapes restantes

1. Obtenir une validation CI complète du sous-ensemble CP15 actuel.
2. Définir une configuration machine fiable pour les valeurs d'identification et de TLB.
3. Modéliser séparément les registres de contrôle ARM946E-S et ARM11 MPCore.
4. Implémenter les effets de MMU, protection, TLB et caches, chacun avec ses propres tests.
5. Ajouter l'entrée d'exception correcte pour les accès non autorisés et les instructions non prises en charge.
6. Vérifier la compilation Android armeabi-v7a et tester sur l'appareil cible.

## 6. Critère d'acceptation

Le sous-ensemble actuel ne prouve pas que la MMU ou les caches sont fonctionnels. Même après validation CI, cela ne prouvera pas la compatibilité d'un jeu 3DS. Les services système, le GPU, le chargement des exécutables et les autres dépendances du jeu devront encore être validés séparément.
