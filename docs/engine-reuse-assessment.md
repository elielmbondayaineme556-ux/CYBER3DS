# CYBER3DS — étude de réutilisation
## Contrainte
Android 32 bits (armeabi-v7a), 2 Go de RAM : ne pas supposer qu'un APK arm64 est installable.
## Candidats examinés
- Citra : GPLv2 ou ultérieure ; la FAQ indique que les systèmes 32 bits ne sont pas officiellement pris en charge. https://citra.azahar-emu.org/wiki/faq/
- Panda3DS : GPLv3 ; les téléchargements Android proposés sont arm64. https://panda3ds.com/faq.html et https://panda3ds.com/download
- L'ancien port Android non officiel de Citra excluait aussi ARMv7 : https://github.com/SachinVin/citra_android
## Décision proposée
Ne pas remplacer le moteur actuel par un binaire 64 bits. Aucun candidat ci-dessus n'est validé sur le téléphone cible. Un port 32 bits demanderait une étude de dépendances, des adaptations et des essais sur appareil. Avant toute intégration, vérifier les licences de chaque composant et les obligations de distribution du code source correspondant.
## Critères d'acceptation
1. Vérifier l'ABI et les capacités graphiques de l'appareil.
2. Compiler pour armeabi-v7a et tester l'installation.
3. Vérifier le démarrage d'un programme homebrew autorisé.
4. Mesurer stabilité et mémoire sur appareil avant de promettre un jeu.
Aucun moteur tiers n'est intégré par ce document. La compatibilité de Monster Hunter Generations reste non vérifiée.

## Vérification supplémentaire
Le README du port Android non officiel de Citra exclut explicitement ARMv7 et demande OpenGL ES 3.2 : https://github.com/SachinVin/citra_android . La FAQ Citra indique également un système Android 64 bits : https://citra.azahar-emu.org/wiki/faq/ .
Le fichier app/build.gradle de CYBER3DS cible déjà armeabi-v7a. Cela ne prouve pas que les dépendances d'un moteur tiers compilent pour cette ABI.
Prochaine étape : isoler un essai de compilation du moteur choisi pour armeabi-v7a, sans remplacer la branche fonctionnelle ni annoncer de compatibilité avant les tests sur appareil.
