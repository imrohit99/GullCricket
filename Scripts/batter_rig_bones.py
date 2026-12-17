"""Lays out every bone of the batter's rig, and writes them as a model Unreal can import.

  python3 Scripts/batter_rig_bones.py <output folder>
It writes BatterRig.glb, where each bone carries its own diamond shape so the rig can be seen without a body, and
Source/GullCricket/Game/BatterRigBones.inl, which says what moves each bone.

Places are in cm in the body's own space: it faces +Y, its left is +X, and Z is up. They line up with the Rocketbox batter,
so the rig can be fitted to that model later. Names follow Unreal's own mannequin where it has the bone, so Unreal's tools,
retargeting and Fab animations recognise the body.

Every bone points down its own X. Elbows, knees and fingers are hinges about Z.
"""

import json
import math
import os
import struct
import sys

BONES = []          # name, parent, head, tip, group, rule
INDEX = {}


def add(name, parent, head, tip=None, group="body", rule="", size=None):
    if name in INDEX:
        raise ValueError(f"{name} is there twice")
    if parent and parent not in INDEX:
        raise ValueError(f"{name} comes before its parent {parent}")
    INDEX[name] = len(BONES)
    BONES.append(dict(name=name, parent=parent, head=tuple(map(float, head)), tip=tuple(map(float, tip)) if tip else None, group=group, rule=rule, size=size))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def plus(a, b):
    return tuple(x + y for x, y in zip(a, b))


# What moves a bone: follow <driver>, between <driver> <driver> <share>, or a special rule. Drivers are the body's main joints.
def follow(driver):
    return f"Follow|{driver}||0"


def between(a, b, share):
    return f"Between|{a}|{b}|{share}"


def twist(a, b, share):
    return f"Twist|{a}|{b}|{share}"


def muscle(a, joint, strength):
    return f"Muscle|{a}|{joint}|{strength}"


# ---- The trunk ----
add("root", None, (0, 0, 0), (0, 16, 0), "ik", "Root|||0")
add("pelvis", "root", (0, 0, 89.5), (0, -.2, 101.5), "body", follow("Bip01-Pelvis"))
SPINE = [(0, -.2, 101.5), (0, -.5, 109.2), (0, -.9, 116.8), (0, -1.4, 124.5), (0, -2.0, 132.1), (0, -1.3, 151.4)]
RULES = [follow("Bip01-Spine"), between("Bip01-Spine", "Bip01-Spine1", .5), follow("Bip01-Spine1"), between("Bip01-Spine1", "Bip01-Spine2", .5), follow("Bip01-Spine2")]
for i in range(5):
    add(f"spine_0{i + 1}", f"spine_0{i}" if i else "pelvis", SPINE[i], SPINE[i + 1], "body", RULES[i])
add("neck_01", "spine_05", (0, -1.2, 151.6), (0, -.2, 155.4), "body", follow("Bip01-Neck"))
add("neck_02", "neck_01", (0, -.2, 155.4), (0, .8, 158.7), "body", between("Bip01-Neck", "Bip01-Head", .5))
add("head", "neck_02", (0, .8, 158.7), (0, 1.6, 181), "body", follow("Bip01-Head"), 1.1)

S1, S2, HEAD, NECK, PEL = "Bip01-Spine1", "Bip01-Spine2", "Bip01-Head", "Bip01-Neck", "Bip01-Pelvis"
add("sternum", "spine_05", (0, 8.5, 137), (0, 10.5, 125), "muscle", follow(S2))
add("chest_breath", "spine_05", (0, 9.5, 131), (0, 13.5, 131), "muscle", "Breath|Bip01-Spine2||1.0")
add("belly_breath", "spine_02", (0, 9.5, 109), (0, 13.5, 109), "muscle", "Breath|Bip01-Spine||0.7")
add("abs_upper", "spine_03", (0, 10.2, 119), (0, 10.2, 112), "muscle", follow(S1))
add("abs_lower", "spine_01", (0, 10, 105), (0, 9.4, 97), "muscle", follow("Bip01-Spine"))
add("throat", "neck_01", (0, 4.8, 151.5), (0, 5.6, 156), "muscle", follow(NECK))

