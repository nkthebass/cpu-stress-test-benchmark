"""Imports SCP: Containment Breach models (CC BY-SA 3.0) for the handhelds.

Each model is decimated to a DS-friendly triangle count. Texture coordinates
are re-projected per triangle from the nearest original surface in the same
texture chart, so the triangles can stay a soup (no shared seams). The
texture is reduced to 64x64. Output: tools/imported/<name>.json, which
export_assets.mjs reads.

Usage: python tools/import_models.py <SCP-CB folder>
"""
import json
import os
import sys

import numpy as np
import pyfqmr
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import b3d  # noqa: E402

MODELS = [
    # name, file, texture, target triangles, height in world units, yaw offset
    ("scp173", "GFX/npcs/173_2.b3d", "GFX/npcs/173texture.jpg", 520, 2.05, 0.0),
]


def closest_point_tri(p, a, b, c):
    """Closest point on triangle abc to p; returns (point, barycentric)."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = ab @ ap, ac @ ap
    if d1 <= 0 and d2 <= 0:
        return a, (1, 0, 0)
    bp = p - b
    d3, d4 = ab @ bp, ac @ bp
    if d3 >= 0 and d4 <= d3:
        return b, (0, 1, 0)
    vc = d1 * d4 - d3 * d2
    if vc <= 0 and d1 >= 0 and d3 <= 0:
        v = d1 / (d1 - d3)
        return a + v * ab, (1 - v, v, 0)
    cp = p - c
    d5, d6 = ab @ cp, ac @ cp
    if d6 >= 0 and d5 <= d6:
        return c, (0, 0, 1)
    vb = d5 * d2 - d1 * d6
    if vb <= 0 and d2 >= 0 and d6 <= 0:
        w = d2 / (d2 - d6)
        return a + w * ac, (1 - w, 0, w)
    va = d3 * d6 - d5 * d4
    if va <= 0 and (d4 - d3) >= 0 and (d5 - d6) >= 0:
        w = (d4 - d3) / ((d4 - d3) + (d5 - d6))
        return b + w * (c - b), (0, 1 - w, w)
    denom = 1 / (va + vb + vc)
    v, w = vb * denom, vc * denom
    return a + ab * v + ac * w, (1 - v - w, v, w)


def import_model(root, name, path, texture, target, height, yaw):
    model = b3d.read(os.path.join(root, path))
    verts, uvs, tris = [], [], []
    for mesh in model["meshes"]:
        base = len(verts)
        verts += mesh["verts"]
        uvs += mesh["uvs"]
        tris += [(base + a, base + b, base + c) for (a, b, c), _ in mesh["tris"]]
    V = np.array(verts, dtype=np.float64)
    UV = np.array(uvs, dtype=np.float64)
    T = np.array(tris, dtype=np.int64)

    # Blitz3D is left-handed (z forward); flip z so the model faces +z in our right-handed world.
    V[:, 2] = -V[:, 2]
    T = T[:, [0, 2, 1]]
    # scale to the requested height, feet at y = 0, centred on x/z
    lo, hi = V.min(0), V.max(0)
    s = height / (hi[1] - lo[1])
    V = (V - [(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2]) * s

    simp = pyfqmr.Simplify()
    simp.setMesh(V, T)
    simp.simplify_mesh(target_count=target, aggressiveness=5, preserve_border=False, verbose=False)
    DV, DT, _ = simp.getMesh()

    # per-triangle UVs from the original surface, kept inside the chart of the centroid's triangle
    A, B, C = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    centres = (A + B + C) / 3
    out = []
    for tri in DT:
        P = DV[tri]
        centroid = P.mean(0)
        near = np.argsort(((centres - centroid) ** 2).sum(1))[:24]
        best, best_d = None, 1e9
        for i in near:
            q, bc = closest_point_tri(centroid, A[i], B[i], C[i])
            d = ((q - centroid) ** 2).sum()
            if d < best_d:
                best, best_d = i, d
        chart = UV[T[best]].mean(0)
        tri_uv = []
        for p in P:
            choice, choice_d, choice_uv = None, 1e9, None
            for i in near:
                tuv = UV[T[i]]
                if np.abs(tuv.mean(0) - chart).max() > 0.12:
                    continue
                q, bc = closest_point_tri(p, A[i], B[i], C[i])
                d = ((q - p) ** 2).sum()
                if d < choice_d:
                    choice_d, choice_uv = d, bc[0] * tuv[0] + bc[1] * tuv[1] + bc[2] * tuv[2]
            if choice_uv is None:
                choice_uv = chart
            tri_uv.append(choice_uv)
        out.append({"p": P.round(4).tolist(), "uv": np.array(tri_uv).round(4).tolist()})

    img = Image.open(os.path.join(root, texture)).convert("RGB").resize((64, 64), Image.LANCZOS)
    return {
        "name": name,
        "source": path,
        "texture": [list(p) for p in np.asarray(img).reshape(-1, 3).tolist()],
        "triangles": out,
        "originalTriangles": int(len(T)),
    }


def main():
    root = sys.argv[1]
    outdir = os.path.join(os.path.dirname(__file__), "imported")
    os.makedirs(outdir, exist_ok=True)
    for spec in MODELS:
        data = import_model(root, *spec)
        with open(os.path.join(outdir, spec[0] + ".json"), "w") as f:
            json.dump(data, f, separators=(",", ":"))
        print(spec[0], data["originalTriangles"], "->", len(data["triangles"]), "triangles")


if __name__ == "__main__":
    main()
