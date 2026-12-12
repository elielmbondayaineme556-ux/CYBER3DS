# CYBER3DS — Architecture du moteur 0.6.0

## Statut

Document de conception. La version 0.5.0 est une fondation Android avec une bibliothèque native JNI minimale. Elle ne contient pas encore d'émulateur 3DS et ne lance aucun jeu.

## Objectif de la 0.6.0

Poser une architecture C++ modulaire, testable et adaptée à une cible Android ARM 32 bits à ressources limitées. Cette étape ne promet pas que l'émulation 3DS complète sera possible sur le téléphone cible.

## Modules proposés

- **Platform Android** : collecte des informations système et gestion du cycle de vie de l'application.
- **Core** : point d'entrée C++ du moteur, initialisation, arrêt et rapport de capacités.
- **Memory** : suivi des allocations et limites configurables; aucune réservation massive au démarrage.
- **CPU interface** : interface abstraite pour une future étude d'émulation CPU; aucun interpréteur ARM11 n'est inclus à ce stade.
- **Graphics interface** : interface de capacités graphiques OpenGL ES; aucun rendu 3DS n'est inclus à ce stade.
- **Diagnostics** : journalisation des erreurs et mesures de temps sans tests lourds automatiques au lancement.

## Contraintes de conception

1. Ne pas lancer de test GPU automatiquement à l'ouverture.
2. Éviter les allocations importantes et les tâches coûteuses sur le thread UI.
3. Vérifier les erreurs JNI et les échecs d'initialisation.
4. Garder la compilation compatible avec l'ABI `armeabi-v7a` configurée dans le projet.
5. Ne jamais déclarer un jeu compatible sans test reproductible.
6. Ne pas intégrer de BIOS, firmware, clés ou jeux protégés par droit d'auteur. Les utilisateurs doivent fournir uniquement des fichiers qu'ils sont légalement autorisés à utiliser.

## Étapes de réalisation proposées

1. Définir des structures C++ stables pour l'état du moteur et ses capacités.
2. Exposer via JNI une fonction de diagnostic du noyau.
3. Ajouter des tests unitaires natifs pour les fonctions indépendantes d'Android.
4. Mesurer l'empreinte mémoire et le temps d'initialisation sur appareil réel.
5. Décider, à partir des mesures, si une étude d'émulation CPU/3DS plus approfondie est raisonnable.

## Critères d'acceptation

- L'application démarre sans ralentissement notable.
- Le noyau natif répond au diagnostic JNI ou renvoie une erreur explicite.
- Aucun test graphique ne démarre sans action de l'utilisateur.
- Les erreurs d'initialisation sont rapportées sans faire planter l'application.
- Les limites matérielles restent clairement affichées.

## Risques connus

Le téléphone cible précédemment diagnostiqué utilise un processeur ARM Cortex-A7 32 bits et 2 Go de RAM. La puissance CPU, la mémoire disponible et la compatibilité des API graphiques constituent des risques majeurs. Une architecture modulaire ne supprime pas ces limites. La faisabilité d'une émulation 3DS utilisable doit être démontrée expérimentalement avant tout engagement.
