# Plan d'intégration CP15 — CYBER3DS

Statut : **sous-ensemble de registres CP15 en lecture seule implémenté ; validation CI en attente**.

## 1. Sous-ensemble présent

Le décodeur A32 MRC/MCR p15 est relié au dispatcher ARM unifié. Les banques de registres sont distinctes pour ARM946E-S et ARM11 MPCore.

### ARM946E-S / ARM9

Lectures prises en charge dans c0,c0 :
- opcode2=0 ou 3 à 7 : ID Code
- opcode2=1 : Cache Type
- opcode2=2 : TCM Size

Chaque valeur est injectée par la configuration de la machine. Aucun identifiant ou détail matériel n'est deviné par le cœur CPU.

### ARM11 MPCore

Lectures prises en charge dans c0,c0 :
- opcode2=0 : Main ID
- opcode2=1 : Cache Type
- opcode2=3 : TLB Type

Les valeurs doivent également être configurées explicitement.

## 2. Contrôles

- L'évaluation de la condition A32 précède l'exécution CP15.
- Les accès depuis le mode utilisateur sont refusés.
- Les écritures MCR vers ces registres en lecture seule sont refusées.
- Les sélecteurs non implémentés et les registres non configurés renvoient un statut explicite.
- Les sélecteurs ARM946E-S non documentés ne sont pas traités comme des alias du registre ID.
- Le chemin d'exception Undefined complet n'est pas encore intégré.

## 3. Tests ajoutés

Le test de dispatch couvre maintenant les lectures ARM9 ID/Cache Type/TCM Size et ARM11 Main ID/Cache Type/TLB Type, les accès non privilégiés, les écritures interdites et les sélecteurs non pris en charge.

Workflow : `.github/workflows/cp15-decoder-regression.yml`.

Dernier commit de code observé : `7588614f7182ecb3f08ca3a3a7462a0ebe8595c9`. La validation automatique doit être confirmée sur ce commit ; les exécutions précédentes étaient encore en attente.

## 4. Travail restant

1. Valider la compilation et les tests CI sur le dernier commit.
2. Connecter les valeurs CP15 à une configuration matérielle 3DS documentée.
3. Modéliser les registres de contrôle ARM946E-S et ARM11 MPCore, avec leurs effets exacts.
4. Implémenter séparément la protection ARM9, la MMU ARM11, les TLB, les fautes et les caches.
5. Ajouter le mécanisme d'exception Undefined et ses tests.
6. Vérifier la compilation Android armeabi-v7a et réaliser des essais sur appareil.

## 5. Limites

Ce sous-ensemble CP15 ne constitue pas une MMU fonctionnelle, ne rend pas les caches opérationnels et ne prouve pas la compatibilité d'un jeu 3DS. Les services système, le GPU, l'audio et d'autres dépendances restent à développer et à tester.