for side, x, rb in (("l", 1, "L"), ("r", -1, "R")):
    def at(a, b, c, x=x):
        return (a * x, b, c)

    def rbone(name, rb=rb):
        return f"Bip01-{rb}-{name}"
    s = f"_{side}"
    CLAV, UP, LOW, HAND = rbone("Clavicle"), rbone("UpperArm"), rbone("Forearm"), rbone("Hand")
    THIGH, CALF, FOOT = rbone("Thigh"), rbone("Calf"), rbone("Foot")
    SH, EL, WR = at(21.04, -2.54, 142.81), at(41.61, -1.92, 122.99), at(58.76, 8.09, 104.56)
    HIP, KN, AN = at(8.84, 0, 89.52), at(10.95, 1.63, 49.7), at(11.7, -1.45, 10.16)

    # Trunk muscles.
    add("trap" + s, "spine_05", at(5, -5, 148), at(14, -5, 145), "muscle", between(S2, CLAV, .5))
    add("pec" + s, "spine_05", at(4, 8.6, 134), at(16, 5, 138), "muscle", between(S2, UP, .25))
    add("lat" + s, "spine_04", at(9, -8.6, 121), at(17.5, -5, 135), "muscle", between(S2, UP, .2))
    add("serratus" + s, "spine_04", at(13.5, 3.4, 122), at(14.5, 1.5, 130), "muscle", between(S1, S2, .6))
    add("oblique" + s, "spine_02", at(12, 4.6, 106), at(13, 3.4, 116), "muscle", between(PEL, S1, .5))
    add("erector" + s, "spine_02", at(4, -8.6, 104), at(4, -9, 122), "muscle", between("Bip01-Spine", S2, .4))
    add("sternomastoid" + s, "neck_01", at(3, 3.4, 148), at(5.6, .6, 160), "muscle", between(NECK, HEAD, .5))

    # Arm.
    add("clavicle" + s, "spine_05", at(7.28, -2.36, 145.94), SH, "body", follow(CLAV))
    add("scapula" + s, "clavicle" + s, at(10.5, -9.4, 139), at(8.6, -9.8, 124.5), "muscle", between(S2, CLAV, .75))
    add("upperarm" + s, "clavicle" + s, SH, EL, "body", follow(UP))
    for i in range(3):
        add(f"upperarm_twist_0{i + 1}{s}", "upperarm" + s, mix(SH, EL, .08 + i * .3), mix(SH, EL, .33 + i * .3), "twist", twist(CLAV, UP, round(.3 + i * .3, 2)), 2.5)
    add("deltoid_front" + s, "upperarm" + s, at(21, 3, 143), at(27, 2.8, 134), "muscle", between(CLAV, UP, .5))
    add("deltoid_side" + s, "upperarm" + s, at(24, -2, 146), at(31, -1.5, 137), "muscle", between(CLAV, UP, .5))
    add("deltoid_back" + s, "upperarm" + s, at(21, -7.6, 143), at(27, -6.4, 134), "muscle", between(CLAV, UP, .5))
    add("bicep" + s, "upperarm" + s, at(28.5, 2.6, 136.6), at(36.5, 2.8, 128.6), "muscle", muscle(UP, LOW, .55))
    add("tricep" + s, "upperarm" + s, at(27, -6.4, 136), at(36, -5.8, 127), "muscle", muscle(UP, LOW, .25))
    add("lowerarm" + s, "upperarm" + s, EL, WR, "body", follow(LOW))
    for i in range(3):
        add(f"lowerarm_twist_0{i + 1}{s}", "lowerarm" + s, mix(EL, WR, .08 + i * .3), mix(EL, WR, .33 + i * .3), "twist", twist(LOW, HAND, round(.2 + i * .3, 2)), 2.5)
    add("elbow" + s, "lowerarm" + s, at(41.2, -5.6, 122), at(41, -9.2, 121.2), "muscle", between(UP, LOW, .5))
    add("forearm_flexor" + s, "lowerarm" + s, at(44.6, 3.6, 120), at(51, 6.6, 113), "muscle", muscle(LOW, HAND, .4))
    add("forearm_extensor" + s, "lowerarm" + s, at(46.8, -2.4, 120.6), at(53, 1.6, 113.6), "muscle", muscle(LOW, HAND, .3))
    add("wrist_inner" + s, "hand" + s if "hand" + s in INDEX else "lowerarm" + s, at(57, 9.6, 103.6), at(58.8, 10.6, 101.8), "twist", between(LOW, HAND, .5))
    add("wrist_outer" + s, "lowerarm" + s, at(59.6, 5.6, 106.4), at(61.4, 6.6, 104.6), "twist", between(LOW, HAND, .5))

    # Hand.
    add("hand" + s, "lowerarm" + s, WR, at(64.2, 10.4, 98), "hand", follow(HAND))
    FINGERS = dict(index=([(63.81, 13.31, 98.12), (65.13, 14.24, 95.44), (65.75, 14.85, 93.23)], 1), middle=([(64.64, 11.12, 97.65), (66.02, 12.1, 94.25), (66.68, 12.84, 91.58)], 2),
                   ring=([(64.7, 8.86, 97.46), (65.66, 9.77, 94.36), (66.11, 10.43, 92.05)], 3), pinky=([(63.95, 6.84, 97.27), (64.28, 7.54, 94.46), (64.39, 7.92, 92.98)], 4))
    for finger, (joints, n) in FINGERS.items():
        joints = [at(*j) for j in joints]
        base = mix(WR, joints[0], .28)
        add(f"{finger}_metacarpal{s}", "hand" + s, base, joints[0], "hand", follow(HAND))
        end = plus(joints[2], tuple(q * .95 for q in plus(joints[2], tuple(-v for v in joints[1]))))
        for i in range(3):
            add(f"{finger}_0{i + 1}{s}", f"{finger}_metacarpal{s}" if i == 0 else f"{finger}_0{i}{s}", joints[i], joints[i + 1] if i < 2 else end, "hand", follow(rbone(f"Finger{n}" + ("" if i == 0 else str(i)))))
        add(f"{finger}_tip{s}", f"{finger}_03{s}", end, None, "hand", follow(rbone(f"Finger{n}2")), .5)
        add(f"{finger}_knuckle{s}", f"{finger}_01{s}", plus(joints[0], at(1.2, 0, .7)), None, "twist", between(HAND, rbone(f"Finger{n}"), .5), .5)
    T = [at(58.86, 11.86, 102.67), at(58.7, 13.75, 100.58), at(58.86, 15.33, 97.92)]
    tend = plus(T[2], tuple(q * .9 for q in plus(T[2], tuple(-v for v in T[1]))))
    for i in range(3):
        add(f"thumb_0{i + 1}{s}", "hand" + s if i == 0 else f"thumb_0{i}{s}", T[i], T[i + 1] if i < 2 else tend, "hand", follow(rbone("Finger0" + ("" if i == 0 else str(i)))))
    add(f"thumb_tip{s}", f"thumb_03{s}", tend, None, "hand", follow(rbone("Finger02")), .5)
    add(f"thumb_pad{s}", "hand" + s, at(60.4, 12.4, 100), at(60.6, 13.4, 98.2), "muscle", between(HAND, rbone("Finger0"), .5))
    add(f"palm_cup{s}", "hand" + s, at(61.2, 7.6, 99.8), at(62.6, 7, 98), "muscle", follow(HAND))

    # Leg.
    add("thigh" + s, "pelvis", HIP, KN, "body", follow(THIGH))
    for i in range(3):
        add(f"thigh_twist_0{i + 1}{s}", "thigh" + s, mix(HIP, KN, .08 + i * .3), mix(HIP, KN, .33 + i * .3), "twist", twist(PEL, THIGH, round(.3 + i * .3, 2)), 2.5)
    add("glute" + s, "pelvis", at(8, -10, 92), at(10, -10.6, 82), "muscle", between(PEL, THIGH, .4))
    add("hip_flexor" + s, "pelvis", at(8.6, 7.6, 92), at(9.6, 8.2, 83), "muscle", between(PEL, THIGH, .5))
    add("hip_side" + s, "pelvis", at(15.4, 0, 93), at(16.6, 0, 84), "muscle", between(PEL, THIGH, .5))
    add("adductor" + s, "thigh" + s, at(4.4, .4, 81), at(6, .8, 67), "muscle", between(PEL, THIGH, .7))
    add("quad_mid" + s, "thigh" + s, at(10, 8, 78), at(11, 8, 60), "muscle", muscle(THIGH, CALF, .3))
    add("quad_outer" + s, "thigh" + s, at(15, 4.6, 75), at(15, 5, 58), "muscle", muscle(THIGH, CALF, .3))
    add("quad_inner" + s, "thigh" + s, at(6.4, 5.4, 68), at(7.6, 5.6, 56), "muscle", muscle(THIGH, CALF, .3))
    add("hamstring_outer" + s, "thigh" + s, at(12.6, -6.4, 76), at(13.2, -4.6, 56), "muscle", muscle(THIGH, CALF, .35))
    add("hamstring_inner" + s, "thigh" + s, at(7, -6.4, 76), at(8, -4.6, 56), "muscle", muscle(THIGH, CALF, .35))
    add("calf" + s, "thigh" + s, KN, AN, "body", follow(CALF))
    for i in range(3):
        add(f"calf_twist_0{i + 1}{s}", "calf" + s, mix(KN, AN, .08 + i * .3), mix(KN, AN, .33 + i * .3), "twist", twist(CALF, FOOT, round(.2 + i * .3, 2)), 2.5)
    add("kneecap" + s, "calf" + s, at(11, 7.6, 51), at(11, 7.8, 46), "muscle", between(THIGH, CALF, .5))
    add("knee_back" + s, "calf" + s, at(11, -4.6, 50), at(11, -4.8, 46), "muscle", between(THIGH, CALF, .5))
    add("calf_outer" + s, "calf" + s, at(13.8, -5, 42), at(13.2, -4.4, 29), "muscle", muscle(CALF, FOOT, .5))
    add("calf_inner" + s, "calf" + s, at(8.4, -5, 42), at(9.4, -4.4, 27), "muscle", muscle(CALF, FOOT, .5))
    add("shin" + s, "calf" + s, at(11.2, 4.8, 38), at(11.4, 3.6, 20), "muscle", follow(CALF))
    add("achilles" + s, "calf" + s, at(11.6, -6, 18), at(11.8, -6.6, 8), "muscle", between(CALF, FOOT, .5))

    # Foot.
    BALL = at(14.4, 11.2, 2.4)
    add("foot" + s, "calf" + s, AN, BALL, "body", follow(FOOT))
    add("heel" + s, "foot" + s, at(11, -6.6, 3), at(11, -8.6, 1), "body", follow(FOOT))
    add("instep" + s, "foot" + s, at(12.6, 4, 7.6), at(13.8, 9.4, 4.8), "muscle", follow(FOOT))
    add("ball" + s, "foot" + s, BALL, at(15.8, 16.4, 1.6), "body", f"Toe|{FOOT}||0")
    TOES = [("bigtoe", 12.6, 17.6), ("indextoe", 14.2, 17.8), ("middletoe", 15.6, 17.2), ("ringtoe", 16.9, 16.3), ("littletoe", 18.1, 15.2)]
    for toe, tx, ty in TOES:
        a = at(tx, ty - 2.6, 1.9)
        b, c = at(tx + .2, ty, 1.6), at(tx + .35, ty + 2.2, 1.2)
        add(f"{toe}_01{s}", "ball" + s, a, b, "hand", f"Toe|{FOOT}||0")
        add(f"{toe}_02{s}", f"{toe}_01{s}", b, c, "hand", f"Toe|{FOOT}||0")

