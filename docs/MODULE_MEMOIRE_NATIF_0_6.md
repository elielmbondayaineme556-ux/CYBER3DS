# CYBER3DS — module mémoire natif 0.6.0-dev

## Objectif
Introduire une comptabilité mémoire native bornée, sans allocation dynamique dans le gestionnaire lui-même.

## Interface
- `MemoryBudget(limitBytes)` définit une limite fournie par l'appelant.
- `tryReserve(bytes)` accepte une réservation comptable uniquement si elle tient dans le budget.
- `release(bytes)` libère une réservation comptable sans permettre un compteur négatif.
- Les accesseurs exposent la limite, le total réservé et le disponible.

## Limite importante du prototype
Le budget provisoire de 16 Mio est une valeur de démonstration, pas une mesure de la RAM libre du téléphone et pas une allocation réelle de 16 Mio. Le gestionnaire ne réserve pas de mémoire système et n'est pas encore utilisé par un moteur d'émulation.

Le module n'est pas encore synchronisé pour des accès concurrents. Avant de l'utiliser depuis plusieurs threads, il faudra ajouter une stratégie de synchronisation et des tests de concurrence.

## Validation attendue
1. Compilation C++ avec avertissements traités comme erreurs.
2. Vérifier que la réservation de zéro et d'une quantité inférieure à la limite est acceptée.
3. Vérifier qu'une réservation dépassant le disponible est refusée.
4. Vérifier que libérer plus que le réservé remet le compteur à zéro sans débordement.
5. Vérifier que l'écran Android affiche l'état du gestionnaire.

Aucune de ces vérifications ne démontre encore la compatibilité avec des jeux Nintendo 3DS.
