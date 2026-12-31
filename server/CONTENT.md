# New skins, clothes and maps without a new app

Players get everything here inside the game: **UPDATE > DOWNLOAD**. You do not build a new app.

## The easiest way: no code

On the admin page (also on a phone):

- **Skin maker**: choose a picture, or colors and a pattern, and press **Make it**. It can make clothes, a backpack, a blade and hair in the same colors.
- **Upload a zip**: put pictures, GLB models and code like below into one zip. The page finds out what everything is. Words in the name of a picture help:
  `loading`, `slide` or `banner`, `sky`, `qr`. All other pictures become skins. A picture that the code names (`picture=skins/ruby.png`) belongs to that skin.
- Code can also be JSON: a list of things like `{"kind": "finish", "id": "ruby", "name": "Ruby Scales", "pattern": "scales", ...}`.
- Then press **Publish**.

## The short way

All game data is on your own server. Nothing of it is on GitHub.

1. Open the admin page `https://YOUR-SERVER/admin`.
2. **Skins & items** has a form for everything below: press **New**, fill it in, **Save**. **Maps** has the map editor.
3. **Files & update** takes files: pictures, sky pictures, characters, sounds, or a whole catalog file like `catalog-mine.txt`.
4. There, write a title and the news, then press **Publish now**.
5. Start the game. It shows the update.

Nothing that you published before gets lost. A file with the same name replaces the old one. To take a file away from all
players, delete it under **Files & update** and publish. Players keep what they bought.

**Never remove** `textures.bin`, `sounds.bin`, `characters/angkor.glb`, `characters/female.glb`, `characters/mage.glb`,
`characters/male_head.glb`, `models/haunted.glb`, `models/turtle.glb`, `models/ship.glb`, `pictures/ranks.png`, `pictures/home.png` and `lobby/clear.png`: the game does not start without them. You can replace them.
(`pictures/icons.png` is only for apps before 0.23.)

Rules for names of files: only `a-z`, `0-9`, `_`, `-` and `.`. An `id` has only `a-z` and `0-9`, up to 24 letters. **Never
change an id later**: the phone remembers with it what a player owns. Names have up to 24 letters. Use only things that
you made yourself or that are CC0. Everybody who plays can download these files.

A thing with a mistake is left out, everything else works.

## A finish (a skin that fits on guns, clothes, turtles, ...)

    [finish]
    id=ruby
    name=Ruby Scales
    quality=legendary
    price=1500
    pattern=scales
    dark=#3A0410
    main=#B0142C
    light=#FF8A90
    size=20
    metal=0.8

- `quality`: `rare`, `epic`, `legendary` or `mythic`. It is also the chance in the Lucky Draw.
- `pattern`: `paint` `camo` `tiger` `scales` `carbon` `metal` `marble` `galaxy` `lava` `circuit` `petals` `ice` `picture` `code`
- `effect=phoenix` with `pattern=code`: the program `effects/phoenix.txt` paints it, and its lights fly around it. With another pattern only the lights are used.
  Phones need version 0.31.0 for it; older ones do not show the skin.
- `picture=skins/ruby.png` with `pattern=picture`: your own picture covers everything. Best 512 x 512. `size` is then how often it fits into one meter, like 2.
  Phones need version 0.26.0 for it.
- `size`: large numbers make a finer pattern. `metal`: 0 is cloth, 1 is a mirror.
- `dragon=1`: a dragon of light winds around the gun. It then comes only from the Lucky Draw.
- `model=mygun` gives weapons an own body: `models/mygun.glb`. The page **Gun maker** writes all of this for you. `fits=ar smg` says which weapons get it (`ar smg sr dmr sg lmg pistol`
  or `all`). The model needs the bone `gun.body`, and can have `gun.magazine` and `gun.sight`. It looks to +z, the hand is at 0 0 0, sizes are meters, pictures are PNG. Parts with
  `_LOD1` and `_LOD2` at the end of the name are the lighter forms. `fire=1.1 0.4 0.05 0.15` (width, height, middle up, middle to the front) with `models/mygun-fire.png` makes flames in the light color.
- `body=1` is the body of the QBZ Moon Lotus, `body=2` of the AK-47 Golden Naga. They also come only from the Lucky Draw.
- `draw_only=1`: not for sale, only from the Lucky Draw.

## An effect that is code