# ---- The face ----
F = follow(HEAD)
add("face_root", "head", (0, 8, 165), (0, 10.6, 165), "face", F)
add("jaw", "face_root", (0, 2.54, 161.8), (0, 11.4, 156.6), "face", "Jaw|Bip01-Head||1")
add("chin", "jaw", (0, 11.6, 157), (0, 13.4, 156.6), "face", "Jaw|Bip01-Head||1")
add("teeth_lower", "jaw", (0, 9.4, 159.8), (0, 11.4, 159.8), "face", "Jaw|Bip01-Head||1")
add("teeth_upper", "face_root", (0, 9.4, 161.8), (0, 11.4, 161.8), "face", F)
for i in range(3):
    add(f"tongue_0{i + 1}", f"tongue_0{i}" if i else "jaw", (0, 5.6 + i * 1.9, 160.6), (0, 7.5 + i * 1.9, 160.6), "face", "Jaw|Bip01-Head||1")
add("lip_upper", "face_root", (0, 13.3, 162), (0, 14.4, 162), "face", F)
add("lip_lower", "jaw", (0, 13.2, 160.5), (0, 14.3, 160.4), "face", "Jaw|Bip01-Head||1")
add("nose", "face_root", (0, 13.4, 166.6), (0, 15.4, 164.6), "face", F)
add("nose_bridge", "face_root", (0, 12.4, 169.4), (0, 13.4, 167.4), "face", F)
add("brow_mid", "face_root", (0, 12.6, 170), (0, 13.7, 170.2), "face", F)
add("forehead", "face_root", (0, 12, 174), (0, 13, 174.4), "face", F)
for side, x in (("l", 1), ("r", -1)):
    def at(a, b, c, x=x):
        return (a * x, b, c)
    s = f"_{side}"
    J = "Jaw|Bip01-Head||0.5"
    add("eye" + s, "face_root", at(3.19, 9.4, 168.6), at(3.19, 12, 168.6), "face", "Eye|Bip01-Head||1")
    add("pupil" + s, "eye" + s, at(3.19, 11.2, 168.6), None, "face", "Eye|Bip01-Head||1", .35)
    add("eyelid_upper" + s, "face_root", at(3.34, 10.2, 169.3), at(3.34, 11.8, 169.3), "face", "Lid|Bip01-Head||-1")
    add("eyelid_lower" + s, "face_root", at(3.41, 10.2, 167.7), at(3.41, 11.8, 167.6), "face", "Lid|Bip01-Head||0.3")
    add("eye_corner_inner" + s, "face_root", at(1.7, 11, 168.4), None, "face", F, .35)
    add("eye_corner_outer" + s, "face_root", at(5, 9.8, 168.6), None, "face", F, .35)
    add("brow_inner" + s, "face_root", at(2.2, 12.1, 170.3), at(2.2, 13.2, 170.5), "face", F)
    add("brow_peak" + s, "face_root", at(3.8, 11.7, 170.9), at(3.8, 12.8, 171.1), "face", F)
    add("brow_outer" + s, "face_root", at(5.4, 10.5, 170), at(5.6, 11.6, 170.1), "face", F)
    add("cheek_upper" + s, "face_root", at(4.3, 11.4, 166.2), at(4.6, 12.5, 166.2), "face", F)
    add("cheek_lower" + s, "face_root", at(5, 9.6, 162.4), at(5.6, 10.6, 162.2), "face", J)
    add("smile_line" + s, "face_root", at(3.1, 12.2, 163.6), at(3.4, 13.2, 163.4), "face", J)
    add("nostril" + s, "face_root", at(1.3, 13, 164.9), at(1.6, 13.9, 164.5), "face", F)
    add("lip_upper" + s, "face_root", at(1.43, 13.1, 161.9), at(1.5, 14, 161.9), "face", F)
    add("lip_lower" + s, "jaw", at(1.4, 13, 160.6), at(1.5, 13.9, 160.5), "face", "Jaw|Bip01-Head||1")
    add("lip_corner" + s, "face_root", at(2.77, 12, 161.2), at(3.2, 12.8, 161.1), "face", J)
    add("jaw_muscle" + s, "jaw", at(5.72, 5.6, 160.6), at(5.6, 6.6, 157.6), "face", J)
    add("temple" + s, "face_root", at(6.4, 5.4, 170.6), at(7.2, 5.6, 170.8), "face", F)
    add("ear" + s, "head", at(7.6, .6, 166.8), at(8.8, -.8, 168.4), "face", F)

