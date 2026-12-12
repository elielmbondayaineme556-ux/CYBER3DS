# Diagnostic matériel — CYBER3DS

## Pourquoi cette étape est obligatoire

L'émulation Nintendo 3DS demande beaucoup de ressources. Le téléphone cible déclaré pour le projet est un itel A669W avec Android 14 et 2 Go de RAM. Ces informations ne suffisent pas à déterminer sa compatibilité : il faut confirmer l'ABI, le SoC, le GPU et les API graphiques.

Aucune compatibilité de jeu n'est promise à ce stade.

## Informations à relever sur le téléphone

Relever les éléments suivants avec une application d'informations système fiable ou avec ADB :

- Version Android exacte.
- ABI prise en charge : `armeabi-v7a`, `arm64-v8a`, ou les deux.
- Modèle exact du processeur / SoC.
- Modèle du GPU.
- Version OpenGL ES et prise en charge éventuelle de Vulkan.
- RAM totale et RAM disponible au repos.
- Espace de stockage libre.

Ne pas publier de numéro IMEI, numéro de série, adresse ou autre identifiant personnel.

## Méthode ADB (facultative)

Si ADB est déjà installé sur un ordinateur et que le débogage USB est activé volontairement sur le téléphone, exécuter :

```bash
adb shell getprop ro.product.cpu.abi
adb shell getprop ro.product.cpu.abilist
adb shell getprop ro.build.version.release
adb shell getprop ro.hardware
adb shell getprop ro.board.platform
adb shell dumpsys meminfo
```

Pour le GPU et les API graphiques, consulter les informations système du téléphone ou un outil de diagnostic matériel reconnu. Les commandes ci-dessus ne donnent pas toujours le modèle GPU.

## Résultat à transmettre au projet

Compléter cette fiche :

| Élément | Valeur |
|---|---|
| Téléphone | itel A669W |
| Android | À confirmer |
| ABI | À relever |
| SoC / processeur | À relever |
| GPU | À relever |
| OpenGL ES | À relever |
| Vulkan | À relever |
| RAM totale / disponible | À confirmer |
| Stockage libre | À relever |

## Décision après diagnostic

1. Si une ABI 32 bits est disponible, vérifier si une application Android de test peut être construite et lancée.
2. Vérifier séparément les capacités graphiques et la mémoire.
3. Effectuer des tests de stabilité avant d'envisager un moteur d'émulation.
4. Si les limites matérielles sont trop fortes, documenter clairement ce qui est possible et ce qui ne l'est pas.

## Règles du projet

- Utiliser uniquement des jeux et données système que l'utilisateur est légalement autorisé à utiliser.
- Ne pas inclure de jeux, clés, micrologiciels ou fichiers propriétaires dans le dépôt.
- Respecter les licences de tout composant tiers.