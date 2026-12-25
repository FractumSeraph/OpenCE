// SPDX-License-Identifier: GPL-3.0-or-later
// Makes port/web/assets/title-reads/<set>.json: which 1 MB pieces of Halo 2's
// or Halo 3's files the browser build reads for the set's menu and for each of
// its levels, in order, so that the page can fetch them ahead of the game
// (port/web/library_web_fetchfs.js). It holds file names and piece numbers
// alone, none of the files' contents. Make it again when what the modes read
// has changed much, or for other files of a set: an old list still works, and
// what it lacks is fetched as it is read.
//
//   node title-reads.mjs <site> <halo2|halo3|halo3odst> <out.json> [<at once>] [<level>...]
//
// <site> is a running self-hosted server (services/selfhost) of this build that
// shares the set, best on this computer. Needs playwright-core and Chrome.
import fs from "node:fs";
import http from "node:http";
import { chromium } from "playwright-core";

const [site, game, out, atOnce = "3", ...only] = process.argv.slice(2);
const set = game === "halo3odst" ? game : `${game}_mcc`, PIECE = 1048576, SECONDS = 240;
const chrome = ["C:/Program Files/Google/Chrome/Application/chrome.exe", "/usr/bin/google-chrome"].find(p => fs.existsSync(p));
const upstream = new URL(site), agent = new http.Agent({ keepAlive: true });
const listed = (await (await fetch(new URL(`assets/title_files/files.txt`, site))).text()).split("\n")
  .map(line => line.split("\t")[0]).filter(name => name.startsWith(set + "/")).map(name => name.slice(set.length + 1));

// what a run of the game reads, through a proxy that notes it (and offers no list)
async function record(query, done) {
  const reads = new Set();
  const proxy = http.createServer((q, a) => {
    if (q.url.includes("/title-reads/")) { a.writeHead(404); a.end(); return; }
    const file = /\/title_files\/[^/]+\/+([^/?]+)$/.exec(q.url), range = /^bytes=(\d+)-/.exec(q.headers.range || "");
    if (file && range && q.method === "GET" && range[1] % PIECE === 0) reads.add(`${file[1]}:${range[1] / PIECE}`);
    const up = http.request({ host: upstream.hostname, port: upstream.port, path: q.url, method: q.method, headers: q.headers, agent },
      r => { a.writeHead(r.statusCode, r.headers); r.pipe(a); });
    up.on("error", () => a.destroy());
    q.pipe(up);
  });
  await new Promise(resolve => proxy.listen(0, "127.0.0.1", resolve));
  const browser = await chromium.launch({ executablePath: chrome, headless: true, args: ["--use-angle=default", "--enable-gpu",
    "--ignore-gpu-blocklist", "--autoplay-policy=no-user-gesture-required"] });
  let over = false;
  try {
    const page = await browser.newPage();
    page.on("console", message => { over ||= done.test(message.text()); });
    await page.goto(`http://localhost:${proxy.address().port}/?game=${game}${query}`);
    const start = Date.now();
    while (!over && Date.now() - start < SECONDS * 1000) await page.waitForTimeout(500);
    await page.waitForTimeout(4000);
  } finally {
    await browser.close();
    proxy.closeAllConnections();
    proxy.close();
  }
  return over ? [...reads] : null;
}

const result = { piece: PIECE, files: [], reads: {} };
const kept = fs.existsSync(out) ? JSON.parse(fs.readFileSync(out, "utf8")) : null;
if (only.length && kept) Object.assign(result, kept);
const number = file => { let at = result.files.indexOf(file); if (at < 0) at = result.files.push(file) - 1; return at; };
const words = reads => reads.map(read => { const at = read.lastIndexOf(":"); return `${number(read.slice(0, at))}:${read.slice(at + 1)}`; }).join(" ");
const save = () => fs.writeFileSync(out, JSON.stringify(result, null, "\t") + "\n");

if (!result.reads[""]) {
  const menu = await record("", game === "halo2" ? /h2 menu: the scene graded/ : /h3 menu: /);
  if (!menu) throw new Error("the menu never came");
  result.reads[""] = words(menu);
  save();
  console.log(`menu: ${menu.length} pieces`);
}
const inMenu = new Set(result.reads[""].split(" "));
const notLevels = /^(shared|single_player_shared|campaign|mainmenu)\.map$/;
const levels = only.length ? only : listed.filter(name => name.endsWith(".map") && !notLevels.test(name)).map(name => name.slice(0, -4));
await Promise.all(Array.from({ length: Number(atOnce) }, async () => {
  for (let level; (level = levels.shift());) {
    const mission = game === "halo3odst" || /^\d\d/.test(level);
    if (mission && game === "halo2") continue; // (its campaign is off in the browser)
    const reads = await record("&halo-env=" + (mission ? `HALO_H3_START_MISSION=${level}` :
      `HALO_NETWORK_TEST=local:${level}@${game},HALO_NETWORK_TEST_START=3`), mission ? /h3 campaign: checkpoint|lights: .* dynamic lights a frame/ : /network test: tick/);
    if (!reads) { console.log(`${level}: did not start`); continue; }
    result.reads[`${level}.map`] = words(reads).split(" ").filter(read => !inMenu.has(read)).join(" ");
    save();
    console.log(`${level}: ${result.reads[`${level}.map`].split(" ").length} pieces`);
  }
}));
