# Audit CP15 et MMU — CYBER3DS

Date de l'audit : 2026-12-25
Branche examinée : `cyber3ds-1.01.0-arm-arithmetic-ops`
Commit de référence : `212b55add6fda2a814170de51e15385f0a13c5d5`

## Conclusion

**CP15/MMU n'est pas implémenté comme sous-système exécutable dans l'état examiné.** Les profils CPU déclarent l'identité architecturale ARM946E-S / ARMv5TE pour ARM9 et ARM11 MPCore / ARMv6K pour ARM11, mais le commentaire du profil précise que cette identité ne garantit pas l'implémentation de la MMU, des caches ou du coprocesseur.

## Éléments vérifiés

- `app/src/main/cpp/arm_cpu_profile.h` décrit les deux profils architecturaux et indique explicitement que les fonctions MMU/cache/coprocesseur ne sont pas garanties.
- `app/src/main/cpp/CMakeLists.txt` ne compile aucun module CP15, MMU, TLB ou cache dédié.
- L'arbre de la branche ne contient aucun fichier nommé pour CP15, MMU, TLB ou coprocesseur.
- Les recherches de code pour `CP15`, `MRC MCR`, `TTBR DACR TLB` et `coprocessor 15` n'ont retourné aucun résultat dans le dépôt indexé.
- `ArmMemoryBus` fournit une mémoire de test bornée avec banques et permissions lecture/écriture. Son commentaire ne la présente pas comme une carte matérielle Nintendo 3DS.

Ces constats ne prouvent pas qu'aucune référence isolée à ces notions n'existe dans la documentation; ils établissent qu'aucun sous-système CP15/MMU dédié n'a été trouvé dans le code natif compilé.

## Travail requis avant toute revendication de support

1. Définir séparément les registres CP15 et les opérations de coprocesseur pertinentes pour ARM946E-S et ARM11 MPCore, en s'appuyant sur les manuels d'architecture et les références matérielles légitimes.
2. Décoder et exécuter les instructions de transfert vers/depuis le coprocesseur (notamment MRC/MCR) avec validation des encodages, cibles CPU et accès non pris en charge.
3. Implémenter les effets architecturaux documentés des registres de contrôle, identification, permissions et traduction, sans supposer que les deux processeurs partagent le même comportement.
4. Ajouter une MMU/TLB uniquement après avoir défini les formats de tables, les domaines/permissions, les défauts de traduction et les effets sur les accès instruction/données.
5. Définir l'invalidation et les interactions caches/bus; ne pas confondre registres CP15 présents et mémoire virtuelle fonctionnelle.
6. Écrire des tests natifs ciblés par profil : lectures/écritures de registres, encodages invalides, permissions, traductions, défauts, invalidations et isolation ARM9/ARM11.
7. Intégrer au chemin d'exécution et au bus seulement après réussite des tests unitaires, puis valider sur des scénarios reproductibles.

## Statut

- Profils architecturaux ARM9/ARM11 : présents.
- Bus mémoire borné de test : présent.
- Instructions CP15 MRC/MCR : non trouvées dans le chemin d'exécution examiné.
- Sous-système CP15 : non trouvé.
- MMU/TLB et traduction d'adresses : non trouvées comme sous-systèmes.
- Validation matérielle 3DS et compatibilité de jeux : non démontrées.

La prochaine modification de code doit commencer par une spécification testable du modèle CP15 propre à chaque cible. Ce document d'audit n'ajoute aucune fonctionnalité d'émulation.
