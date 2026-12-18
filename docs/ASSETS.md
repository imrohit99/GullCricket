# Assets and licences

Where everything in `Content` came from, checked on 17 December 2026. Only the players need a credit, and all of it can be used in a game that is sold.

## Players

| Asset | Source | Licence |
|---|---|---|
| Seven people from the [Microsoft Rocketbox library](https://github.com/microsoft/Microsoft-Rocketbox): `Male_Adult_08`, `10`, `11`, `12`, `16`, `17` and `Female_Adult_17` (`Content/Characters/Rocketbox`) | Microsoft, on GitHub | [MIT](https://github.com/microsoft/Microsoft-Rocketbox/blob/master/LICENSE.md) |
| `A_Idle` and `A_Jog`, fitted to those people from Unreal's mannequin animations | Templates that come with Unreal Engine 5.9 | Unreal Engine EULA |

The MIT licence asks for its notice to be kept with copies, so it is in `docs/licenses/ROCKETBOX.txt`. Put it in the credits of any released game too. The EULA allows the animations in Unreal games, but not sharing the files publicly on their own.

`M_Player` recolours each person's own clothes into the team's kit and leaves skin and shoes alone, so the kits are just colour settings. The pads are our own model.

## Quixel Megascans

These came from [Fab](https://www.fab.com) at no cost on 16 December 2026, under the [Fab Standard License](https://www.fab.com/eula). The account owner approved accepting it.

| Asset | Used for | Name in `Content/Textures` |
|---|---|---|
| [Grass Cut](https://www.fab.com/listings/25b144b3-c2a4-4720-bfc0-1f062dc71eb1) | Turf | `T_GrassCut` |
| [Thai Packed Clay Road](https://www.fab.com/listings/ffc57cd3-71da-43c2-8dfe-6d4682b8ad23) | Pitch | `T_PackedClay` |
| [Cobblestone](https://www.fab.com/listings/4e7353f7-e487-4a9a-bfdd-8618a5ce5fe2) | Street | `T_Cobblestone` |
| [Brick Wall Worn](https://www.fab.com/listings/499d9ba7-f361-491c-b66e-c16c89bac34a) | Buildings | `T_BrickWorn` |
| [Brick Wall](https://www.fab.com/listings/d146cec9-ad9b-46ca-b4b7-8aa047e1b0b4) | Buildings | `T_BrickPainted` |
| [Cracked Wall Plaster](https://www.fab.com/listings/24afd982-72fd-4614-a49c-1c2a13399863) | Buildings | `T_PlasterCracked` |
| [Damaged Wall Plaster](https://www.fab.com/listings/8aac8806-896c-4243-b44a-605baae3dba2) | Buildings | `T_PlasterDamaged` |

The licence allows these in a game, sold or free, and in a private repo shared with people working on it. It does not allow sharing the textures on their own, so this is a second reason to **keep the GitHub repo private**. Do not mix them with GPL or Creative Commons ShareAlike content.

## Free downloads

All of these are CC0, which means public domain.

| Asset | Source | Used for |
|---|---|---|
| [Concrete034](https://ambientcg.com/view?id=Concrete034) | ambientCG | Posts |
| [Wood095](https://ambientcg.com/view?id=Wood095) | ambientCG | Bat, stumps and bails |
| [Fabric081C](https://ambientcg.com/view?id=Fabric081C), [Fabric086](https://ambientcg.com/view?id=Fabric086) | ambientCG | Team kits, caps and the ball |
| [rollershutter_door](https://polyhaven.com/a/rollershutter_door), [rollershutter_window_01](https://polyhaven.com/a/rollershutter_window_01) | Poly Haven | Shop fronts |
| [painted_wooden_bench](https://polyhaven.com/a/painted_wooden_bench), [wooden_crate_01](https://polyhaven.com/a/wooden_crate_01), [street_lamp_02](https://polyhaven.com/a/street_lamp_02) | Poly Haven | Around the box |
| [Applause in a large hall or church](https://opengameart.org/content/applause-in-a-large-hall-or-church) | OpenGameArt | Cheering (`S_Applause`) |
| [Crowd shouting/speaking ambience](https://opengameart.org/content/crowd-shoutingspeaking-ambience) | OpenGameArt | Background crowd (`S_Crowd`) |

Licence pages: [ambientCG](https://docs.ambientcg.com/license), [Poly Haven](https://polyhaven.com/license), [CC0](https://creativecommons.org/publicdomain/zero/1.0/). Textures are the 1K versions, to stay light on a MacBook Air.

## Made for this game

`Scripts/make_sounds_and_meshes.py` makes these from scratch:

- The bat, stumps, bails, cap, helmet and pads
- The sounds of the bat, bounce, net, stumps, catch, throw, coin and menu

`Scripts/create_players.py` imports the players and fits the animations. `Scripts/create_look.py` imports everything else and builds the materials.

## MetaHuman batter

`Content/Characters/MetaHumans` holds the batter's MetaHuman, made on 18 December 2026 in MetaHuman Creator inside Unreal 5.9 from the built-in "Victor" preset, made more athletic, and built with the UE Optimized pipeline at Low quality. `Common` is the shared MetaHuman content the build copies in. MetaHumans made this way are covered by the Unreal Engine EULA. Hair grooms were built but are not used, because the helmet covers the head.
