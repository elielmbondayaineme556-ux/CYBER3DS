# CYBER3DS 0.14.0-dev — primitives arithmétiques ARM

## Objectif
Ajouter des opérations arithmétiques pures pour addition et soustraction avec retenue.

## Contrats
- Calcul sur des entiers non signés de 32 bits.
- Retourner le résultat, Carry et Overflow.
- Addition : Carry indique le dépassement non signé sur 32 bits.
- Soustraction : utiliser la convention ARM A + NOT(B) + CarryIn ; Carry indique l'absence d'emprunt.
- Overflow représente le dépassement signé en complément à deux.
- Aucun accès ni changement de l'état CPU.

## Validation
Tester les cas ordinaires, les retenues, les emprunts et les limites signées.

## Limites
Ce module ne décode ni n'exécute d'instruction. Aucun jeu 3DS n'est pris en charge à cette étape.