The page **Effect studio** makes these files, shows them and checks them. A file is `effects/ID.txt`:

    name=Water light
    size=256
    count=40
    --- paint
    const float SPEED = 1.0; // 0 to 5
    vec4 paint(vec2 p, float t, float k) {
        float w = cloud(p * 3.0 + vec2(0.0, t * SPEED));
        return vec4(mix(cDark, cMain, w), smoothstep(0.6, 0.8, w) + k * 0.5);
    }
    --- spark
    void spark(float n, float t, float k, inout Spark s) {
        float life = fract(t * 0.4 + hash(n));
        s.at = around(hash(n + 3.0) * TAU, hash(n + 7.0), 0.05 + 0.15 * life);
        s.size = 0.06;
        s.shape = 4.0;
        s.color = vec4(cLight, sin(life * PI));
    }

- `paint` gives the color of a place. `p`: -1 to 1, `t`: seconds, `k`: power from 0 to 1 (a shot, the speed of the wheel, how far a prize has come out).
  The alpha is how much it shines on a skin, and how much of it is seen on the wheel and behind boxes.
- `spark` moves the lights, once for each `n` from 0 to `count` - 1. `s.at` meters, `s.size` meters, `s.color`, `s.turn`,
  `s.shape`: 0 ember, 1 snow, 2 ice, 3 petal, 4 star, 5 streak. `around(angle, 0 to 1 along it, distance)` is a place around the gun, the hero or the blade.
- `size`: 64, 128, 256 or 512 points. `count`: 1 to 160 lights. One of the two parts is enough.
- Colors of the skin, wheel or box: `cDark` `cMain` `cLight`. Helpers: `hash` `hash2` `noise` `cloud` `turn` `rainbow` `line` `glowing` `around` `PI` `TAU`.
- A line like `const float SPEED = 1.0; // 0 to 5` becomes a slider on the page.
- Not allowed: `while`, `discard`, `#`, uniforms, textures, `gl_`, `main`. Loops only as `for (int i = 0; i < 8; i++)`, up to 64. Too much work is refused.
- The code is GLSL ES 3.00. If a phone cannot run it, the skin has its main color and the game goes on.

## Clothes

    [clothes]
    id=rubywarrior
    name=Ruby Warrior
    like=angkor
    dress=ruby
    main=#B0142C
    accent=#FF8A90
    price=2000
    power=Heart of red stone
    line1=His armor was cut from
    line2=one large ruby.

- `like`: whose shape it has. Man: `angkor` (Sun Warrior), `mage` (Fire Warlord), `crimson`, `azure`, `jade`, `ink`, `sakura`,
  `gold`, `captain`, `snow`, `lotus`, `phoenix`. Woman: `angel` (Snow Angel), `firemage` (Fire Mage).
- `dress`: the id of a finish that covers it. Leave it out if the colors `main` and `accent` are enough.
  For `angkor`, `angel` and `firemage` always use `dress`, because they have painted colors.
- `price=0`: free for everybody. `line1` to `line3`: the story, 32 letters each.

### A completely new character

Put `yourname.glb` into `characters/` and add:

    [clothes]
    id=yourname
    name=Your Hero
    like=angkor
    model=yourname
    body=man
    price=3000

`body` is `man` or `woman`. README.md, "Use your own 3D characters", explains what the file needs. The easiest way is
a figure with the bones of the game (`tools/rig_warrior.py`). Keep it under 8 MB and 50,000 triangles.

## Hair, blades, backpacks, drop styles

    [hair]
    id=lotus
    name=Lotus Pink
    main=#8A2A5C
    accent=#FFB4DC
    price=500

`[blade]` and `[drop]` work in the same way. `[pack]` also needs `like=` with the id of one that is in the game,
for example `like=dragon` for a backpack.

## Sky of the lobby

A picture `sky/yourname.png`, 4 times wider than high (best 2048 x 512): all the way around, from the horizon at the bottom to the top of the sky. The left
side must fit to the right side.

    [sky]
    id=yourname
    name=My Sky
    picture=sky/yourname.png
    price=0
    main=#4060C0
    accent=#FFFFFF

The home screen shows a rendered picture when there is one with the same id: `lobby/clear.png`, `lobby/day.png`,
`lobby/sunset.png` and `lobby/night.png`. They come from `tools/lobby_picture.cpp`, because every point must fit to the camera of
the game. A sky of your own without such a picture shows the 3D lake and temple below your sky.

## A new picture for the loading screen

Put your picture into `pictures/loading.png` (best 1920 x 1080 or 1920 x 900, under 4 MB). It must be a PNG and should have no painted
loading bar, because the game draws the real one at the bottom. That is all. Without it, the picture inside the app is used.

If the picture has its own logo, or an important part gets cut off, put a text file `pictures/loading.txt` beside it:

    logo=1
    focus_x=0.1
    focus_y=0

