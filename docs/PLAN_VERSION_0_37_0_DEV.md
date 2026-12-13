# CYBER3DS — plan 0.37.0-dev

## Objectif
Relier le fetch Thumb-1 borné au décodeur/exécuteur déjà testé pour former une étape d'exécution élémentaire.

## Inclus
- Lecture d'un demi-mot Thumb depuis la mémoire de test bornée.
- Exécution des seules instructions Thumb-1 déjà prises en charge.
- Avancement du PC de deux octets uniquement après une exécution réussie.
- Aucun changement du PC en cas de fetch invalide ou d'instruction non prise en charge.
- Tests de réussite, encodage non pris en charge, état A32 et accès hors limites.

## Limites
Pas de branchement Thumb, pas d'accès mémoire de données Thumb, pas de pipeline, exceptions, MMU ou carte mémoire 3DS. Ce jalon ne constitue pas un émulateur 3DS fonctionnel.
