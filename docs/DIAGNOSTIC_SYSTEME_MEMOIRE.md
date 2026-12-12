# Diagnostic système et mémoire — CYBER3DS

## Source

Vidéo AIDA64 « Système » fournie par l'utilisateur. Les valeurs sont celles visibles dans la vidéo ; la mémoire disponible varie légèrement selon les écrans capturés.

## Informations visibles

| Élément | Valeur affichée |
|---|---|
| Fabricant | ITEL |
| Modèle | itel A669W |
| Plateforme | UNISOC SC7731E |
| Produit | A669W-OP |
| RAM installée | 2 Go |
| Mémoire totale reconnue | 1926 Mo |
| Mémoire disponible pendant la capture | environ 859 à 872 Mo ; un écran affiche 865 Mo |
| Stockage interne total | 24,58 Go |
| Stockage interne libre | 7274 Mo |
| Bluetooth | Version 4+ affichée |

## Interprétation prudente

La vidéo confirme environ 1,9 Go de mémoire totale reconnue par Android et moins de 900 Mo disponibles au moment des captures. La mémoire disponible est dynamique et change avec les applications ouvertes ; elle ne représente pas une réserve garantie pour CYBER3DS.

Le stockage interne libre affiché est d'environ 7,1 Go. Cela concerne le stockage, pas la RAM.

Ces données, combinées au CPU ARMv7 32 bits et au GPU Mali-T820 / OpenGL ES 3.2 relevés précédemment, imposent un prototype très léger. Elles ne prouvent pas que l'émulation 3DS sera jouable.

## Informations encore à vérifier

- Version Android exacte.
- Compatibilité Vulkan, non montrée dans cette vidéo.
- Confirmation du GPU et des API graphiques par un diagnostic complémentaire si nécessaire.

## Prochaine étape de développement

Commencer par un prototype Android minimal 32 bits qui affiche les informations de l'appareil et vérifie le démarrage, la stabilité et l'accès à OpenGL ES. Ne pas intégrer de moteur 3DS avant d'avoir mesuré l'empreinte mémoire et les performances du prototype.