`logo=1`: the game does not draw its logo over it. `focus_x` and `focus_y` say what stays on screens of another shape:
0 is left or top, 0.5 the middle, 1 right or bottom.

To go back to the first picture, delete `pictures/loading.png` and `pictures/loading.txt` under **Files & update** and publish.

`pictures/ranks.png` replaces the badges in the same way: 4 x 4 squares, 1536 x 1536, see-through ground, in the order that
`tools/build_ranks.py` names. In the same way every file of the app can be replaced by one with the same name.

## Things for diamonds

Write `diamonds=300` into a `[finish]`, `[clothes]`, `[blade]`, `[pack]`, `[hair]`, `[drop]` or `[sky]`. It then costs diamonds, stands in the
DIAMOND SHOP and is in the Diamond Draw, but not in the draw with coins. Phones with version 0.14 do not know diamonds:
give a `price=` as well (like 3000), or it is free there.

## With a game server

Then all of this is easier on the admin page: **Skins & items**, **Maps**, **Seasons**, **Files & update**. Press **Publish** there.
A picture `pictures/payment.png` (for example your
QR code, square, 512 x 512) is shown to players who order diamonds.

## Seasons

    [season]
    id=season3
    number=3
    name=Naga River
    first=2027-04-27
    last=2027-06-25

The number must go up, and the days must follow each other. After the last season that you wrote, the game goes on with a
new one every 60 days. A new season pays the season gift and puts everybody two ranks lower.

## A map

A map is a text file `maps/yourmap.txt` and a picture `maps/yourmap.png` (best 1280 x 600). Copy `maps/angkor.txt` or `maps/dunes.txt` from the
project and change it.

The island is about 640 meters wide. The middle is `0 0`. The first number goes from west (-) to east (+), the second one from north (-)
to south (+).

    id=yourmap
    name=My Island
    about=One short line
    seed=4711
    coast=300 22 18 9
    hills=3 30 0.34
    place=town 176 -46 50 7 13 2 Siem Market
    place=phum -176 92 47 5 Phum Lotus
    road=130 -40 -130 60

| Line | Meaning |
| --- | --- |
| `seed` | Any number. Another one gives other hills, trees and houses |
| `size` | 1 is usual, 1.6 is the largest: more than one kilometer. Must stand before `coast`. All distances may then be larger as well |
| `house_size`, `tree_size` | 1 is usual, up to 1.5 and 2 |
| `coast` | Distance from the middle to the sea, then how much the coast waves (three numbers) |
| `hills` | Height of the plain, height of the hills, and where they begin (0 many hills, 0.9 almost none) |
| `place` | Kind, x, z, size, height above the sea, name. A `town` has two more numbers before the name: houses and floors |
| `road` | From x z to x z. At least one is needed |
| `lake` | x, z, size of the water, where the shore ends, 1 for a round lake, depth (like -2.4) |
| `avenue` | `sakura` or `jacaranda`, from x z to x z: a street of large flower trees |
| `ring`, `tulips`, `lotus` | Flower trees around a place; tulip field with columns and rows; lotus on water with size and number |
| `houses`, `trees`, `bushes`, `wild_tulips` | How many |
| `forest` | How thick the woods are, 0 to 4 |
| `pines_from`, `blossom`, `flowers`, `palms`, `sugar_palms` | How many of each kind of tree, 0 to 1. `pines_from=1` means no pines |
| `grass`, `sand`, `road_colors`, `rock`, `mountains` | Two colors each |
| `grass_grows` | `0` for a desert |

A river: `river=40 0 -345 10 -200 -20 0 5 345` is its width, then points (x z) from the north to the south; it should begin and end in the sea.
`bridge=0 0 36` is a bridge from west to east over it: x and z of its middle, and the length from the middle to an end (at least half of
the river and 16 more). Let a `road` with the same z go over it. Boats lie at the banks by themselves. `river_name=Mekong River` is its name on the map.
Leave 30 meters between the river and a place.

Kinds of places: `town` `harbor` `temple` `camp` `farm` `lighthouse` `signal` `phum` `lake` `mansion` `haunted` (one haunted house for each map). Leave some space between them, and
keep them 50 meters away from the sea. Only a harbor belongs to the coast. The game limits everything that would be too much for a phone.

Up to 24 maps, 120 things of each kind and 400 files are possible.

## Check on a computer

    bash scripts/make_content.sh out
    cmake -S app/src/main/cpp -B build-host && cmake --build build-host && ctest --test-dir build-host -R "core|world"

The tests name every mistake in this folder and walk over every new island.
