# RunAndGun2 pour Linux x86-64

Extraire le paquet dans un dossier accessible en écriture. Placer les archives
personnelles `rungun2.zip konamigx.zip` dans roms/ et exécuter `./Jouer.sh`.
Prévoir Python 3.10+, util-linux (flock), SDL 3.2+, Wayland ou X11 et ALSA.
La préparation locale recrée private/ à chaque lancement. Conserver les
sauvegardes dans native_saves/ et consulter diagnostics/game.log en cas de problème.

## Commandes

| Action | Clavier | Manette |
|---|---|---|
| Déplacement | Flèches | Croix, stick gauche ou pavé gauche (Steam Controller) |
| Actions | Z / X / C | A / B / X |
| Crédit | 5 | Back ou View |
| Démarrer | Entrée ou 1 | Start |
| Pause | Échap | START + SELECT (Back / View) |
| Valider | Entrée | A |
| Retour au jeu | Échap | START + SELECT |

Dans le menu de pause, choisir une ligne avec haut et bas, puis régler avec
gauche et droite. Pour quitter, sélectionner Quitter et valider.
F11 bascule le plein écran. F4 alterne entre 4:3 et 16:9 automatique en match.
Maintenir F8 pour accéder au service.

Les réglages sont conservés dans `linux-settings.txt`.
Le rendu SDL privilégie Vulkan. Essayer `RG_RENDERER=opengl ./Jouer.sh` ou
`RG_RENDERER=software ./Jouer.sh` si nécessaire. Les trois filtres SDL restent
disponibles sans Vulkan.

## Steam Controller

Le jeu préfère le Steam Controller physique si plusieurs manettes sont
connectées. Le récepteur Puck est pris en charge par le pilote SDL3 de Valve.
En cas de déconnexion, réveiller la manette sans relancer le jeu.
La croix est prioritaire sur le stick, puis sur le pavé gauche.

Pour vérifier les commandes sans démarrer le jeu, lancer `./Test-Manette`.
Chaque commande reconnue passe au vert puis reste marquée OK.
Pour mettre le jeu en pause, appuyer simultanément sur START et SELECT.
Un appui isolé est différé de 95 ms au maximum pour distinguer la combinaison.
Y et P restent sans action. Le test se ferme avec Échap.

## Profils Windows

Échap ou START + SELECT ouvre le menu. Sur la ligne Profil, utiliser gauche et droite
ou cliquer sur la moitié gauche ou droite de la ligne.

| Profil | Résolution interne | Filtre |
|---|---|---|
| 16:9 Original style | ×1 | EasyMode à 70 % |
| 16:9 HD | ×3 | Guest HD |
| 4:3 Original style | ×1 | EasyMode à 70 % |
| 4:3 HD | ×3 | Guest HD |

Chaque profil active le plein écran et la sortie native. Le 16:9 automatique
conserve le 4:3 pour les écrans prévus dans ce format. Les préférences
existantes sont conservées. Sans réglages antérieurs, Vulkan démarre en
16:9 Original style.

## Effets CRT

Appuyer sur Échap ou START + SELECT, choisir Filtre puis utiliser gauche ou droite.
Le rendu change à la reprise. La ligne Intensité CRT règle les filtres simples de 0 à 100 %.
Le mode Pixel conserve l’image brute. Les réglages existants sont conservés.

- Easy doux, Lottes RGB, EasyMode, Lottes Mask, Lottes Courbe, CRT Aperture,
  CRT Pi, Composite, S-Video et Scanlines CRT utilisent le calcul Vulkan.
- Geom Deluxe, Guest Advanced, Guest HD, Guest NTSC et Royale utilisent
  librashader avec plusieurs passes. Leur première activation peut provoquer
  une courte pause de compilation. Comme sous Windows, le filtre gère
  lui-même son intensité. Seul Guest HD parmi ces cinq filtres reçoit la
  source haute résolution. Les autres utilisent la trame d’origine.
- Sortie multipasse sur Native calcule le filtre aux dimensions exactes de
  la zone de jeu. Les limites optionnelles 1080p et 720p réduisent la charge
  graphique, avec un risque de moiré lors de la mise à l’échelle.
- En cas de ralentissement, essayer Easy doux ou Pixel. Si Vulkan est
  indisponible, le menu propose Pixel, Lisse et Scanlines.

Pour reconstruire depuis les sources, placer les ZIP dans roms/ à la racine
du dépôt puis exécuter `./linux/package.sh` avec GCC et les en-têtes SDL3.
Pour inclure les effets CRT, définir LIBRA_DIR comme indiqué dans linux/crt/README.md.
Le paquet contient le moteur compilé localement. Garder les données et le
code dérivé des ROMs pour un usage personnel.

Pour tester un démarrage limité avec affichage et son, lancer `./Jouer.sh --test`.
