# CYBER3DS 0.10.0-dev — Plan du moteur d'exécution

## Objectif

Définir une frontière testable entre le décodeur ARM A32 limité existant et un futur interpréteur. Cette version est une étape de conception et de validation ; elle n'active pas encore l'exécution d'instructions ARM ni la compatibilité avec les jeux 3DS.

## État de départ vérifié

- Le décodeur reconnaît un sous-ensemble d'instructions ARM A32 de traitement de données.
- Le décodeur retourne une structure décodée et ne modifie aucun registre.
- Le module CPU actuel gère uniquement son cycle de vie de diagnostic.
- Aucun cœur ARM9/ARM11 complet, ordonnanceur 3DS, GPU 3DS ou lancement de jeu n'est implémenté.

## Architecture proposée

1. **État CPU isolé** : registres généraux, compteur ordinal et registres d'état, avec tailles et invariants explicitement définis.
2. **Décodage sans effet de bord** : conserver le décodeur comme composant pur ; une instruction inconnue doit être rejetée sans modifier l'état.
3. **Évaluation des conditions** : traiter séparément les conditions ARM et tester les cas vrais/faux.
4. **Exécution bornée** : commencer plus tard par une seule opération arithmétique/logique à la fois, après validation de ses champs et de ses effets sur les drapeaux.
5. **Mémoire contrôlée** : toutes les lectures/écritures passent par une interface mémoire vérifiant les limites ; aucune adresse invalide ne doit provoquer d'accès hors limites.
6. **Tests déterministes** : vérifier état avant/après, drapeaux, PC, rejets, et absence de modification en cas d'erreur.

## Conditions d'acceptation avant toute exécution

- Tests unitaires indépendants pour chaque opération prise en charge.
- Tests des conditions ARM et des drapeaux N, Z, C et V.
- Tests des débordements et des limites mémoire.
- Aucun comportement indéfini ni avertissement C++ avec les options strictes du projet.
- Compilation Android armeabi-v7a réussie.
- Mesures de performances et mémoire sur appareil réel avant d'élargir le périmètre.

## Hors périmètre

Cette étape ne prétend pas fournir un émulateur 3DS fonctionnel. Elle n'ajoute aucun firmware, clé, BIOS ou jeu. Les fichiers système et jeux doivent être obtenus légalement par l'utilisateur.

## Décision technique

Ne pas fusionner cette branche dans `main` ni dans la branche stable. Ne pas augmenter le numéro de version Android tant qu'un changement logiciel testable n'est pas intégré. La prochaine implémentation doit être petite, réversible et couverte par des tests.
