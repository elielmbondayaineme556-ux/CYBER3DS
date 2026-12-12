# CYBER3DS 0.3 — Diagnostic matériel avancé

## Objectif

La version 0.3 enrichit l'application de diagnostic Android. Elle ne contient toujours aucun moteur d'émulation Nintendo 3DS et ne lance aucun jeu.

## Informations affichées

- Modèle du téléphone et version Android.
- ABI Android prises en charge.
- Nombre de processeurs logiques visibles par l'application.
- RAM totale et RAM disponible au moment du diagnostic.
- Indicateur Android signalant un appareil à faible mémoire.
- Mémoire PSS utilisée par l'application.
- Version OpenGL ES et nom du renderer GPU.
- Fonctionnalités Vulkan annoncées par Android, si elles sont exposées.

## Limites d'interprétation

- Le nombre de processeurs logiques ne donne pas leur fréquence ni leurs performances.
- La RAM disponible varie selon les applications et les services en cours.
- L'indicateur « faible RAM » est une classification Android, pas un benchmark.
- L'absence de fonctionnalité Vulkan annoncée ne prouve pas à elle seule l'absence de toute prise en charge Vulkan. Un test natif séparé serait nécessaire.
- La présence d'OpenGL ES ou de Vulkan ne garantit pas qu'un émulateur 3DS sera assez rapide.

## Étape suivante

Installer et tester l'APK 0.3 sur l'appareil cible, puis comparer les informations affichées aux diagnostics précédents. La faisabilité de l'émulation devra ensuite être évaluée avec des tests techniques distincts, sans promettre de compatibilité avant mesure.
