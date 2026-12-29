// SPDX-License-Identifier: GPL-3.0-or-later
// The maps' file system (library_web_fetchfs.js) with Halo 2's and Halo 3's
// files, more of them read at once than it keeps in memory: every read gets
// its own bytes, and no read finds a piece let go of under it.
"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const PIECE = 64;
const FILES = 6;
const PIECES = 40;

function byteAt(file, offset) {
  return (file * 31 + offset * 7 + (offset >> 6) * 13) & 255;
}

function randomFrom(seed) {
  return () => {
    seed = (seed * 1103515245 + 12345) & 0x7fffffff;
    return seed / 0x7fffffff;
  };
}

async function backend(keepBytes, random) {
  let source = fs.readFileSync(path.join(__dirname, "../library_web_fetchfs.js"), "utf8");
  const kept = source.replace("192 * 1024 * 1024", String(keepBytes));
  assert.notEqual(kept, source, "the kept bytes are set here");
  source = kept.replace(/\{\{\{ cDefs\.(\w+) \}\}\}/g, "44");
  const size = PIECE * PIECES;
  const names = new Map();
  const context = {
    HEAPU8: new Uint8Array(1 << 20), URL, Map, Set, Promise, Math, Uint8Array, console,
    self: { location: { origin: "http://localhost" } },
    wasmFS$JSMemoryRanges: {}, wasmFS$backends: {},
    UTF8ToString: (value) => value,
    _platform_web_title_level: () => "",
    __wasmfs_fetch_get_file_url: (file) => `http://localhost/assets/title_files/halo3_mcc/${file}.map`,
    __wasmfs_fetch_get_chunk_size: () => PIECE,
    fetch: async (url, options = {}) => {
      for (let wait = Math.floor(random() * 6); wait > 0; wait--) await new Promise(setImmediate);
      if (!url.endsWith(".map")) return { ok: false, status: 404 };
      const headers = new Map([["Content-Length", String(size)], ["Accept-Ranges", "bytes"]]);
      if (options.method === "HEAD") return { ok: true, status: 200, headers };
      const [, first, last] = /bytes=(\d+)-(\d+)/.exec(options.headers.Range).map(Number);
      const file = Number(/(\d+)\.map$/.exec(url)[1]);
      names.set(url, file);
      const bytes = Uint8Array.from({ length: Math.min(last, size - 1) - first + 1 }, (_, i) => byteAt(file, first + i));
      return { ok: true, status: 206, headers, arrayBuffer: async () => bytes.buffer };
    },
  };
  context.addToLibrary = (library) => { context.library = library; };
  vm.runInNewContext(source, context);
  await context.library._wasmfs_create_fetch_backend_js(1);
  return { files: context.wasmFS$backends[1], heap: context.HEAPU8, ranges: context.wasmFS$JSMemoryRanges, size };
}

test("reads of several pieces at once, with room for few of them, all get their bytes", async () => {
  for (let seed = 1; seed <= 20; seed++) {
    const random = randomFrom(seed);
    const { files, heap, ranges, size } = await backend(PIECE * 6, random);
    await Promise.all(Array.from({ length: FILES }, async (_, file) => {
      const buffer = file * 65536;
      for (let read = 0; read < 60; read++) {
        const offset = Math.floor(random() * (size - 1));
        const length = Math.min(1 + Math.floor(random() * PIECE * 5), size - offset);
        assert.equal(await files.read(file, buffer, length, offset), length);
        for (let i = 0; i < length; i++) {
          if (heap[buffer + i] !== byteAt(file, offset + i)) assert.fail(`seed ${seed}: file ${file} at ${offset + i}`);
        }
      }
    }));
    // (and what is kept stays small once nothing is being read)
    await files.read(0, 0, 1, 0);
    await new Promise((done) => setTimeout(done, 5));
    const pieces = Object.values(ranges).reduce((sum, info) => sum + Object.keys(info.chunks).length, 0);
    assert.ok(pieces <= 6 + FILES * 5, `${pieces} pieces kept`);
  }
});

test("a read past the end gives what is there", async () => {
  const { files, size } = await backend(PIECE * 6, randomFrom(3));
  assert.equal(await files.read(1, 0, 100, size - 10), 10);
  assert.equal(await files.read(1, 0, 100, size), 0);
  assert.equal(await files.getSize(1), size);
});
