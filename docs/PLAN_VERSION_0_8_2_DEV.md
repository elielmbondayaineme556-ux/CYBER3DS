# CYBER3DS 0.8.2-dev — optimisation du démarrage

## Objectif
Améliorer le démarrage perçu sur les appareils Android modestes sans retirer les diagnostics existants.

## Modifications
- Afficher d'abord l'interface principale.
- Exécuter la collecte des diagnostics sur un thread de travail dédié.
- Mettre à jour les vues sur le thread principal.
- Arrêter le thread de diagnostics lorsque l'activité est détruite.
- Conserver le test GPU à la demande.

## Mesure
Comparer plusieurs démarrages à froid et noter le temps jusqu'à l'affichage de l'écran principal, puis le temps jusqu'à la fin du diagnostic. Aucun gain n'est présumé avant le test sur appareil.

## Limites
Cette version reste un prototype de diagnostic et de fondations natives. Elle ne constitue pas un émulateur 3DS fonctionnel.
