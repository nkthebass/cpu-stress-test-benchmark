// Embeds the WebAssembly module into the page shell as base64, so the game is one HTML file.
// Usage: node pc/pack_web.mjs <module.wasm> <shell.html> <out.html>
import {readFileSync, writeFileSync} from "node:fs";
const [wasm, shell, out] = process.argv.slice(2);
const bytes = readFileSync(wasm);
const html = readFileSync(shell, "utf8").replace("%WASM_BASE64%", bytes.toString("base64"));
writeFileSync(out, html);
console.log(`${out}: ${(html.length / 1024).toFixed(0)} KB (module ${(bytes.length / 1024).toFixed(0)} KB)`);
