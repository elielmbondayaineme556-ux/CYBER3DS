# Construire le prototype CYBER3DS 0.1

## État

Le dépôt contient maintenant un premier squelette d'application Android Java, configuré pour produire une APK `armeabi-v7a` (ARM 32 bits). L'écran affiche les informations de l'appareil, la mémoire et les informations de rendu OpenGL récupérées par Android.

Ce prototype n'est pas un émulateur Nintendo 3DS et ne lance aucun jeu.

## Outils requis

- JDK 17.
- Android SDK avec les plateformes et outils de compilation nécessaires pour Android API 35.
- Gradle 8.7 ou une version compatible avec Android Gradle Plugin 8.6.1.

Le dépôt ne contient pas encore de Gradle Wrapper. Dans Codespaces, installer/configurer ces outils avant de lancer la compilation.

## Compilation

Depuis la racine du dépôt, après installation de Gradle et configuration de `ANDROID_HOME` :

```bash
gradle assembleDebug
```

L'APK de débogage doit être produite dans :

```text
app/build/outputs/apk/debug/app-debug.apk
```

## Vérifications sur le téléphone

1. Installer l'APK de débogage sur l'itel A669W.
2. Ouvrir CYBER3DS et vérifier que l'écran de diagnostic s'affiche.
3. Vérifier les ABI et les valeurs de mémoire rapportées.
4. Vérifier que le champ OpenGL affiche une version et un renderer GPU, et non un message d'échec.
5. Noter les ralentissements, fermetures ou erreurs.

Ne pas conclure à la compatibilité 3DS à partir du seul démarrage de cette application. Il s'agit uniquement d'un test de base de l'environnement Android et du contexte graphique.

## Limites connues

- Le prototype utilise un contexte OpenGL ES 2.0 pour la détection initiale ; il ne teste pas toutes les fonctions OpenGL ES 3.x.
- Vulkan n'est pas testé dans cette version.
- Les performances d'émulation ne sont pas évaluées.
- Le code cible `armeabi-v7a` uniquement.