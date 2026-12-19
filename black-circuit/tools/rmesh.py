"""Minimal reader for SCP: Containment Breach .rmesh room meshes (drawn surfaces only)."""
import struct

def read(path):
    data = open(path, 'rb').read()
    p = 0
    def i32():
        nonlocal p
        v = struct.unpack_from('<i', data, p)[0]; p += 4; return v
    def f32():
        nonlocal p
        v = struct.unpack_from('<f', data, p)[0]; p += 4; return v
    def byte():
        nonlocal p
        v = data[p]; p += 1; return v
    def string():
        nonlocal p
        n = i32(); s = data[p:p + n].decode('latin-1'); p += n; return s
    head = string()
    assert head.startswith('RoomMesh'), head
    surfaces = []
    for _ in range(i32()):
        tex = []
        for _ in range(2):
            blend = byte()
            tex.append(string() if blend else '')
        verts = []
        for _ in range(i32()):
            x, y, z = f32(), f32(), f32()
            u, v = f32(), f32()
            f32(); f32()  # lightmap uv
            byte(); byte(); byte()
            verts.append((x, y, z, u, v))
        tris = [(i32(), i32(), i32()) for _ in range(i32())]
        surfaces.append({'textures': tex, 'verts': verts, 'tris': tris})
    return surfaces
