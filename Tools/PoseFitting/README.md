# Pose fitting tools

Kept for reference after the local working copies were removed on 19 December 2026. See docs/POSES.md for the method.

- `stills/`: the 2D passes. Apple Vision found joints in paused stills, and the fit scripts wrote the `Drive` table in `Source/GullCricket/Game/CricketPoses.cpp`. Their paths point at a scratch folder that no longer exists, so edit them before reuse.
- `mocap/`: the 3D pass with RGB MoCap (GVHMR). `analyze_lib.py` reads `initial_joints.npz` from an RGB MoCap project into game axes (cm, towards the bowler, off side, up), `series.py` and `elbows.py` print the measurements, `apply_mocap.py` writes the changes into the Drive table, and `record.sh` records a side-on clip from a build. The paths assume `~/RGBMoCap` and `~/RGBMoCap-work`.

RGB MoCap, its models (GVHMR and SMPL-X are non-commercial) and match footage are not in this repository.
