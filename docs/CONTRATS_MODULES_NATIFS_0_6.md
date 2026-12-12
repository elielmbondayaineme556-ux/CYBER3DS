# Contrats des modules natifs — CYBER3DS 0.6.0

Ce document fixe les interfaces attendues avant leur implémentation. Il ne signifie pas que les fonctions d'émulation sont déjà présentes.

## 1. Règle générale

Chaque module doit pouvoir signaler explicitement son état : prêt, non pris en charge ou erreur. Une capacité non détectée ne doit jamais être présentée comme disponible.

## 2. Contrat du noyau

Le noyau doit exposer :
- une version de noyau;
- un état d'initialisation;
- un message de diagnostic;
- une fonction d'arrêt sûre et répétable.

L'initialisation doit rester légère. Aucun chargement de jeu, scan complet de fichiers ou test graphique ne doit être lancé automatiquement au démarrage.

## 3. Contrat mémoire

Le module mémoire doit rapporter les limites et les allocations propres au processus. Il ne doit pas réserver d'emblée une grande zone mémoire. Toute allocation doit pouvoir échouer proprement et produire un diagnostic.

## 4. Contrat graphique

Le module graphique doit commencer par détecter les capacités réellement exposées par le pilote. OpenGL ES 3.x détecté ne signifie pas que toutes les fonctions graphiques nécessaires à une 3DS sont disponibles. Le rendu d'une scène de test simple sera séparé de toute future émulation.

## 5. Contrat CPU

L'interface CPU doit séparer l'architecture cible, le backend d'exécution et les diagnostics. Aucun résultat de compatibilité ne sera annoncé tant qu'un test fonctionnel reproductible n'aura pas été écrit et exécuté.

## 6. Pont JNI

Les appels Java vers C++ doivent :
- vérifier les paramètres;
- ne pas laisser traverser une exception C++;
- renvoyer un résultat d'erreur documenté;
- éviter de bloquer le thread principal;
- gérer proprement une bibliothèque native indisponible.

## 7. Tests prévus

| Test | Résultat attendu |
|---|---|
| Initialisation / arrêt répétés | Pas de plantage ni fuite évidente |
| Diagnostic noyau | Version et état cohérents |
| Mémoire disponible faible | Erreur contrôlée, pas de fermeture brutale |
| Capacités GPU inconnues | Fonctionnalité marquée non disponible |
| Bibliothèque native absente | Message explicite dans l'application |

## 8. Porte de validation

Avant d'ajouter un composant d'émulation, valider la compilation ARM 32 bits, le démarrage sur l'appareil cible, l'empreinte mémoire et la stabilité. Si les mesures démontrent que la cible ne peut pas soutenir une étape, réduire le périmètre au lieu de masquer la limite.
