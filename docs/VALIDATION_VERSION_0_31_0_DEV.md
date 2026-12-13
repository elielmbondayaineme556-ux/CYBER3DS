# Validation CYBER3DS 0.31.0-dev

## Contrôles automatisés attendus
- Compilation C++17 avec `-Wall -Wextra -Werror`.
- Tests de l’état d’instruction A32/Thumb.
- Vérification que CPSR.T est le seul bit modifié par les helpers.
- Compilation de l’APK Android debug et publication de l’artefact.

## Tests utilisateur
À compléter après installation sur un appareil Android :
- [ ] L’application s’installe sans conflit de package.
- [ ] L’application s’ouvre normalement.
- [ ] Le diagnostic matériel s’affiche.
- [ ] Le bouton de test GPU fonctionne.

## Portée
Les tests natifs ne démontrent pas l’exécution de code Thumb ni l’émulation d’un système Nintendo 3DS.
