"""Minimal Blitz3D .b3d reader: returns the meshes in their bind pose.

Used by tools/import_models.py to bring SCP: Containment Breach models
(CC BY-SA 3.0) into the asset pipeline.
"""
import math
import struct


def _cstr(data, pos):
    end = data.index(b"\0", pos)
    return data[pos:end].decode("latin1"), end + 1


def _quat_mat(w, x, y, z):
    return [
        [1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)],
        [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)],
        [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)],
    ]


def _compose(parent, pos, scale, rot):
    """parent: (R 3x3, t 3) world transform; returns the child's world transform."""
    R = _quat_mat(*rot)
    local = [[R[r][c] * scale[c] for c in range(3)] for r in range(3)]
    PR, pt = parent
    wr = [[sum(PR[r][k] * local[k][c] for k in range(3)) for c in range(3)] for r in range(3)]
    wt = [sum(PR[r][k] * pos[k] for k in range(3)) + pt[r] for r in range(3)]
    return wr, wt


def read(path):
    data = open(path, "rb").read()
    textures, brushes, meshes = [], [], []

    def chunks(pos, end):
        while pos + 8 <= end:
            tag = data[pos:pos + 4].decode("latin1")
            size = struct.unpack_from("<i", data, pos + 4)[0]
            yield tag, pos + 8, pos + 8 + size
            pos += 8 + size

    def node(pos, end, parent):
        name, pos = _cstr(data, pos)
        vals = struct.unpack_from("<10f", data, pos)
        pos += 40
        xf = _compose(parent, vals[0:3], vals[3:6], vals[6:10])
        for tag, a, b in chunks(pos, end):
            if tag == "MESH":
                mesh(a, b, xf, name)
            elif tag == "NODE":
                node(a, b, xf)

    def mesh(pos, end, xf, name):
        mesh_brush = struct.unpack_from("<i", data, pos)[0]
        verts, uvs, tris = [], [], []
        R, t = xf
        for tag, a, b in chunks(pos + 4, end):
            if tag == "VRTS":
                flags, sets, size = struct.unpack_from("<3i", data, a)
                p = a + 12
                stride = 12 + (12 if flags & 1 else 0) + (16 if flags & 2 else 0) + sets * size * 4
                while p + stride <= b:
                    x, y, z = struct.unpack_from("<3f", data, p)
                    q = p + 12 + (12 if flags & 1 else 0) + (16 if flags & 2 else 0)
                    uv = struct.unpack_from("<2f", data, q) if sets and size >= 2 else (0.0, 0.0)
                    verts.append([sum(R[r][k] * (x, y, z)[k] for k in range(3)) + t[r] for r in range(3)])
                    uvs.append(uv)
                    p += stride
            elif tag == "TRIS":
                brush = struct.unpack_from("<i", data, a)[0]
                if brush < 0:
                    brush = mesh_brush
                n = (b - a - 4) // 12
                for i in range(n):
                    tris.append((struct.unpack_from("<3i", data, a + 4 + i * 12), brush))
        meshes.append({"name": name, "verts": verts, "uvs": uvs, "tris": tris})

    for tag, a, b in chunks(0, len(data)):
        if tag != "BB3D":
            continue
        for sub, s, e in chunks(a + 4, b):
            if sub == "TEXS":
                p = s
                while p < e:
                    name, p = _cstr(data, p)
                    textures.append(name)
                    p += 28
            elif sub == "BRUS":
                n = struct.unpack_from("<i", data, s)[0]
                p = s + 4
                while p < e:
                    name, p = _cstr(data, p)
                    rgba = struct.unpack_from("<4f", data, p)
                    p += 16 + 4 + 8
                    ids = struct.unpack_from("<%di" % n, data, p)
                    p += 4 * n
                    brushes.append({"name": name, "color": rgba, "textures": [textures[i] for i in ids if 0 <= i < len(textures)]})
            elif sub == "NODE":
                node(s, e, ([[1, 0, 0], [0, 1, 0], [0, 0, 1]], [0, 0, 0]))
    return {"textures": textures, "brushes": brushes, "meshes": meshes}


if __name__ == "__main__":
    import sys
    m = read(sys.argv[1])
    print("textures", m["textures"])
    print("brushes", [(b["name"], b["textures"]) for b in m["brushes"]])
    for mesh in m["meshes"]:
        vs = mesh["verts"]
        lo = [min(v[i] for v in vs) for i in range(3)] if vs else None
        hi = [max(v[i] for v in vs) for i in range(3)] if vs else None
        print(mesh["name"], len(vs), "verts", len(mesh["tris"]), "tris", lo, hi)
