# Diagnostic graphique initial — CYBER3DS

## Source

Vidéo AIDA64 « Affichage » fournie par l'utilisateur. Les valeurs ci-dessous sont transcrites depuis les écrans visibles ; elles n'ont pas été confirmées par un test de rendu indépendant.

## Valeurs visibles

| Élément | Valeur affichée |
|---|---|
| Fournisseur GPU | ARM |
| GPU Renderer | Mali-T820 |
| Cœurs GPU | 2 |
| Taux de rafraîchissement écran | 60 Hz |
| Version OpenGL ES | 3.2 |
| Version GPU / pilote | `v1.r28p0-01rel0.6f5758471b79d6d4e66b8526ada8b647` (lecture de l'écran, chaîne à confirmer) |

## Ce que la vidéo ne permet pas de confirmer

- La prise en charge de Vulkan n'est pas montrée dans les écrans fournis.
- La mémoire graphique dédiée ou partagée n'est pas indiquée.
- La compatibilité réelle avec un moteur d'émulation 3DS n'est pas démontrée par la seule présence d'OpenGL ES 3.2.

## Évaluation provisoire

Le téléphone dispose donc, d'après AIDA64, d'un GPU ARM Mali-T820 à 2 cœurs et d'OpenGL ES 3.2. C'est une information utile pour concevoir un prototype Android utilisant OpenGL ES, mais cela ne suffit pas à conclure que l'émulation 3DS sera fluide ou même fonctionnelle. Le CPU ARMv7 32 bits relevé dans le diagnostic précédent et les 2 Go de RAM annoncés restent des contraintes majeures.

## Prochaine mesure

Relever la RAM totale et disponible dans AIDA64, rubrique Système ou Mémoire. Si AIDA64 affiche une rubrique Vulkan, relever aussi son état ; ne pas supposer Vulkan présent s'il n'est pas explicitement indiqué.