# ---- The bat, held at the middle of the grip. It hangs down and faces +X here, and moves as one with the hands ----
B = "Bat|||0"
BAT = (45, 40, 90)
add("bat", "root", BAT, plus(BAT, (0, 0, -18)), "bat", B)
add("bat_handle_top", "bat", plus(BAT, (0, 0, 12)), plus(BAT, (0, 0, 2)), "bat", B)
add("grip_top_hand", "bat", plus(BAT, (0, 0, 5)), None, "ik", B, .9)
add("grip_bottom_hand", "bat", plus(BAT, (0, 0, -6.5)), None, "ik", B, .9)
for i, (a, b) in enumerate(((-18, -38), (-38, -57), (-57, -76))):
    add(f"bat_blade_0{i + 1}", "bat" if i == 0 else f"bat_blade_0{i}", plus(BAT, (0, 0, a)), plus(BAT, (0, 0, b)), "bat", B)
add("bat_shoulder_off", "bat_blade_01", plus(BAT, (0, 5.2, -24)), plus(BAT, (0, 5.2, -68)), "bat", B)
add("bat_shoulder_leg", "bat_blade_01", plus(BAT, (0, -5.2, -24)), plus(BAT, (0, -5.2, -68)), "bat", B)
add("bat_sweet_spot", "bat_blade_02", plus(BAT, (1.8, 0, -55)), plus(BAT, (6, 0, -55)), "ik", B)
add("bat_toe", "bat_blade_03", plus(BAT, (0, 0, -76)), None, "bat", B, .9)

