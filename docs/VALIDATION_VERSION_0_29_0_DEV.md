# CYBER3DS 0.29.0-dev — Validation

## Contrôles automatisés
- Tests unitaires des transferts immédiats conservés.
- Test STR avec offset registre non décalé.
- Test LDR avec offset registre non décalé.
- Test de soustraction d'offset registre.
- Rejet des offsets registre décalés et de Rm=PC.
- Test d'intégration : LDR registre-offset suivi d'une instruction ADD dans l'exécuteur borné.
- Compilation de l'application Android en APK debug.

## Périmètre
Ces tests valident uniquement le sous-ensemble A32 décrit dans le plan. Ils ne démontrent pas la compatibilité 3DS ni la capacité à lancer des jeux.
