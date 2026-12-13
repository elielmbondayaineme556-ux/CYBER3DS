# CYBER3DS 0.31.0-dev — fondation de l’état Thumb

## Objectif
Préparer proprement la représentation de l’état d’exécution ARM A32/Thumb en exposant le bit CPSR.T (bit 5).

## Changements
- Ajout de `ArmInstructionSetState` avec les états `kA32` et `kThumb`.
- Ajout de `readArmInstructionSetState` et `writeArmInstructionSetState`.
- Les helpers ne modifient que CPSR.T et préservent les autres bits CPSR.
- Ajout de tests natifs pour l’état initial A32, le passage logique vers Thumb, le retour logique vers A32 et la préservation des autres bits.

## Limites explicites
Cette version ne réalise pas de bascule CPU complète, ne modifie pas le PC, n’aligne pas les adresses, ne décode ni n’exécute d’instruction Thumb. Le pipeline d’exécution existant reste A32 uniquement. Le bit d’état est une fondation de représentation, pas une compatibilité Thumb utilisable.

## Étape suivante envisagée
Concevoir et tester séparément le fetch d’instructions Thumb de 16 bits, avant toute intégration dans le pipeline. Toute évolution restera bornée et testée.