# ---- What the batter wears ----
K = "kit"
add("helmet", "head", (0, 1, 176), (0, 1, 185), K, F)
add("helmet_peak", "helmet", (0, 12, 173.4), (0, 19, 172.8), K, F)
add("helmet_back", "helmet", (0, -10, 172), (0, -12, 165), K, F)
add("grille_top", "helmet", (0, 18, 170.4), (0, 18.8, 165.6), K, F)
add("grille_bottom", "grille_top", (0, 18.8, 165.6), (0, 15.6, 158), K, F)
add("chin_strap", "helmet", (0, 7, 155), (0, 10, 154.6), K, "Jaw|Bip01-Head||0.7")
add("collar_front", "spine_05", (0, 6.8, 148), (0, 8.6, 146.6), K, follow(S2))
add("collar_back", "spine_05", (0, -7, 152), (0, -8, 150), K, follow(S2))
add("shirt_hem_front", "pelvis", (0, 12, 92), (0, 12.6, 86), K, between("Bip01-Spine", PEL, .6))
add("shirt_hem_back", "pelvis", (0, -12, 92), (0, -12.6, 86), K, between("Bip01-Spine", PEL, .6))
for side, x, rb in (("l", 1, "L"), ("r", -1, "R")):
    def at(a, b, c, x=x):
        return (a * x, b, c)
    s = f"_{side}"
    UP, LOW, HAND, THIGH, CALF, FOOT = (f"Bip01-{rb}-{n}" for n in ("UpperArm", "Forearm", "Hand", "Thigh", "Calf", "Foot"))
    add("helmet_ear" + s, "helmet", at(9.6, 1, 170), at(9.6, 2.4, 163), K, F)
    add("sleeve_top" + s, "upperarm" + s, at(31, -1, 139), at(35, -1, 135), K, follow(UP))
    add("sleeve_under" + s, "upperarm" + s, at(26, -2, 131), at(30, -2, 127), K, between("Bip01-Spine2", UP, .8))
    add("shirt_hem" + s, "pelvis", at(15.6, 0, 92), at(16.4, 0, 86), K, between("Bip01-Spine", PEL, .6))
    add("thigh_guard" + s, "thigh" + s, at(13.4, 8.4, 80), at(14, 8.6, 66), K, follow(THIGH))
    add("pad_top" + s, "calf" + s, at(11, 10.6, 52), at(11, 11, 66), K, between(THIGH, CALF, .8))
    add("pad_knee" + s, "calf" + s, at(11, 11.4, 52), at(11, 11.6, 43), K, follow(CALF))
    add("pad_shin" + s, "calf" + s, at(11.1, 10.6, 43), at(11.4, 8.6, 16), K, follow(CALF))
    add("pad_wing" + s, "pad_knee" + s, at(18.6, 4.6, 52), at(18.4, 5, 24), K, follow(CALF))
    add("pad_instep" + s, "foot" + s, at(11.8, 7.4, 13), at(13, 10.6, 8), K, between(CALF, FOOT, .6))
    for i, z in enumerate((46, 32, 18)):
        add(f"pad_strap_0{i + 1}{s}", "calf" + s, at(11.2, -7.6, z), at(14.2, -7.2, z), K, follow(CALF))
    add("trouser_hem" + s, "calf" + s, at(11.6, -5.6, 11), at(11.7, -6.4, 7), K, between(CALF, FOOT, .4))
    add("glove_cuff" + s, "lowerarm" + s, at(55.4, 2.8, 110.4), at(58.4, 4.8, 106.8), K, between(LOW, HAND, .6))
    add("glove_back" + s, "hand" + s, at(62.4, 8, 103), at(66, 9.6, 98.6), K, follow(HAND))
    for n, finger in ((1, "index"), (2, "middle"), (3, "ring"), (4, "pinky")):
        j = next(b for b in BONES if b["name"] == f"{finger}_01{s}")["head"]
        add(f"glove_{finger}{s}", f"{finger}_01{s}", plus(j, at(2.4, .2, 0)), plus(j, at(3.6, 1.1, -3)), K, follow(f"Bip01-{rb}-Finger{n}"))
    add("glove_thumb" + s, "thumb_02" + s, at(57, 15, 100.6), at(57, 16.6, 98), K, follow(f"Bip01-{rb}-Finger01"))

