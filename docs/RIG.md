# The batter's rig

A detailed skeleton for the batter, in the style of modern sports games. It is bones and rig only. No body is fitted to it yet. In the game it can be shown as a stickman.

It is our own design. EA does not publish the rig of its football games, so it does not copy theirs.

## What is in it

333 bones, laid out in `Scripts/batter_rig_bones.py`:

| Group | Bones | What they are for |
|---|---|---|
| Skeleton | 25 | Pelvis, five spine bones, two neck bones, head, collarbones, arms, legs, heels and balls of the feet |
| Hands and toes | 70 | Every finger joint and palm bone, finger tips, and two joints in each toe |
| Twists | 36 | Spread the turn of a forearm or thigh along the limb, and fill out wrists and knuckles |
| Muscles | 74 | Chest, back, shoulders, arms, thighs and calves, with kneecaps and elbows, and breathing |
| Face | 52 | Eyes, eyelids, brows, nose, cheeks, lips, jaw, tongue and ears |
| Bat | 8 | Handle, blade in three parts, both edges and the toe |
| Pads and kit | 52 | Helmet and grille, gloves, pads and straps, sleeves and hems |
| Posing handles | 16 | Targets for the hands, feet, elbows, knees, eyes and the grip |

The main bones sit exactly where the Rocketbox batter's do, so the rig can be fitted to that model. Their names follow Unreal's mannequin (`spine_01`, `upperarm_l` and so on), so Unreal's own tools recognise the body, and animations made for the mannequin can be fitted to it.

## What is in Unreal

In `Content/Characters/BatterRig`:

- `SKM_BatterRig` and `SK_BatterRig`: the bones, with a coloured shape on each.
- `CR_BatterRig`: a Control Rig with 165 handles for posing in Sequencer. The arms and legs also have IK handles. Raise `Weight` on the four IK nodes to use them.
- `IK_BatterRig`: a full-body IK rig with goals at the hands and feet, for fitting animations from other skeletons.

`BatterRig.cpp` moves the rig in the game. It copies the main joints from a cricketer and works out the twists, muscles, face, toes, bat and kit from them.

## Seeing it

Start the game with `-GullRig`. It shows the rig on a dark stage for ten seconds, saves every frame to `Saved/Rig/frames`, and closes.

`gull.Stick 1` in the console draws the batter as a stickman during a real match, with a stick for each main bone and a ball for each joint. Left is blue and right is orange. `gull.Stick 0` brings the person back. `StickFigure.cpp` draws it.

To record a cover drive from the bowler's end, start the game with `-GullPlaytest=CoverDriver -GullRecord` and the console command `gull.View "800 -35 175 -8.6 180 30"`.

## On a MetaHuman

`gull.MetaHuman 1` draws the batter as a MetaHuman instead (`MetaHumanBatter.cpp`). Every MetaHuman bone that has the same name as a rig bone turns from rest as the rig's does, after first being swung at rest to point along the rig's bone, so the A-pose and the rig's rest pose need not match. The MetaHuman is grown to the rig's leg length, then its arms are bent to put the hands where the rig's hold the bat and its legs to put the feet where the rig's stand. The face copies the body's neck and head.

The meshes are `gull.MetaHumanBody`, `gull.MetaHumanFace` and `gull.MetaHumanOutfit` (empty leaves the face or clothes off). They default to our batter in `Content/Characters/MetaHumans/Batter/MH_Batter`, and any meshes on the MetaHuman body skeleton work. The clothes copy the body's bones, grown 10% about each bone so skin does not show through, and are coloured in the player's kit. The batter wears our helmet and pads on the `head` and `calf` bones. No groom is used, and the face is not animated. `gull.MetaHumanLOD` sets the level of detail (default 0) and `gull.MetaHumanFps 1` logs the frame rate every two seconds.

## Changing the bones

1. Edit `Scripts/batter_rig_bones.py` and run it with `<raw folder>/rig` as its output. It also rewrites `BatterRigBones.inl`.
2. Delete `Content/Characters/BatterRig`.
3. Run `Scripts/create_batter_rig.py` in Unreal, with `GULL_RAW` set to the raw folder.
4. Build the game.
