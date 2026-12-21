// Runs tools/models.js (with the models imported by tools/import_models.py) and writes the
// mesh, texture and font data for the 3DS and DS builds into shared/generated/.
// Usage: node tools/export_assets.mjs
import {readFileSync, writeFileSync, mkdirSync} from "node:fs";
import {join, dirname} from "node:path";
import {fileURLToPath} from "node:url";
import vm from "node:vm";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const builders = readFileSync(join(root, "tools/models.js"), "utf8");
const IMPORTED = Object.fromEntries(["scp173", "scp914"].map(n => [n, JSON.parse(readFileSync(join(root, `tools/imported/${n}.json`), "utf8"))]));
const sandbox = {Math, Uint8Array, Array, Object, String, IMPORTED};
vm.createContext(sandbox);
vm.runInContext(builders + `
this.out={FONT5X7,surfaces,surfaceNames,cctv,models,MODEL_ORDER,tarPool,actorMarks,SHUT_ROOMS,roomSpecs,walk};`, sandbox);
const A = sandbox.out;

const outDir = join(root, "shared/generated");
mkdirSync(outDir, {recursive: true});

// ---------------------------------------------------------------- geometry helpers
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const len = a => Math.hypot(a[0], a[1], a[2]);
function basis(scene, angle = 0) {
  const yaw = scene.yaw + angle, pitch = scene.pitch;
  const cy = Math.cos(yaw), sy = Math.sin(yaw), cp = Math.cos(pitch), sp = Math.sin(pitch);
  return {right: [cy, 0, sy], up: [-sy * sp, cp, cy * sp], forward: [sy * cp, sp, -cy * cp]};
}
const fix = (v, scale, what) => {
  const n = Math.round(v * scale);
  if (n < -32768 || n > 32767) throw new Error(`${what} out of range: ${v}`);
  return n;
};

// First-person light: one ceiling fixture over the middle of the tile. Same formula as walk_light() in shared/fp/bc_walk.c.
function walkLight(q, n, emissive, lightY) {
  const d = [0 - q[0], lightY - q[1], 0 - q[2]], dist = len(d) || 1;
  const diffuse = Math.max(0, dot(n, d) / dist);
  const v = 22 + (34 + 58 * diffuse) / (1 + 0.045 * dist * dist) + emissive * 45;
  return Math.max(9, Math.min(127, Math.round(v)));
}

