# Run and Gun 2 Recomp

## Run and Gun 2 Recomp v1.1.0

Native Linux and Windows x64 builds. Includes controller and menu improvements, CRT profiles and automatic cursor hiding outside the menu. Use Esc or Start + Select for the menu.

Extract into a writable folder. Supply your own **rungun2.zip** and **konamigx.zip** in `roms/`. No ROMs or BIOS included.

* Linux x64 requires SDL 3.2+, Python 3.10+, flock, ALSA and X11 or Wayland. Run `Jouer.sh`.
* Windows x64 runs `RunAndGun2_Recomp.exe`.
* RecompLauncher uses the included recomplauncher.json. Selected ZIPs are copied to roms/ on first use. Move existing copies aside before changing them.
* Quiver Launcher users can add https://github.com/lovemakerz/Run-And-Gun-2-Recomp manually and select the program above if prompted.

[Downloads](https://github.com/lovemakerz/Run-And-Gun-2-Recomp/releases/latest)

## Previous Windows release (1.0.0)

**Recomp by LoVeMaKeRz** · Windows x64 · Konami GX

**Original Style 16/9**
![16:9](docs/1.png)

**HD 16/9**
![16/9 HD](docs/2.png)

## Français

Développement et débogage assistés par **ChatGPT (IA)**.

La recompilation propose un match en 16:9 ou en 4:3, les shaders Vulkan
de Run and Gun V104, le rendu interne ×1/×2/×3 et les presets Original/HD.
Le premier démarrage utilise **16:9 Original style** (plein écran, résolution ×1, EasyMode à 70 %). Tes réglages sont ensuite mémorisés. **Échap** ou **START + SELECT**
ouvre le menu pause. Utilisez la souris, les flèches ou la croix directionnelle.
Cliquez à gauche ou à droite d’un réglage pour changer sa valeur.
Le menu donne aussi accès au service GX et au choix de la langue.

**Joueurs :** utilisez le ZIP Joueurs. Extrayez-le, placez vos archives
personnelles compatibles `rungun2.zip` et `konamigx.zip` dans `roms`,
puis ouvrez **RunAndGun2_Recomp.exe**. Le lanceur prépare le cache local.
**F11** bascule le plein écran. **DIAGNOSTIC.cmd** collecte le rapport.

**Sources :** pour compiler localement, installez Python et GCC MSYS2 UCRT64
dans `C:/msys64`. Placez les mêmes archives personnelles dans `roms`.
Dans le dossier du projet, exécutez `python build_native.py`, puis
`private/RunAndGun2_Native.exe`. Le moteur et les données préparées se
trouvent dans `private`. Ce dossier est généré localement.
Les avis des dépendances sont dans `THIRD_PARTY_NOTICES.txt`.

## English

Development and debugging were assisted by **ChatGPT (AI)**.

The release features 16:9 and 4:3 gameplay, Run and Gun V104 Vulkan shaders,
×1/×2/×3 internal rendering and Original/HD presets. The first launch uses **16:9 Original style** (fullscreen, ×1 internal resolution, EasyMode at 70%). Later launches restore your settings. Press **Esc** or **START + SELECT** to open the pause menu.
Navigate with the mouse, arrow keys or D-pad. Click the left or right side
of a setting to change it. The pause menu includes GX service and language.

**Players:** extract the Players ZIP, put your own compatible
`rungun2.zip` and `konamigx.zip` in `roms`, and run
**RunAndGun2_Recomp.exe**. The launcher prepares the local cache.
**F11** toggles fullscreen. **DIAGNOSTIC.cmd** collects a report.

**Source:** install Python and MSYS2 UCRT64 GCC in `C:/msys64`.
Put your own compatible archives in `roms`. From the project directory,
run `python build_native.py`, then `private/RunAndGun2_Native.exe`.
The native engine and prepared assets are generated under `private`.
See `THIRD_PARTY_NOTICES.txt` for dependency notices.

The archives exclude ROM/BIOS images, personal saves and local caches.
The release is based on the user-validated V0.5.0 build.

## Capture de diagnostic / Diagnostic capture

F12 enregistre les images récentes. Lancez ensuite DIAGNOSTIC.cmd pour inclure les deux dernières captures dans le rapport.
F12 saves recent frames. Make one capture for each glitch, then run
DIAGNOSTIC.cmd. The report ZIP includes the two latest captures.