# ---- Handles for posing: hands, feet, elbows, knees, eyes and ball ----
add("ik_foot_root", "root", (0, 0, 0), None, "ik", "Root|||0", 1.2)
add("ik_hand_root", "root", (0, 0, 0), None, "ik", "Root|||0", 1.2)
add("ik_hand_bat", "ik_hand_root", BAT, None, "ik", B, 1.2)
for side, x, rb in (("l", 1, "L"), ("r", -1, "R")):
    s = f"_{side}"
    add("ik_foot" + s, "ik_foot_root", (11.7 * x, -1.45, 10.16), None, "ik", follow(f"Bip01-{rb}-Foot"), 1.6)
    add("ik_hand" + s, "ik_hand_bat", (58.76 * x, 8.09, 104.56), None, "ik", follow(f"Bip01-{rb}-Hand"), 1.6)
    add("pole_elbow" + s, "root", (47 * x, -32, 118), None, "ik", between(f"Bip01-{rb}-UpperArm", f"Bip01-{rb}-Forearm", .5), 1.8)
    add("pole_knee" + s, "root", (11 * x, 45, 50), None, "ik", between(f"Bip01-{rb}-Thigh", f"Bip01-{rb}-Calf", .5), 1.8)
add("look_target", "root", (0, 70, 168), None, "ik", "Look|||0", 2.2)


