# Assets and licences

Where everything in `Content` came from, checked on 16 December 2026. Nothing here needs a credit, and all of it can be used in a game that is sold.

## Unreal Engine content

| Asset | Source | Licence |
|---|---|---|
| Manny and Quinn mannequins, with their idle and jog animations (`Content/Characters`) | Templates that come with Unreal Engine 5.9 | Unreal Engine EULA |

The EULA allows this content in Unreal games. It does not allow sharing the files publicly on their own, so **keep the GitHub repo private** while they are in it.

The mannequins wear new materials made for this game. `M_Player` paints the shirt, trim, trousers, skin, pads and gloves by body part, so each team's colours are just settings.

## Free downloads

All of these are CC0, which means public domain.

| Asset | Source | Used for |
|---|---|---|
| [Grass005](https://ambientcg.com/view?id=Grass005) | ambientCG | Turf |
| [Fabric061](https://ambientcg.com/view?id=Fabric061) | ambientCG | Pitch matting |
| [Concrete049](https://ambientcg.com/view?id=Concrete049), [Concrete034](https://ambientcg.com/view?id=Concrete034) | ambientCG | Street, and posts |
| [Plaster007](https://ambientcg.com/view?id=Plaster007), [PaintedPlaster017](https://ambientcg.com/view?id=PaintedPlaster017) | ambientCG | Buildings |
| [Bricks105](https://ambientcg.com/view?id=Bricks105), [Bricks106A](https://ambientcg.com/view?id=Bricks106A) | ambientCG | Buildings |
| [Wood095](https://ambientcg.com/view?id=Wood095) | ambientCG | Bat, stumps and bails |
| [Fabric081C](https://ambientcg.com/view?id=Fabric081C), [Fabric086](https://ambientcg.com/view?id=Fabric086) | ambientCG | Team kits, caps and the ball |
| [rollershutter_door](https://polyhaven.com/a/rollershutter_door), [rollershutter_window_01](https://polyhaven.com/a/rollershutter_window_01) | Poly Haven | Shop fronts |
| [painted_wooden_bench](https://polyhaven.com/a/painted_wooden_bench), [wooden_crate_01](https://polyhaven.com/a/wooden_crate_01), [street_lamp_02](https://polyhaven.com/a/street_lamp_02) | Poly Haven | Around the box |
| [Applause in a large hall or church](https://opengameart.org/content/applause-in-a-large-hall-or-church) | OpenGameArt | Cheering (`S_Applause`) |
| [Crowd shouting/speaking ambience](https://opengameart.org/content/crowd-shoutingspeaking-ambience) | OpenGameArt | Background crowd (`S_Crowd`) |

Licence pages: [ambientCG](https://docs.ambientcg.com/license), [Poly Haven](https://polyhaven.com/license), [CC0](https://creativecommons.org/publicdomain/zero/1.0/). Textures are the 1K versions, to stay light on a MacBook Air.

## Made for this game

`Scripts/make_sounds_and_meshes.py` makes these from scratch:

- The bat, stumps, bails, cap and helmet
- The sounds of the bat, bounce, net, stumps, catch, throw, coin and menu

`Scripts/create_look.py` imports everything and builds the materials.

## Not used yet

Quixel Megascans are on [Fab](https://www.fab.com). Epic announced in November 2026 that they are free again, but they need an Epic sign-in and acceptance of Fab's licence. That has to be done by the account owner.
