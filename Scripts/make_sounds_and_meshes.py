"""Makes GullCricket's own sounds and cricket shapes from scratch, using only Python.

  python3 Scripts/make_sounds_and_meshes.py <output folder>
It writes sounds/*.wav and models/*.obj for create_look.py to import.
"""

import math
import os
import random
import struct
import sys
import wave

OUT = sys.argv[1]
RATE = 44100
os.makedirs(f"{OUT}/sounds", exist_ok=True)
os.makedirs(f"{OUT}/models", exist_ok=True)
random.seed(7)


def save(name, samples, peak=0.9):
    top = max(1e-6, max(abs(s) for s in samples))
    data = b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s / top * peak)) * 32767)) for s in samples)
    with wave.open(f"{OUT}/sounds/{name}.wav", "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(data)


def ring(seconds, partials, noise=0.0, noise_decay=200.0, attack=0.0005):
    """Struck-object sound: decaying tones plus a burst of noise. Partials are (hertz, level, decay)."""
    samples = []
    low = 0.0
    for n in range(int(seconds * RATE)):
        t = n / RATE
        value = sum(level * math.exp(-decay * t) * math.sin(2 * math.pi * hertz * t) for hertz, level, decay in partials)
        low += 0.5 * (random.uniform(-1, 1) - low)
        value += noise * low * math.exp(-noise_decay * t)
        samples.append(value * min(1.0, t / attack))
    return samples


def mix(*parts):
    """Adds sounds together. Each part is (start in seconds, level, samples)."""
    length = max(int(start * RATE) + len(samples) for start, _, samples in parts)
    total = [0.0] * length
    for start, level, samples in parts:
        offset = int(start * RATE)
        for index, sample in enumerate(samples):
            total[offset + index] += level * sample
    return total


# A tennis ball on willow: a short woody knock. A clean hit is fuller and an edge is thin.
save("S_BatClean", ring(0.35, [(410, 1.0, 38), (905, 0.7, 55), (1640, 0.45, 80), (170, 0.6, 30)], 1.2, 260))
save("S_BatEdge", ring(0.16, [(1250, 0.6, 90), (2300, 0.5, 130)], 1.0, 320), 0.55)
save("S_Bounce", ring(0.16, [(150, 1.0, 45), (310, 0.4, 70)], 0.6, 150), 0.6)
save("S_Catch", ring(0.14, [(210, 0.8, 60), (480, 0.4, 90)], 1.6, 110), 0.7)
save("S_Throw", [0.35 * math.sin(math.pi * n / 7000) ** 2 * random.uniform(-1, 1) for n in range(7000)], 0.25)

knock = lambda hertz: ring(0.3, [(hertz, 1.0, 24), (hertz * 2.3, 0.6, 38), (hertz * 3.9, 0.3, 60)], 0.9, 220)
save("S_Stumps", mix((0.0, 1.0, knock(620)), (0.045, 0.8, knock(760)), (0.11, 0.6, knock(540)), (0.24, 0.35, knock(880)), (0.33, 0.25, knock(700))))

# The net: a soft rattle that dies away.
rattle = []
slow = 0.0
for n in range(int(0.6 * RATE)):
    t = n / RATE
    slow += 0.25 * (random.uniform(-1, 1) - slow)
    rattle.append(slow * math.exp(-7 * t) * (0.6 + 0.4 * math.sin(2 * math.pi * 23 * t)) * min(1.0, t / 0.01))
save("S_Net", mix((0.0, 1.0, rattle), (0.0, 0.25, ring(0.3, [(95, 1.0, 22)]))), 0.6)

save("S_Click", ring(0.06, [(1400, 1.0, 110), (2100, 0.4, 150)]), 0.35)
save("S_Coin", ring(1.1, [(3150, 1.0, 5), (4720, 0.6, 7), (7340, 0.3, 10)], 0.2, 400), 0.4)


class Mesh:
    def __init__(self):
        self.points, self.uvs, self.normals, self.faces = [], [], [], []

    def loft(self, rings, uv_scale=0.01):
        """Joins rings of points, from bottom to top, and closes both ends. Each ring is a list of (x, y, z)."""
        count = len(rings[0])
        base = len(self.points)
        for level, points in enumerate(rings):
            around = 0.0
            cx = sum(p[0] for p in points) / count
            cy = sum(p[1] for p in points) / count
            for index, p in enumerate(points):
                if index:
                    around += math.dist(points[index - 1], p)
                self.points.append(p)
                self.uvs.append((around * uv_scale, p[2] * uv_scale))
                nx, ny = p[0] - cx, p[1] - cy
                size = math.hypot(nx, ny) or 1.0
                self.normals.append((nx / size, ny / size, 0.0))
        for level in range(len(rings) - 1):
            for index in range(count):
                a = base + level * count + index
                b = base + level * count + (index + 1) % count
                self.faces.append((a, b, b + count))
                self.faces.append((a, b + count, a + count))
        for level, up in ((0, -1.0), (len(rings) - 1, 1.0)):
            points = rings[level]
            start = len(self.points)
            for p in points:
                self.points.append(p)
                self.uvs.append((p[0] * uv_scale, p[1] * uv_scale))
                self.normals.append((0.0, 0.0, up))
            for index in range(1, count - 1):
                corner = (start, start + index, start + index + 1)
                self.faces.append(corner if up > 0 else corner[::-1])

    def save(self, name):
        with open(f"{OUT}/models/{name}.obj", "w") as out:
            out.write(f"o {name}\n")
            for p in self.points:
                out.write("v %.4f %.4f %.4f\n" % p)
            for uv in self.uvs:
                out.write("vt %.4f %.4f\n" % uv)
            for n in self.normals:
                out.write("vn %.4f %.4f %.4f\n" % n)
            for face in self.faces:
                out.write("f " + " ".join(f"{i + 1}/{i + 1}/{i + 1}" for i in face) + "\n")


def circle(radius_x, radius_y, z, count=20):
    return [(radius_x * math.cos(2 * math.pi * i / count), radius_y * math.sin(2 * math.pi * i / count), z) for i in range(count)]


# The bat hangs down from the hands at the origin. The face looks along +x and the spine is on the back.
def blade(z, width, spine):
    half = width / 2
    edge = 1.6
    return [(1.4, -half + 0.6, z), (1.8, 0.0, z), (1.4, half - 0.6, z), (0.8, half, z), (-edge, half, z),
            (-edge - spine * 0.45, half * 0.5, z), (-edge - spine, 0.0, z), (-edge - spine * 0.45, -half * 0.5, z),
            (-edge, -half, z), (0.8, -half, z)]


face = Mesh()
face.loft([blade(-76.0, 7.0, 0.6), blade(-74.5, 9.6, 1.2), blade(-70.0, 10.8, 2.2), blade(-55.0, 10.8, 4.0), blade(-38.0, 10.8, 2.8),
           blade(-25.0, 10.4, 1.4), blade(-21.0, 7.5, 0.8), blade(-18.5, 4.2, 0.3)])
face.save("SM_BatBlade")

grip = Mesh()
rings = [circle(1.9, 1.7, -20.0), circle(1.75, 1.6, -16.0)]
for step in range(24):
    rings.append(circle(1.75 + 0.12 * (step % 2), 1.6 + 0.12 * (step % 2), -15.0 + step * 1.1))
rings += [circle(1.9, 1.75, 11.5), circle(1.2, 1.1, 12.2)]
grip.loft(rings)
grip.save("SM_BatGrip")

stump = Mesh()
stump.loft([circle(0.5, 0.5, 0.0, 14), circle(1.8, 1.8, 3.0, 14), circle(1.8, 1.8, 68.0, 14), circle(2.0, 2.0, 68.5, 14), circle(2.0, 2.0, 70.4, 14), circle(1.5, 1.5, 71.1, 14)])
stump.save("SM_Stump")

bail = Mesh()
bail.loft([circle(0.45, 0.45, -5.4, 10), circle(0.5, 0.5, -3.4, 10), circle(0.95, 0.95, -3.0, 10), circle(1.05, 1.05, 0.0, 10), circle(0.95, 0.95, 3.0, 10), circle(0.5, 0.5, 3.4, 10), circle(0.45, 0.45, 5.4, 10)])
bail.save("SM_Bail")

# A helmet and a cap, centred on the head. +x is the way the player faces.
helmet = Mesh()
helmet.loft([circle(13.4, 12.0, -3.0, 24), circle(13.9, 12.4, 1.0, 24), circle(13.4, 12.0, 5.5, 24), circle(11.2, 10.2, 10.0, 24), circle(7.0, 6.4, 13.0, 24), circle(1.5, 1.4, 14.2, 24)])
peak = [[(9.0 + 9.5 * math.cos(a), 10.5 * math.sin(a), z) for a in [(-90 + i * 180 / 11) * math.pi / 180 for i in range(12)]] for z in (-2.6, -1.6)]
helmet.loft(peak)
helmet.save("SM_Helmet")

cap = Mesh()
cap.loft([circle(11.6, 10.0, 2.0, 24), circle(11.8, 10.2, 5.0, 24), circle(10.2, 9.0, 9.0, 24), circle(6.0, 5.4, 11.6, 24), circle(1.2, 1.1, 12.2, 24)])
cap.loft([[(8.0 + 10.5 * math.cos(a), 8.2 * math.sin(a), z) for a in [(-90 + i * 180 / 11) * math.pi / 180 for i in range(12)]] for z in (2.2, 3.0)])
cap.save("SM_Cap")


# A batting pad, with the knee joint at the origin and +x to the front. It wraps round the shin from the instep to above the knee.
def pad_ring(z, front, wrap):
    angles = [(-wrap + i * 2 * wrap / 18) * math.pi / 180 for i in range(19)]
    # Canes run down the front.
    outer = [((front + (0.55 if i % 3 else -0.25)) * math.cos(a) + 0.6, (front + (0.55 if i % 3 else -0.25)) * 0.92 * math.sin(a), z) for i, a in enumerate(angles)]
    inner = [((front - 2.0) * math.cos(a), (front - 2.0) * 0.92 * math.sin(a), z) for a in reversed(angles)]
    return outer + inner


pad = Mesh()
pad.loft([pad_ring(-38.5, 8.2, 70), pad_ring(-36.0, 8.6, 85), pad_ring(-22.0, 9.3, 95), pad_ring(-8.5, 9.6, 95), pad_ring(-7.5, 9.2, 95),
          pad_ring(-6.5, 10.3, 95), pad_ring(-3.5, 10.9, 95), pad_ring(-1.0, 10.3, 95), pad_ring(0.0, 10.3, 92), pad_ring(3.0, 11.0, 90),
          pad_ring(5.5, 10.4, 86), pad_ring(6.5, 10.2, 80), pad_ring(14.0, 10.6, 62), pad_ring(17.0, 10.2, 40)])
pad.save("SM_Pad")
print("made", sorted(os.listdir(f"{OUT}/sounds")), sorted(os.listdir(f"{OUT}/models")))