// Converts a list of {points, surface} triangles to vertices and batches.
// bake: {scene, eye, cull: {tanH, tanV} | null} bakes light and culls; otherwise normals are stored.
function convert(name, mesh, bake) {
  const kept = [];
  let culled = 0;
  for (const tri of mesh) {
    const p = tri.points;
    const n = cross(sub(p[1], p[0]), sub(p[2], p[0]));
    const l = len(n);
    if (l < 1e-6) { culled++; continue; }
    if (bake && bake.scene) {
      if (dot(n, sub(bake.scene.eye, p[0])) <= 0) { culled++; continue; }
      if (bake.cull) {
        const b = basis(bake.scene);
        const view = p.map(q => { const o = sub(q, bake.scene.eye); return [dot(o, b.right), dot(o, b.up), dot(o, b.forward)]; });
        const out = test => view.every(test);
        const {tanH, tanV} = bake.cull;
        if (out(v => v[2] < 0.05) || out(v => v[0] > v[2] * tanH + 0.3) || out(v => v[0] < -v[2] * tanH - 0.3) ||
            out(v => v[1] > v[2] * tanV + 0.3) || out(v => v[1] < -v[2] * tanV - 0.3)) { culled++; continue; }
        // Drop slivers that cover well under a pixel on a 256-pixel-wide feed.
        const focal = 256 * 0.67;
        if (view.every(v => v[2] > 0.3)) {
          const sx = view.map(v => [v[0] / v[2] * focal, v[1] / v[2] * focal]);
          const area = Math.abs((sx[1][0] - sx[0][0]) * (sx[2][1] - sx[0][1]) - (sx[2][0] - sx[0][0]) * (sx[1][1] - sx[0][1])) / 2;
          if (area < 0.35) { culled++; continue; }
        }
      }
    }
    kept.push({tri, n: n.map(c => c / l)});
  }
  kept.sort((a, b) => a.tri.surface.id - b.tri.surface.id);
  const vertices = [], batches = [];
  for (const {tri, n} of kept) {
    const surface = tri.surface;
    const freq = 64 * surface.repeat * 16;
    let light = [0, 0, 0];
    if (bake && bake.walk) {
      light = tri.points.map(q => bake.walk === "flat" ? Math.max(9, Math.min(127, Math.round(58 + 22 * Math.max(0, dot(n, [.3, .8, .5])) + surface.emissive * 45)))
        : walkLight(q, n, surface.emissive, bake.walk));
    } else if (bake) {
      const s = bake.scene, p = tri.points;
      const mid = [0, 1, 2].map(i => (p[0][i] + p[1][i] + p[2][i]) / 3);
      const toSun = sub(s.sun, mid), toFill = sub(s.point, mid);
      const sun = Math.max(0, dot(n, toSun) / (len(toSun) || 1));
      const fill = Math.max(0, dot(n, toFill) / (len(toFill) || 1));
      const base = 57 + sun * 31 + fill * 23 + surface.emissive * 45;
      const f = basis(s).forward;
      light = p.map(q => Math.max(9, Math.min(127, Math.round(base - 2.02 * Math.max(0.25, dot(sub(q, s.eye), f))))));
    }
    // Keep texture coordinates near zero: shift by whole repeats of the 64-texel tile.
    const us = tri.points.map(q => q[3] * freq), vs = tri.points.map(q => q[4] * freq);
    const shiftU = Math.floor(Math.min(...us) / 1024) * 1024, shiftV = Math.floor(Math.min(...vs) / 1024) * 1024;
    if (!batches.length || batches[batches.length - 1].surface !== surface.id)
      batches.push({surface: surface.id, first: vertices.length, count: 0});
    batches[batches.length - 1].count++;
    tri.points.forEach((q, i) => vertices.push([
      fix(q[0], 1024, name + " x"), fix(q[1], 1024, name + " y"), fix(q[2], 1024, name + " z"),
      fix(us[i] - shiftU, 1, name + " u"), fix(vs[i] - shiftV, 1, name + " v"),
      Math.round(n[0] * 127), Math.round(n[1] * 127), Math.round(n[2] * 127), light[i]]));
  }
  return {name, vertices, batches, triangles: kept.length, culled};
}

// ---------------------------------------------------------------- build all meshes
const meshes = [];
const CCTV_CULL = {tanH: 0.82, tanV: 0.52};
const scenes = A.cctv.map((room, i) => {
  const scene = {...room};
  const m = convert(`room${i}`, room.mesh, {scene, cull: CCTV_CULL});
  const shut = convert(`room${i}_shut`, room.shut, {scene, cull: CCTV_CULL});
  meshes.push(m, shut);
  return {scene, m, shut, marks: A.actorMarks[i]};
});
const tar = convert("tar_pool", A.tarPool, null);
meshes.push(tar);
const MODEL_ORDER = A.MODEL_ORDER;
const models = MODEL_ORDER.map(key => {
  const m = A.models[key];
  const body = convert(`${key}_body`, m.body, null);
  meshes.push(body);
  const part = (p, i, kind) => {
    const mesh = convert(`${key}_${kind}${i}`, p.faces, null);
    meshes.push(mesh);
    return {mesh, x: p.x, y: p.y, z: p.z || 0};
  };
  return {key, body, legs: m.legs.map((p, i) => part(p, i, "leg")), arms: m.arms.map((p, i) => part(p, i, "arm"))};
});

