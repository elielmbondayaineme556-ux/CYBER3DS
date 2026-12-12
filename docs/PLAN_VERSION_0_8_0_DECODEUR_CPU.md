# CYBER3DS 0.8.0 — conception du décodeur CPU

## Statut
Document de conception uniquement. Aucun décodeur exécutable n'est ajouté dans cette étape. La version 0.7.0-dev doit d'abord être installée et testée sur l'appareil cible.

## Objectif
Définir une interface de décodage déterministe qui transforme un mot d'instruction ARM en description structurée, sans exécuter l'instruction et sans modifier l'état CPU.

## Architecture proposée
- `InstructionWord` : valeur brute de 32 bits.
- `CpuMode` : mode d'instruction explicitement fourni par l'appelant.
- `DecodedInstruction` : catégorie, registres concernés, immédiat éventuel, condition et indicateurs de validité.
- `DecodeResult` : résultat valide, instruction non prise en charge ou encodage invalide.
- `ArmDecoder` : fonction pure de décodage, sans allocation dynamique ni accès Android.

## Séparation indispensable
1. Décodage : interpréter la forme binaire et produire une description.
2. Exécution : appliquer les effets d'une instruction à l'état CPU — hors périmètre de ce document.
3. Mémoire : contrôler séparément les accès et les plages autorisées.
4. Ordonnancement : gérer séparément les deux processeurs et leurs interactions — hors périmètre initial.

## Périmètre initial proposé
- Commencer par un sous-ensemble documenté d'encodages ARM en mode ARM.
- Rejeter explicitement les encodages inconnus ou non pris en charge.
- Ne pas prétendre couvrir Thumb, les extensions, les instructions privilégiées ou l'ensemble ARM9/ARM11.
- Ne pas charger de ROM ni de fichiers système pour les tests du décodeur.

## Tests requis avant toute intégration
- Cas connus avec résultats attendus documentés.
- Encodages invalides et limites de champs.
- Vérification qu'un même mot produit toujours le même résultat.
- Tests sans allocation dynamique dans le chemin critique.
- Compilation native hôte et Android armeabi-v7a.
- Mesure du temps de décodage et de la mémoire utilisée sur l'appareil cible.

## Critères de décision
La phase ne progresse que si les tests sont reproductibles, les limites du sous-ensemble sont explicites et l'impact sur les performances est acceptable. Un décodeur qui réussit ces tests ne constitue pas à lui seul un émulateur 3DS.

## Contraintes matérielles
L'appareil cible rapporté est un Android ARMv7 32 bits avec 2 Go de RAM. La compatibilité complète 3DS ne peut pas être promise ; elle doit être évaluée par étapes et peut être impossible sur ce matériel.

## Porte de validation
- [ ] CYBER3DS 0.7.0-dev installé.
- [ ] Démarrage et interface vérifiés.
- [ ] Version affichée confirmée.
- [ ] Diagnostics mémoire et GPU vérifiés.
- [ ] Décision de poursuivre documentée avant le premier code de décodage.
