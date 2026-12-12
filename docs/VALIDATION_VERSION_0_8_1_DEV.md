# CYBER3DS 0.8.1-dev — durcissement du décodeur

## Changements
- Le décodeur ARM A32 rejette maintenant les encodages registre avec le bit réservé concerné activé.
- Vérification des champs fixes de MOV et CMP.
- Tests de régression ajoutés pour CMP et les encodages mal formés.

## Limites inchangées
Le décodeur ne couvre qu'un sous-ensemble de traitement de données ARM A32. Il n'exécute pas les instructions et ne constitue pas un cœur ARM9/ARM11 complet. Aucun jeu 3DS ne peut être lancé par cette version.

## Validation
- [ ] Tests natifs mémoire, cycle de vie CPU et décodeur réussis dans CI.
- [ ] APK Android construit.
- [ ] Installation sur l'appareil cible.
- [ ] Démarrage, diagnostics et test GPU vérifiés par l'utilisateur.
