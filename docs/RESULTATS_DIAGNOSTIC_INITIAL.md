# Résultats du premier diagnostic — CYBER3DS

## Source

Lecture de la vidéo AIDA64 fournie par l'utilisateur. Les valeurs ci-dessous sont celles visibles dans l'écran CPU de la vidéo ; elles n'ont pas été vérifiées par ADB.

## Informations confirmées à l'écran

| Élément | Résultat affiché |
|---|---|
| SoC | Spreadtrum / UNISOC SC7731E |
| CPU | 4 × ARM Cortex-A7 |
| Fréquence affichée | Jusqu'à 1300 MHz (plage indiquée : 768–1300 MHz) |
| Gravure | 28 nm |
| Jeu d'instructions | 32 bits ARMv7 |
| ABI prises en charge | `armeabi-v7a`, `armeabi` |
| AES | Non supporté |
| ASIMD/NEON | Supporté |
| PMULL | Non supporté |

## Informations encore manquantes

- GPU exact et pilote graphique.
- Version OpenGL ES.
- Prise en charge Vulkan.
- RAM totale et mémoire disponible.
- Version Android affichée par le système.
- Espace de stockage libre.

## Évaluation provisoire

Le processeur et les ABI affichés indiquent une plateforme ARM 32 bits. Cela permet d'orienter le prototype vers `armeabi-v7a`, mais ne prouve pas que l'émulation Nintendo 3DS sera assez performante. Le Cortex-A7 à fréquence modeste et la mémoire limitée annoncée pour l'appareil constituent des contraintes importantes. La faisabilité reste indéterminée tant que le GPU, les API graphiques et la mémoire ne sont pas mesurés.

## Prochaine étape

Dans AIDA64, ouvrir **Affichage** et relever le nom du GPU ainsi que les versions OpenGL ES / Vulkan si elles sont indiquées. Ouvrir ensuite **Mémoire** (ou **Système**) pour relever la RAM totale et disponible. Ne pas partager d'identifiants personnels de l'appareil.