# Changes

## 0.12.0

A new woman, two gun skins with own bodies, and a signed release build.

### Work for each picture

Counted on a computer, a fight with seven bots nearby:

| | 0.11.0 | 0.12.0 |
| --- | --- | --- |
| Triangles, high | 799,937 | 736,449 |
| Triangles, medium | 623,435 | 559,947 |
| Triangles, low | 360,355 | 340,600 |

### New files

| File | What it does |
| --- | --- |
| `assets/characters/female.glb` | Snow Angel in three forms: 36,000, 9,000 and 2,600 triangles |
| `tools/simplify.cpp`, `tools/rig_angel.py` | Make her from a figure of 500,000 triangles without bones |
| `scripts/make_keystore.sh` | Makes the signing key once and stores it as encrypted GitHub secrets |

### Changed files

- `game/catalog.h`, `game/game.*`, `game/save_data.cpp`, `game/screens.cpp`, `game/skins_screen.cpp`, `game/backpack_screen.cpp`, `scenes/thumbnails.*`: the woman has one own look; clothes and hair are for the man.
- `character/gltf_character.*`, `scenes/hero.cpp`: characters with the bones of the game have forms for the distance and carry the normal swords.
- `game/match.*`: women among the bots look like her.
- `game/finishes.h`, `scenes/guns.*`, `scenes/gear.*`: AK-47 Golden Naga and QBZ Moon Lotus.
- `game/lucky.cpp`, `game/lucky_screen.cpp`: both are shown in the Lucky Draw.
- `.github/workflows/android.yml`: tells when the signing key is missing.
- `app/build.gradle.kts`, `scripts/check_apk.sh`, `README.md`, `CREDITS.md`, `tests/core_tests.cpp`, `tests/battle_tests.cpp`.

## 0.11.0

Two characters with clothes for both, dragons of light on guns, and flowers all over the island.

### Work for each picture

Counted on a computer, a fight with seven bots nearby:

| | 0.9.0 | 0.11.0 |
| --- | --- | --- |
| Draw calls, high | 534 | 372 |
| Triangles, high | 881,230 | 799,937 |
| Triangles, medium | 761,263 | 623,435 |

### Changed files

- `game/catalog.h`, `character/character_clothing.cpp`, `character/character_parts.h`: Male and Female instead of eleven heroes; clothes no longer decide face, eyes and hair. Coat and armor for women, robes for men.
- `game/save_data.*`: remembers the character. Old saves keep their coins, skins and the kind of character they had.
- `game/skins_screen.cpp`, `game/lucky_screen.cpp`, `game/lucky.cpp`, `scenes/thumbnails.*`: MALE and FEMALE buttons, clothes pictures for both, Dragon Light in the Lucky Draw and the slides.
- `game/finishes.h`: three Dragon Light finishes that cannot be bought.
- `render/effects.*`, `render/scene_renderer.*`, `scenes/gear.*`, `scenes/hero.*`: the dragon of light; petals let the sun through.
- `world/world_map.*`, `world/world_view.*`, `scenes/props.*`: Lotus Lake, streets of flower trees, tulips, lotus, petals on the ground. Small flowers have their own distance for detail.
- `game/match.*`: falling petals, bots are men and women in all clothes. `scenes/lobby_scene.cpp`: flower trees, tulips and lotus.
- `game/game.*`: an own model is `male.glb` or `female.glb`.
- `app/build.gradle.kts`, `scripts/check_apk.sh`, `README.md`, `CREDITS.md`, all tests.

### Removed

- `assets/characters/mage.glb` and `tools/rig_fire_mage.py`: the Fire Mage. The Living Flame Robe takes her place.

## 0.10.0

A new hero, the bright earth of 0.6.0, and new running and jumping.

### New files

| File | What it does |
| --- | --- |
| `assets/characters/mage.glb` | Fire Mage: robe of flames, hood, black staff |
| `tools/rig_fire_mage.py` | Gives the frozen model bones, a separate staff and glowing flames |

### Changed files

- `character/gltf.*`, `character/gltf_character.*`: glowing pictures, faster loading, heroes that use the game's own bones, staff, finishes and effects.
- `scenes/hero.*`: both hands hold the staff; it strikes, burns at the tip and hangs on the back in the air, in water and on a ride. Guns swing with the steps.
- `scenes/hero_motion.*`: longer steps with a strong push, shoulders against hips, arms bent; a jump on the spot with knees up, a long leap out of a run, legs that reach for the ground, a landing that bends deeper after a high fall.
- `render/scene_renderer.*`, `render/pictures.*`, `render/mesh.cpp`, `render/textures.*`, `scenes/props.cpp`, `world/world_map.cpp`, `world/world_view.cpp`: grass, roads, rocks, trees and sky of 0.6.0 again. Houses, vehicles and heroes keep the newer light.
- `render/scene_target.cpp`: only strong lights glow, not the blue sky.
- `assets/textures.bin`, `tools/build_textures.py`: without the painted ground and leaves, so smaller.
- `game/catalog.h`, `game/game.*`, `game/match.cpp`, `game/skins_screen.cpp`, `game/screens.cpp`, `scenes/thumbnails.*`, `scenes/lobby_scene.cpp`, `character/character_clothing.cpp`: the new hero in the lobby, the skins and the match.
- `app/build.gradle.kts`, `scripts/check_apk.sh`, `README.md`, `CREDITS.md`, `tests/battle_tests.cpp`.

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
