# CYBER3DS 0.7.0-dev — validation

## Contenu
- Module CPU natif séparé avec états explicites.
- Profils diagnostiques ARM11 et ARM9.
- Initialisation, réinitialisation et arrêt répétable.
- Refus explicite d'une cible inconnue.
- Tests unitaires natifs du cycle de vie CPU.
- Version Android et version du noyau mises à jour en 0.7.0-dev.

## Limites
Ce module ne décode ni n'exécute les instructions ARM11/ARM9. Il ne constitue pas un émulateur de processeur 3DS et ne lance aucun jeu. Les profils ARM11/ARM9 sont des identifiants de cible pour le diagnostic, pas une preuve de compatibilité matérielle.

## Validation automatisée
Les tests natifs mémoire et CPU et la compilation Android ont réussi pour le commit précédent qui a introduit le module CPU. Une nouvelle compilation est déclenchée par la mise à jour des métadonnées de version 0.7.0-dev et doit être vérifiée avant diffusion.

## Validation appareil
À effectuer après téléchargement de l'APK 0.7.0-dev :
- installation et ouverture;
- démarrage sans ralentissement inhabituel;
- version affichée 0.7.0-dev;
- version du noyau natif 0.7.0-dev;
- diagnostic mémoire et test GPU manuel.

## Porte de validation
Ne fusionner dans main qu'après réussite de cette nouvelle compilation et confirmation des tests sur l'appareil cible.