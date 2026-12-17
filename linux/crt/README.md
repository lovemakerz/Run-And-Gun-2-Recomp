# CRT Vulkan pour Linux

Les filtres simples utilisent le module SPIR-V de V104 et les adaptations
EasyMode, Lottes, Aperture et CRT Pi. Les cinq presets multipasses proviennent
de libretro/slang-shaders, révision 88f2fe46f3f9c37d244bb1f1dd58e38bd4388934.
Les sources des presets et les licences figurent dans presets/ et licenses/.

Le moteur natif est compilé depuis [librashader 0.11.2](https://github.com/SnowflakePowered/librashader/tree/4c85cf652f31c4f281cc888cf9654217411578f8)
sans modification. Voir licenses/librashader-LICENSE.md.

Avec Rust, CMake, GCC et les en-têtes Vulkan et SDL3, exécuter dans le dépôt
librashader à cette révision

    cargo build --locked --release -p librashader-capi --no-default-features --features runtime-vulkan
    export LIBRA_DIR="$PWD/target/release"

Revenir au dépôt du jeu et exécuter linux/package.sh avec cette variable.
Le module optionnel utilise la file graphique Vulkan du moteur SDL3.
La texture Vulkan est partagée avec SDL à la résolution de la zone de jeu. En dehors de Vulkan, les trois
filtres SDL restent disponibles.