# ---- Writing it all out ----
COLORS = dict(body=(.93, .93, .9), twist=(.1, .75, .95), muscle=(.95, .22, .16), hand=(.98, .78, .2), face=(.95, .45, .75), bat=(.85, .6, .3), kit=(.3, .85, .4), ik=(.65, .4, 1))


def unit(v):
    n = math.sqrt(sum(q * q for q in v))
    return tuple(q / n for q in v)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def axes(bone):
    """X down the bone and Z along the hinge, which is across the body except where the bone points that way itself."""
    x = unit(tuple(t - h for t, h in zip(bone["tip"], bone["head"]))) if bone["tip"] else (0, 0, 1)
    guess = (1, 0, 0) if abs(x[0]) < .9 else (0, 1, 0)
    z = unit(tuple(g - x[i] * dot(guess, x) for i, g in enumerate(guess)))
    y = cross(z, x)
    return x, y, z


def quaternion(x, y, z):
    """From a rotation whose columns are x, y and z."""
    m = [[x[i], y[i], z[i]] for i in range(3)]
    t = m[0][0] + m[1][1] + m[2][2]
    if t > 0:
        s = math.sqrt(t + 1) * 2
        return ((m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4)
    i = max(range(3), key=lambda k: m[k][k])
    j, k = (i + 1) % 3, (i + 2) % 3
    s = math.sqrt(m[i][i] - m[j][j] - m[k][k] + 1) * 2
    q = [0, 0, 0, (m[k][j] - m[j][k]) / s]
    q[i], q[j], q[k] = s / 4, (m[j][i] + m[i][j]) / s, (m[k][i] + m[i][k]) / s
    return tuple(q)


def to_gltf(v):
    """glTF is in metres with Y up. Swapping Y and Z also swaps its handedness to Unreal's."""
    return (v[0], v[2], v[1])


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    groups = list(COLORS)
    shapes = {g: ([], [], [], []) for g in groups}      # points, normals, joints, triangles
    for number, b in enumerate(BONES):
        x, y, z = axes(b)
        length = math.dist(b["head"], b["tip"]) if b["tip"] else 0
        wide = b["size"] or max(.28, min(length * .11, 2.3)) * (.75 if b["group"] in ("muscle", "kit", "twist") else 1)
        ring = length * .16 if length else wide
        long = length or wide * 2
        start = b["head"] if length else tuple(h - x[i] * wide for i, h in enumerate(b["head"]))
        p = [start] + [tuple(start[i] + x[i] * ring + (y[i] * cy + z[i] * cz) * wide for i in range(3)) for cy, cz in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
        p.append(tuple(start[i] + x[i] * long for i in range(3)))
        points, normals, joints, triangles = shapes[b["group"]]
        middle = tuple(start[i] + x[i] * ring for i in range(3))
        for tri in [(0, k, k % 4 + 1) for k in range(1, 5)] + [(5, k % 4 + 1, k) for k in range(1, 5)]:
            a, c, d = (p[q] for q in tri)
            n = unit(cross(tuple(c[i] - a[i] for i in range(3)), tuple(d[i] - a[i] for i in range(3))))
            centre = tuple((a[i] + c[i] + d[i]) / 3 - middle[i] for i in range(3))
            if dot(n, centre) < 0:
                c, d, n = d, c, tuple(-q for q in n)
            first = len(points)
            for q in (a, c, d):
                points.append(to_gltf(tuple(v / 100 for v in q)))
                normals.append(to_gltf(n))
                joints.append(number)
            # The swap of two axes turns the triangles inside out, so wind them the other way.
            triangles += [first, first + 2, first + 1]

    blob = bytearray()
    views, accessors = [], []

    def store(data, fmt, kind, component, target=None, bounds=None):
        while len(blob) % 4:
            blob.append(0)
        at = len(blob)
        for row in data:
            blob.extend(struct.pack(fmt, *(row if isinstance(row, (tuple, list)) else (row,))))
        views.append(dict(buffer=0, byteOffset=at, byteLength=len(blob) - at, **({"target": target} if target else {})))
        accessors.append(dict(bufferView=len(views) - 1, componentType=component, count=len(data), type=kind, **(bounds or {})))
        return len(accessors) - 1

    primitives = []
    for g in groups:
        points, normals, joints, triangles = shapes[g]
        lo, hi = [min(p[i] for p in points) for i in range(3)], [max(p[i] for p in points) for i in range(3)]
        primitives.append(dict(material=groups.index(g), indices=store(triangles, "<I", "SCALAR", 5125, 34963), attributes=dict(
            POSITION=store(points, "<3f", "VEC3", 5126, 34962, dict(min=lo, max=hi)), NORMAL=store(normals, "<3f", "VEC3", 5126, 34962),
            TEXCOORD_0=store([(0, 0)] * len(points), "<2f", "VEC2", 5126, 34962),
            JOINTS_0=store([(j, 0, 0, 0) for j in joints], "<4H", "VEC4", 5123, 34962), WEIGHTS_0=store([(1, 0, 0, 0)] * len(points), "<4f", "VEC4", 5126, 34962))))

    # Each joint is stored relative to its parent, and the inverse of its place puts the shapes back.
    nodes, inverse = [], []
    frames = [axes(b) for b in BONES]
    for b, (x, y, z) in zip(BONES, frames):
        local_axes, place = (x, y, z), b["head"]
        if b["parent"]:
            px, py, pz = frames[INDEX[b["parent"]]]
            parent = BONES[INDEX[b["parent"]]]["head"]
            d = tuple(h - q for h, q in zip(place, parent))
            place = (dot(d, px), dot(d, py), dot(d, pz))
            local_axes = tuple((dot(v, px), dot(v, py), dot(v, pz)) for v in (x, y, z))
        # A rotation seen through the swap of axes: swap what goes in and what comes out.
        gx, gy, gz = to_gltf(local_axes[0]), to_gltf(local_axes[2]), to_gltf(local_axes[1])
        nodes.append(dict(name=b["name"], translation=[v / 100 for v in to_gltf(place)], rotation=list(quaternion(gx, gy, gz))))
        cols = [to_gltf(x), to_gltf(z), to_gltf(y)]
        head = [v / 100 for v in to_gltf(b["head"])]
        rows = [[*c, -dot(c, head)] for c in cols] + [[0, 0, 0, 1]]
        inverse.append([rows[r][c] for c in range(4) for r in range(4)])
    for i, b in enumerate(BONES):
        children = [INDEX[c["name"]] for c in BONES if c["parent"] == b["name"]]
        if children:
            nodes[i]["children"] = children
    nodes.append(dict(name="SKM_BatterRig", mesh=0, skin=0))
    gltf = dict(asset=dict(version="2.0", generator="GullCricket batter rig"), scene=0, scenes=[dict(nodes=[0, len(BONES)])], nodes=nodes,
                meshes=[dict(name="SKM_BatterRig", primitives=primitives)], skins=[dict(name="SK_BatterRig", skeleton=0, joints=list(range(len(BONES))), inverseBindMatrices=store(inverse, "<16f", "MAT4", 5126))],
                materials=[dict(name=f"Rig_{g}", pbrMetallicRoughness=dict(baseColorFactor=[*COLORS[g], 1])) for g in groups], bufferViews=views, accessors=accessors, buffers=[dict(byteLength=len(blob))])
    while len(blob) % 4:
        blob.append(0)
    gltf["buffers"][0]["byteLength"] = len(blob)
    text = json.dumps(gltf, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    with open(f"{out}/BatterRig.glb", "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(text) + 8 + len(blob)))
        f.write(struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(blob), 0x004E4942) + blob)

    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../Source/GullCricket/Game/BatterRigBones.inl")
    with open(here, "w") as f:
        f.write("// Made by Scripts/batter_rig_bones.py. Change the bones there, not here.\n// Name, rule, first driver, second driver, amount.\n")
        for b in BONES:
            kind, first, second, amount = b["rule"].split("|")
            f.write('{ TEXT("%s"), ERigRule::%s, TEXT("%s"), TEXT("%s"), %sf },\n' % (b["name"], kind, first, second, float(amount)))
    with open(f"{out}/bones.json", "w") as f:
        json.dump([dict(name=b["name"], parent=b["parent"], group=b["group"], head=b["head"]) for b in BONES], f)
    count = {g: sum(b["group"] == g for b in BONES) for g in groups}
    print(len(BONES), "bones", count)


main()
