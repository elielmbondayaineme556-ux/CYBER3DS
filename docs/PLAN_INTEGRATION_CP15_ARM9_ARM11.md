# Plan d'intégration CP15 — CYBER3DS

Statut : spécification de travail, **aucune instruction CP15 n'est encore exécutée**.

## 1. État vérifié du code

Sur la branche `cyber3ds-1.01.0-arm-arithmetic-ops`, le commit audité est
`2b99811798c0e96717233988ef1be6bebd0fff10`.

- `arm_decoder.cpp` ne décode pas les opérations de coprocesseur.
- `arm_unified_step.cpp` ne possède pas de classe de dispatch CP15.
- `ArmCpuState` contient les registres généraux et le CPSR, mais aucun état CP15.
- `arm_cpu_profile.h` distingue ARM946E-S / ARMv5TE et ARM11 MPCore / ARMv6K.
- `CMakeLists.txt` ne compile aucun module CP15, MMU ou TLB.

## 2. Découpage proposé

### Étape A — reconnaissance d'instruction

Ajouter un décodeur CP15 séparé de celui des opérations arithmétiques. Il devra extraire et conserver les champs architecturaux de MRC/MCR, vérifier la condition A32 et rejeter explicitement les formes non prises en charge.

Le décodeur ne doit ni lire ni modifier des registres CP15.

### Étape B — modèle de registres par processeur

Créer des états distincts pour ARM9 et ARM11. Ne pas supposer que deux registres ayant des champs d'encodage semblables ont la même signification ou les mêmes effets.

Chaque registre pris en charge devra être documenté à partir de la documentation du processeur correspondant : encodage, accès autorisés, valeur de lecture, effet d'écriture et comportement des bits réservés.

Aucun registre ne doit être simulé avec une valeur arbitraire ou un comportement « succès » par défaut.

### Étape C — privilèges et exécution

Relier le module au dispatcher A32 après le contrôle de condition. Vérifier le mode processeur avant tout accès CP15. Un accès non autorisé ou non implémenté doit produire un résultat explicite et ne modifier ni les registres généraux, ni le CPSR, ni l'état CP15.

### Étape D — MMU et caches (travail séparé)

Ne pas déclarer la MMU fonctionnelle simplement parce que MRC/MCR sont décodées. La MMU nécessite notamment un modèle de traduction, les contrôles d'accès, les fautes, les TLB et les interactions avec le bus mémoire. Les caches et les effets de synchronisation doivent être traités séparément.

## 3. Tests obligatoires

1. Reconnaissance et extraction des champs MRC/MCR.
2. Encodages invalides ou non pris en charge rejetés.
3. Condition ARM échouée : aucun état modifié.
4. Mode non privilégié : aucun accès CP15 et aucun état modifié.
5. Profils ARM9 et ARM11 testés indépendamment.
6. Registre inconnu : résultat explicite, sans valeur inventée.
7. Intégration au dispatcher et compilation Android armeabi-v7a.

## 4. Critère d'acceptation

Le premier jalon CP15 sera considéré terminé uniquement lorsque le décodeur, le modèle minimal documenté, le contrôle de privilège, le dispatcher et les tests automatisés seront présents et validés par CI.

Ce jalon ne prouvera pas la compatibilité d'un jeu 3DS. La MMU complète, les services système, le GPU et les autres dépendances du jeu resteront à valider séparément.