// ---------------------------------------------------------------- C output
const lines = [];
const emit = s => lines.push(s);
emit("/* Generated by tools/export_assets.mjs from tools/models.js. Do not edit. */");
emit('#include "../bc_assets.h"\n');
function emitMesh(m) {
  emit(`static const bc_vertex V_${m.name}[${Math.max(1, m.vertices.length)}] = {`);
  if (!m.vertices.length) emit("    {0,0,0,0,0,0,0,0,0}");
  for (let i = 0; i < m.vertices.length; i += 3)
    emit("    " + m.vertices.slice(i, i + 3).map(v => `{${v.join(",")}}`).join(",") + ",");
  emit("};");
  emit(`static const bc_batch B_${m.name}[${Math.max(1, m.batches.length)}] = {` +
    (m.batches.length ? m.batches.map(b => `{${b.surface},${b.first},${b.count}}`).join(",") : "{0,0,0}") + "};");
}
meshes.forEach(emitMesh);
const ref = m => `{V_${m.name}, B_${m.name}, ${m.batches.length}, ${m.triangles}}`;
const f = v => { const t = (Math.round(v * 10000) / 10000).toString(); return (t.includes(".") ? t : t + ".0") + "f"; };
const vec = a => `{${a.map(f).join(", ")}}`;
emit("\nconst bc_scene BC_SCENE[12] = {");
for (const {scene, m, shut, marks} of scenes)
  emit(`    {${vec(scene.eye)}, ${f(scene.yaw)}, ${f(scene.pitch)}, 0.67f, ${vec(scene.sun)}, ${vec(scene.point)}, ${ref(m)}, ${ref(shut)}, {${marks.map(vec).join(", ")}}},`);
emit("};");
emit(`const bc_mesh BC_TAR_POOL = ${ref(tar)};`);
for (const m of models) {
  for (const kind of ["legs", "arms"]) {
    if (!m[kind].length) continue;
    emit(`static const bc_part P_${m.key}_${kind}[${m[kind].length}] = {` +
      m[kind].map(p => `{${ref(p.mesh)}, ${Math.round(p.x * 1024)}, ${Math.round(p.y * 1024)}, ${Math.round(p.z * 1024)}}`).join(", ") + "};");
  }
}
emit("const bc_model BC_MODEL[BC_MODEL_COUNT] = {");
for (const m of models)
  emit(`    {${ref(m.body)}, ${m.legs.length ? "P_" + m.key + "_legs" : "0"}, ${m.arms.length ? "P_" + m.key + "_arms" : "0"}, ${m.legs.length}, ${m.arms.length}},`);
emit("};");
emit(`const bc_surface_info BC_SURFACE[${A.surfaces.length}] = {` + A.surfaces.map(s => `{${f(s.emissive)}, ${s.sign ? 1 : 0}}`).join(", ") + "};");
// The DS holds 128 textures (VRAM A and D) and the handheld builds size their tables to BC_MAX_SURFACES.
if (A.surfaces.length > 128) throw new Error(`${A.surfaces.length} surfaces: the handhelds hold 128 (BC_MAX_SURFACES)`);
emit(`const int BC_SURFACE_COUNT = ${A.surfaces.length};`);
emit(`const uint8_t BC_SHUT_ROOM[12] = {${Array.from({length: 12}, (_, i) => A.SHUT_ROOMS.includes(i) ? 1 : 0).join(",")}};`);
emit("/* surfaces: " + A.surfaceNames.map((n, i) => `${i}=${n}`).join(" ") + " */");
writeFileSync(join(outDir, "bc_assets_data.c"), lines.join("\n") + "\n");

