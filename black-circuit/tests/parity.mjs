// Compares the HTML build's GAME CORE with the C core on random input scripts.
// Usage: node tests/parity.mjs <replay-binary> [scripts-per-night]
import {readFileSync, writeFileSync, mkdtempSync} from "node:fs";
import {execFileSync} from "node:child_process";
import {tmpdir} from "node:os";
import {join, dirname} from "node:path";
import {fileURLToPath} from "node:url";
import vm from "node:vm";

const here = dirname(fileURLToPath(import.meta.url));
const html = readFileSync(join(here, "../web/Black_Circuit_Lockdown.html"), "utf8");
const core = html.slice(html.indexOf("/* GAME CORE START"), html.indexOf("/* GAME CORE END */"));
const sandbox = {};
vm.createContext(sandbox);
vm.runInContext(core + "\nthis.api={initialState,select,command,setMonitor,step,traceLine,RUNNING};", sandbox);
const {initialState, select, command, setMonitor, step, traceLine, RUNNING} = sandbox.api;

function runJs(script) {
  const [head, ...rest] = script.trim().split("\n");
  const [night, seed] = head.split(" ").map(Number);
  const inputs = rest.map(l => l.split(" ")).map(([t, k, v]) => ({tick: +t, kind: k, value: +v}));
  const s = initialState(night, seed);
  const out = [];
  let i = 0, seen = 0;
  for (;;) {
    while (i < inputs.length && inputs[i].tick === s.tick) {
      const {kind, value} = inputs[i++];
      if (kind === "s") select(s, value); else if (kind === "c") command(s, value); else if (kind === "m") setMonitor(s, value);
    }
    while (seen < s.eventNumber) {
      const back = s.eventNumber - seen - 1;
      if (back < s.events.length) { const e = s.events[back]; out.push(`  > ${e.tick} ${e.tone} ${e.cue} ${e.message}`); }
      seen++;
    }
    const sc = s.scp;
    out.push(traceLine(s) + ` seen:${sc[0].seenRoom}/${sc[0].seenAt},${sc[1].seenRoom}/${sc[1].seenAt},${sc[2].seenRoom}/${sc[2].seenAt},${sc[3].seenRoom}/${sc[3].seenAt}`);
    if (s.status !== RUNNING || s.tick > 400) break;
    step(s);
  }
  out.push(`end ${s.status} ${s.reason}`);
  return out.join("\n") + "\n";
}

let rng = 12345;
const rand = n => { rng = (Math.imul(rng, 1103515245) + 12345) >>> 0; return (rng >>> 8) % n; };
function makeScript(night, style) {
  const lines = [`${night} ${1 + rand(1e9)}`];
  for (let t = 0; t < 320; t++) {
    const k = style === 0 ? 0 : style === 1 ? rand(3) : rand(5);
    for (let j = 0; j < k; j++) {
      const r = rand(10);
      if (r < 4) lines.push(`${t} s ${rand(12)}`);
      else if (r < 9) lines.push(`${t} c ${rand(10)}`);
      else lines.push(`${t} m ${rand(2)}`);
    }
  }
  return lines.join("\n") + "\n";
}

const replay = process.argv[2];
const per = Number(process.argv[3] || 40);
const dir = mkdtempSync(join(tmpdir(), "bc-parity-"));
let failures = 0, total = 0, lines = 0;
const scripts = [readFileSync(join(here, "brief_trace.txt"), "utf8")];
for (let night = 1; night <= 6; night++) for (let k = 0; k < per; k++) scripts.push(makeScript(night, k % 3));
for (const script of scripts) {
  const file = join(dir, `s${total}.txt`);
  writeFileSync(file, script);
  const c = execFileSync(replay, [file], {encoding: "utf8"});
  const js = runJs(script);
  total++;
  lines += c.split("\n").length;
  if (c !== js) {
    failures++;
    if (failures <= 3) {
      const a = c.split("\n"), b = js.split("\n");
      const at = a.findIndex((l, i) => l !== b[i]);
      console.log(`MISMATCH in script ${total - 1} (${script.split("\n")[0]}) at line ${at}:\n  C : ${a[at]}\n  JS: ${b[at]}\n  prev: ${a[at - 1]}`);
    }
  }
}
console.log(`${total - failures}/${total} scripts identical (${lines} trace lines compared)`);
process.exit(failures ? 1 : 0);
