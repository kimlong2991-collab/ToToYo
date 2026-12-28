# Changes

## 0.9.0

Heroes, world and effects are new, and the game needs much less work from the phone.

### Work for each picture, before and after

Counted on a computer, high graphics, a fight with seven bots nearby:

| | 0.8.0 | 0.9.0 |
| --- | --- | --- |
| Values sent to the graphics driver | 14,744 | 1,163 |
| Shader changes | 1,056 | 117 |
| Draw calls | 984 | 534 |
| Triangles, high | 1,141,034 | 881,230 |
| Triangles, medium | 1,058,650 | 761,263 |

### New files

| File | What it does |
| --- | --- |
| `character/skeleton.*` | 38 bones, springs for hair and clothes, blinking and feelings |
| `character/character_model.*` | Builds the skin over the bones and keeps it on the GPU |
| `character/character_face.cpp` | Head, ears, neck |
| `character/character_hair.cpp` | Hair of many cards, knots, flowers, crowns, earrings, ribbons |
| `character/character_clothing.cpp` | Robes, gowns, armor, sleeves, skirts, boots, and the look of each outfit |
| `character/character_renderer.*` | Shaders for skin, eyes, hair, silk, embroidery, metal and crystal; a light one for weak phones |
| `character/gltf.*` | Reads `.glb` files: JSON, PNG, skin, clips, materials |
| `character/gltf_character.*` | Draws them with PBR light and blends their clips |
| `render/textures.*` | Loads the painted pictures |
| `render/effects.*` | Sparks, petals, snow, crystals, magic circle and ribbons of light |
| `core/quality_governor.h` | Automatic graphics |
| `platform/pc/pc_main.cpp` | The game in a window on Linux |
| `assets/textures.bin`, `tools/build_textures.py` | Painted faces, eyes, hair, embroidery, ground and leaves |

### Changed files

- `render/scene_renderer.*`, `render/shader_program.*`: sends every value once per picture, a light shader for low graphics, painted ground and leaves, effects.
- `render/mesh.cpp`: blossoms get their own picture. `render/pictures.*`: the calculated leaves are gone.
- `scenes/hero.*`: draws the new heroes, their swords and the light around them. `scenes/hero_body.*` is replaced by `character/`.
- `scenes/hero_motion.*`: weapon change, wound, victory, and the air in hair and clothes.
- `scenes/lobby_scene.*`, `scenes/title_scene.cpp`: dark place with blue and purple light for the skins, magic circle.
- `game/catalog.h`: names, colors and stories of the heroes. `game/skins_screen.cpp`: hero card with FRONT, SIDE and BACK.
- `game/game.*`, `game/screens.cpp`, `game/save_data.*`: Graphics > Auto.
- `game/match.*`, `game/bots.*`: light of weapon skins, light when a bot is out, wounds, shorter distances for fine models.
- `world/world_view.cpp`: shorter distances for fine houses and in shadows.
- `CMakeLists.txt`, `app/build.gradle.kts`, `README.md`, `CREDITS.md`, `tests/core_tests.cpp`, `tests/play_tests.cpp`.