// ---------------------------------------------------------------- textures
const colorAt = (surface, light, shade) => {
  if (surface.image) return surface.image[shade].map(c => Math.max(1, Math.min(255, Math.round(c * light / 77))));
  const t = surface.table;
  const i = surface.sign ? ((light << 1) + shade) * 3 : ((light << 6) + shade) * 3;
  return [t[i], t[i + 1], t[i + 2]];
};
const rgb565 = ([r, g, b]) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
const rgb15 = ([r, g, b]) => (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) | 0x8000;
const morton = (x, y) => (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
const t3 = ["/* Generated by tools/export_assets.mjs. 64x64 RGB565 in 3DS tiled order. */", '#include "../bc_assets.h"',
  `const uint16_t BC_TEX_3DS[${A.surfaces.length}][64 * 64] = {`];
const tn = ["/* Generated by tools/export_assets.mjs. 64x64 4bpp paletted textures for the DS 3D engine. */", '#include "../bc_assets.h"',
  `const uint8_t BC_TEX_NDS[${A.surfaces.length}][64 * 64 / 2] = {`];
const pal = [`const uint16_t BC_PAL_NDS[${A.surfaces.length}][16] = {`];
// Picks 16 colours for an image texture (median cut) and maps each texel to the nearest.
function quantise(rgb) {
  let boxes = [rgb.map((c, i) => i)];
  while (boxes.length < 16) {
    let best = -1, bestRange = -1, bestAxis = 0;
    boxes.forEach((b, i) => {
      if (b.length < 2) return;
      for (let a = 0; a < 3; a++) {
        let lo = 255, hi = 0;
        for (const k of b) { lo = Math.min(lo, rgb[k][a]); hi = Math.max(hi, rgb[k][a]); }
        if (hi - lo > bestRange) { bestRange = hi - lo; best = i; bestAxis = a; }
      }
    });
    if (best < 0) break;
    const b = boxes[best].sort((x, y) => rgb[x][bestAxis] - rgb[y][bestAxis]);
    boxes.splice(best, 1, b.slice(0, b.length >> 1), b.slice(b.length >> 1));
  }
  const colors = boxes.map(b => [0, 1, 2].map(a => Math.round(b.reduce((t, k) => t + rgb[k][a], 0) / b.length)));
  const index = rgb.map(c => {
    let best = 0, d = 1e9;
    colors.forEach((p, i) => { const e = (p[0] - c[0]) ** 2 + (p[1] - c[1]) ** 2 + (p[2] - c[2]) ** 2; if (e < d) { d = e; best = i; } });
    return best;
  });
  while (colors.length < 16) colors.push(null);
  return {colors, index};
}
for (const surface of A.surfaces) {
  if (surface.image) surface.texture = surface.image.map((_, i) => i);
  const tiled = new Array(4096);
  for (let y = 0; y < 64; y++) for (let x = 0; x < 64; x++) {
    const shade = surface.texture[(y << 6) + x];
    tiled[(((y >> 3) * 8 + (x >> 3)) << 6) + morton(x & 7, y & 7)] = rgb565(colorAt(surface, 77, shade));
  }
  t3.push("{" + tiled.join(",") + "},");
  if (surface.image) {
    const q = quantise(surface.image);
    pal.push("{" + q.colors.map(c => c ? rgb15(c.map(v => Math.min(255, Math.round(v * 96 / 77)))) : 0x8000).join(",") + "},");
    const packed = [];
    for (let i = 0; i < 4096; i += 2) packed.push(q.index[i] | (q.index[i + 1] << 4));
    tn.push("{" + packed.join(",") + "},");
    continue;
  }
  // DS: quantise the shades actually used into 16 levels.
  let lo = 63, hi = 0;
  for (const v of surface.texture) { lo = Math.min(lo, v); hi = Math.max(hi, v); }
  const levels = surface.sign ? 2 : 16;
  const index = v => surface.sign ? v : Math.min(15, Math.floor((v - lo) * 16 / (hi - lo + 1)));
  const colors = Array.from({length: 16}, (_, i) => {
    if (i >= levels) return 0x8000;
    const shade = surface.sign ? i : Math.round(lo + (i + 0.5) * (hi - lo + 1) / 16);
    return rgb15(colorAt(surface, 96, Math.min(63, shade)));
  });
  pal.push("{" + colors.join(",") + "},");
  const packed = [];
  for (let i = 0; i < 4096; i += 2) packed.push(index(surface.texture[i]) | (index(surface.texture[i + 1]) << 4));
  tn.push("{" + packed.join(",") + "},");
}
t3.push("};");
tn.push("};", ...pal, "};");
writeFileSync(join(outDir, "bc_tex_3ds.c"), t3.join("\n") + "\n");
writeFileSync(join(outDir, "bc_tex_nds.c"), tn.join("\n") + "\n");

// ---------------------------------------------------------------- font
writeFileSync(join(outDir, "bc_font_data.h"), "/* Generated by tools/export_assets.mjs. 5x7 font, ASCII 32-126, five columns each, top bit first. */\n" +
  "static const unsigned char BC_FONT5X7[] = {\n" + A.FONT5X7.join(",").replace(/((?:\d+,){40})/g, "$1\n") + "\n};\n");

// ---------------------------------------------------------------- report
// ---------------------------------------------------------------- first-person walk data
{
  const W = A.walk, wl = [];
  const wemit = x => wl.push(x);
  const corridor = v => v === 1 || v === 3 || v === 8;
  const interiors = W.interiors.map((t, v) => ({m: convert(`walk${v}`, t.mesh, {walk: corridor(v) ? 2.9 : 3.25}), solids: t.solids}));
  const leaf = convert("walk_leaf", W.leaf, {walk: "flat"}), heavy = convert("walk_heavy_leaf", W.heavyLeaf, {walk: "flat"});
  const frames = W.frames.map((m, i) => convert(`walk_frame${i}`, m, {walk: "flat"}));
  wemit("/* Generated by tools/export_assets.mjs from tools/models.js. Do not edit. */");
  wemit('#include "../bc_walk.h"\n');
  const saved = lines.length;
  [...interiors.map(i => i.m), leaf, heavy, ...frames].forEach(emitMesh);
  wl.push(...lines.splice(saved));
  wemit(`const bc_walk_interior BC_WALK_INTERIOR[${interiors.length}] = {`);
  for (const {m, solids} of interiors) {
    const sl = solids.map(b => `{${b.map(x => Math.round(x * 100)).join(",")}}`);
    wemit(`    {${ref(m)}, ${solids.length}, {${sl.join(", ")}}},`);
  }
  wemit("};");
  wemit(`const bc_mesh BC_WALK_LEAF = ${ref(leaf)};`);
  wemit(`const bc_mesh BC_WALK_HEAVY_LEAF = ${ref(heavy)};`);
  wemit(`const bc_mesh BC_WALK_FRAME[4] = {${frames.map(ref).join(", ")}};`);
  wemit(`const bc_walk_style BC_WALK_STYLE[12] = {${W.style.map(t => `{${t.wall},${t.inner},${t.sign}}`).join(", ")}};`);
  wemit(`const bc_walk_surfaces BC_WALK_SURF = {${W.floor}, ${W.ceiling}, ${W.hazard}, ${W.dark}, ${W.steel}, ${W.grate}};`);
  wemit(`const float BC_WALK_REPEAT[${A.surfaces.length}] = {${A.surfaces.map(t => f(t.repeat || 1)).join(", ")}};`);
  const dir = join(root, "shared/fp/generated");
  mkdirSync(dir, {recursive: true});
  writeFileSync(join(dir, "bc_walk_data.c"), wl.join("\n") + "\n");
  console.log("walk tiles: " + interiors.map((i, v) => `${v}:${i.m.triangles}`).join(" ") + `, leaf ${leaf.triangles}, heavy leaf ${heavy.triangles}, frame ${frames[0].triangles}`);
}

const report = scenes.map(({m, shut}, i) => `CAM ${String(i + 1).padStart(2, "0")}: ${m.triangles} tris (${m.culled} culled), door ${shut.triangles}`);
for (const m of models) {
  const t = m.body.triangles + [...m.legs, ...m.arms].reduce((s, p) => s + p.mesh.triangles, 0);
  report.push(`model ${m.key}: ${t} tris`);
}
report.push(`surfaces: ${A.surfaces.length}`);
console.log(report.join("\n"));
