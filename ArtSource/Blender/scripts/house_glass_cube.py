"""Turn the six captured views of the study and of the yard into the two lat-long .hdr files the study glass reflects.

    blender -b --factory-startup -P house_glass_cube.py -- <folder with room_bc_*.raw, room_lit_*.raw, out_bc_*.raw>

The raw files (512 x 512 x 3 float32 per face) come from WorkData/House/glass/ue_bake.py. Run both again when the study furniture moves.
T_House_GlassRoom_Cube.hdr   what the inner face mirrors: surface colour x how strongly the room lamp lights it. The material multiplies it
                             with the light that reaches the pane, so lamp, daylight and night still work.
T_House_GlassYard_Cube.hdr   what the outer face mirrors, as a factor on the sky: 1 = open sky, trees and ground darker.
"""
import os
import sys

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Export", "House")
SRC = sys.argv[sys.argv.index("--") + 1]
N, W, H = 512, 1024, 512
# view axes in UE world space: forward, right, up
AXES = dict(px=((1, 0, 0), (0, 1, 0), (0, 0, 1)), py=((0, 1, 0), (-1, 0, 0), (0, 0, 1)), nx=((-1, 0, 0), (0, -1, 0), (0, 0, 1)),
            ny=((0, -1, 0), (1, 0, 0), (0, 0, 1)), pz=((0, 0, 1), (0, 1, 0), (-1, 0, 0)), nz=((0, 0, -1), (0, 1, 0), (1, 0, 0)))


def faces(name):
    return {f: np.fromfile(f"{SRC}/{name}_{f}.raw", np.float32).reshape(N, N, 3) for f in AXES}


def longlat(face, ss=3):
    """UE reads a lat-long image as X = (1 + atan2(x, -y) / pi) / 2, Y = acos(z) / pi (TextureCompressorModule, LookupLongLatFloat)."""
    phi = ((np.arange(W * ss) + 0.5) / (W * ss) * 2 - 1) * np.pi
    th = (np.arange(H * ss) + 0.5) / (H * ss) * np.pi
    th, phi = np.meshgrid(th, phi, indexing="ij")
    d = np.dstack([np.sin(th) * np.sin(phi), -np.sin(th) * np.cos(phi), np.cos(th)])
    out = np.zeros(d.shape, np.float32)
    best = np.full(d.shape[:2], -1.0)
    for f, (fw, rt, up) in AXES.items():
        z = d @ np.array(fw, float)
        m = z > best
        best[m] = z[m]
        x, y = (d @ np.array(rt, float))[m] / z[m], (d @ np.array(up, float))[m] / z[m]
        ix = np.clip(((x + 1) / 2 * N).astype(int), 0, N - 1)
        iy = np.clip(((1 - y) / 2 * N).astype(int), 0, N - 1)
        out[m] = face[f][iy, ix]
    return out.reshape(H, ss, W, ss, 3).mean((1, 3))


def blur(a, deg_x, deg_y):
    """Gaussian blur of a lat-long image. A tree has to go: at cube resolution its outline in the pane reads as a water stain on the wall behind."""
    pad = H // 4
    a = np.concatenate([a[:pad][::-1], a, a[-pad:][::-1]])
    fy, fx = np.fft.fftfreq(a.shape[0])[:, None], np.fft.fftfreq(W)[None]
    k = np.exp(-2 * np.pi ** 2 * ((fx * deg_x * W / 360) ** 2 + (fy * deg_y * H / 180) ** 2))
    return np.fft.ifft2(np.fft.fft2(a, axes=(0, 1)) * k[..., None], axes=(0, 1)).real[pad:-pad]


def save_hdr(name, a):
    a = np.maximum(a, 0)
    m = a.max(2)
    e = np.where(m > 1e-9, np.ceil(np.log2(np.maximum(m, 1e-9)) + 1e-6), 0)
    rgb = np.clip(a / (2.0 ** e)[..., None] * 256, 0, 255)
    rgbe = np.dstack([rgb, np.where(m > 1e-9, e + 128, 0)]).astype(np.uint8)
    with open(os.path.join(OUT, name), "wb") as f:
        f.write(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n" % (H, W) + rgbe.tobytes())
    print("saved", name, "mean", a.mean((0, 1)).round(3), "max", a.max((0, 1)).round(3))


def main():
    lum = np.array([0.2126, 0.7152, 0.0722])
    bc, lit = faces("room_bc"), faces("room_lit")
    allb, alll = np.concatenate(list(bc.values())), np.concatenate(list(lit.values()))
    # the lamp only shapes the brightness; its colour comes back from the light at the pane
    irr = {f: (lit[f] @ lum) / np.maximum(bc[f] @ lum, 0.02) for f in AXES}
    ref = np.median(((alll @ lum) / np.maximum(allb @ lum, 0.02))[allb @ lum > 0.05])
    room = {f: bc[f] * (0.35 + 0.65 * np.minimum(irr[f] / ref, 6.0))[..., None] for f in AXES}
    save_hdr("T_House_GlassRoom_Cube.hdr", longlat(room))
    out = faces("out_bc")
    # nothing is written to the base colour of the sky: there the sky itself is reflected
    yard = {f: np.where((out[f].max(2) < 0.004)[..., None], 1.0, np.minimum(out[f] * 1.6 + 0.02, 0.6)) for f in AXES}
    save_hdr("T_House_GlassYard_Cube.hdr", blur(longlat(yard), 14, 2.5))


main()
