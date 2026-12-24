// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * The maps' file system (WasmFS's fetch backend: web_platform.c mounts the
 * Xbox maps and the Custom Edition maps with it), Emscripten's own
 * (src/lib/libwasmfs_fetch.js, MIT, as of 6.0.11) with three changes. A user
 * JS library is linked after Emscripten's, so this one replaces it.
 *
 * - A file's size alone (getSize: stat, the game looking for a file) costs
 *   no download. Emscripten's asked for its size with a HEAD and then, its
 *   length 0 working out to chunk 0, fetched the file's first chunk anyway,
 *   or a small file whole: listing a hundred Custom Edition maps downloaded
 *   over 30 MB (each map's first 256 KB) before a phone's menus answered.
 *   The size comes from the HEAD alone now (this site's page answers the
 *   Custom Edition maps' HEADs from their index.json: fetch_path_normalization.js),
 *   and the data is fetched on the first read.
 * - A file kept whole (a small one, or a server without byte ranges) is
 *   read from that copy on every read: Emscripten's, past the first read,
 *   counted its chunks at the mount's chunk size against the whole file's
 *   length and asked again for pieces it had.
 * - Halo 2's and Halo 3's files (assets/title_files, gigabytes) keep only
 *   their last pieces read in memory, TITLE_FILE_KEEP_BYTES in all: the
 *   others come again from the browser's storage, where the page keeps them.
 *   Read piece after piece, the next ones (twice as many as were read so
 *   far, TITLE_AHEAD_PIECES at most) are fetched at the same time, ahead of
 *   the reads: one at a time, a level of a few hundred pieces waited a round
 *   trip to the server for each.
 */

addToLibrary({
  $wasmFS$JSMemoryRanges: {},

  _wasmfs_create_fetch_backend_js__deps: [
    '$wasmFS$backends',
    '$wasmFS$JSMemoryRanges',
    '_wasmfs_fetch_get_file_url',
    '_wasmfs_fetch_get_chunk_size',
  ],
  _wasmfs_create_fetch_backend_js: async function(backend) {
    function fileUrl(file) {
      var name = UTF8ToString(__wasmfs_fetch_get_file_url(file));
      if (name.indexOf('://') !== -1) return name;
      try {
        return new URL(name, self.location.origin).toString();
      } catch (_e) {
        throw {status: 404};
      }
    }

    // the whole file fetched, into its one chunk
    async function fetchWhole(file, url) {
      var wholeFileReq = await fetch(url);
      if (!wholeFileReq.ok) {
        throw wholeFileReq;
      }
      var wholeFileData = new Uint8Array(await wholeFileReq.arrayBuffer());
      wasmFS$JSMemoryRanges[file] = {
        size: wholeFileData.byteLength,
        chunks: [wholeFileData],
        chunkSize: wholeFileData.byteLength,
        whole: true,
      };
    }

    // the file's bytes from offset, len of them, fetched into JS memory if
    // they are not there yet; len 0: its size alone
    async function getFileRange(file, offset, len) {
      var url = fileUrl(file);
      var chunkSize = __wasmfs_fetch_get_chunk_size(file);
      offset ??= 0;
      len ??= chunkSize;
      if (!(file in wasmFS$JSMemoryRanges) || !wasmFS$JSMemoryRanges[file]) {
        var fileInfo = await fetch(url, {method:'HEAD', headers:{'Range': 'bytes=0-'}});
        var known = fileInfo.ok && fileInfo.headers.has('Content-Length');
        var size = known ? parseInt(fileInfo.headers.get('Content-Length'), 10) : 0;
        if (known && fileInfo.headers.get('Accept-Ranges') == 'bytes' && size > chunkSize*2) {
          wasmFS$JSMemoryRanges[file] = {
            size,
            chunks: [],
            chunkSize: chunkSize,
            lastRead: -2,
            run: 0
          };
        } else if (known && len === 0) {
          // (kept whole once read: its size for now)
          wasmFS$JSMemoryRanges[file] = {
            size,
            chunks: [],
            chunkSize: size,
            whole: true,
          };
          return;
        } else {
          // may as well/forced to download the whole file
          await fetchWhole(file, url);
          return;
        }
      }
      var info = wasmFS$JSMemoryRanges[file];
      if (len === 0) {
        return;
      }
      if (info.whole) {
        if (!info.chunks[0]) {
          await fetchWhole(file, url);
        }
        return;
      }
      len = Math.min(len, info.size - offset);
      if (len <= 0) {
        return;
      }
      // In which chunks does the range start and end? E.g. 5-14 with chunk
      // size 8 is in chunks 0 and 1.
      var firstChunk = (offset / chunkSize) | 0;
      var lastChunk = ((offset+len-1) / chunkSize) | 0;
      var allPresent = true;
      var i;
      for (i = firstChunk; i <= lastChunk; i++) {
        if (!info.chunks[i]) {
          allPresent = false;
          break;
        }
      }
      if (url.includes('/assets/title_files/')) {
        await titleRange(file, url, info, firstChunk, lastChunk);
        return;
      }
      if (allPresent) {
        return;
      }
      // one request for all the chunks needed, up to the last byte of the
      // last chunk
      var start = firstChunk * chunkSize;
      var end = (lastChunk+1) * chunkSize;
      var response = await fetch(url, {headers:{'Range': `bytes=${start}-${end-1}`}});
      if (!response.ok) {
        throw response;
      }
      var bytes = new Uint8Array(await response.arrayBuffer());
      for (i = firstChunk; i <= lastChunk; i++) {
        info.chunks[i] = bytes.slice(i*chunkSize-start,(i+1)*chunkSize-start);
      }
    }

    // one piece of a Halo 2 or Halo 3 file, fetched once at a time
    function titlePiece(file, url, info, i) {
      if (info.chunks[i]) return Promise.resolve();
      info.pending ??= new Map();
      if (!info.pending.has(i)) {
        var start = i * info.chunkSize;
        info.pending.set(i, (async () => {
          try {
            var response = await fetch(url, {headers:{'Range': `bytes=${start}-${start + info.chunkSize - 1}`}});
            if (!response.ok) {
              throw response;
            }
            var bytes = new Uint8Array(await response.arrayBuffer());
            // (a server without ranges answers with the file whole)
            if (response.status === 200 && bytes.length > info.chunkSize) {
              bytes = bytes.slice(start, start + info.chunkSize);
            }
            if (wasmFS$JSMemoryRanges[file] === info) {
              info.chunks[i] = bytes;
              titlePiecesUsed(file, i, i);
            }
          } finally {
            info.pending.delete(i);
          }
        })());
      }
      return info.pending.get(i);
    }

    // the pieces firstChunk to lastChunk there, and the next ones asked for
    async function titleRange(file, url, info, firstChunk, lastChunk) {
      if (firstChunk === info.lastRead + 1) {
        info.run += lastChunk - firstChunk + 1;
      } else if (firstChunk !== info.lastRead) {
        info.run = lastChunk - firstChunk;
      } else {
        info.run += lastChunk - firstChunk;
      }
      info.lastRead = lastChunk;
      var pieces = Math.ceil(info.size / info.chunkSize);
      var ahead = Math.min(lastChunk + Math.min(info.run * 2, TITLE_AHEAD_PIECES), pieces - 1);
      var wanted = [];
      for (var i = firstChunk; i <= lastChunk; i++) {
        if (!info.chunks[i]) wanted.push(titlePiece(file, url, info, i));
      }
      for (; i <= ahead; i++) {
        if (!info.chunks[i]) titlePiece(file, url, info, i).catch(() => { /* (asked for again by its read) */ });
      }
      if (wanted.length) {
        await Promise.all(wanted);
        // (one let go of again meanwhile, for the others')
        for (i = firstChunk; i <= lastChunk; i++) {
          while (!info.chunks[i]) await titlePiece(file, url, info, i);
        }
      }
    }

    var TITLE_AHEAD_PIECES = 8;
    var TITLE_FILE_KEEP_BYTES = 192 * 1024 * 1024;
    var titlePieces = new Map();   // "file/chunk" to its size, the oldest read first
    var titleBytes = 0;
    function titlePiecesUsed(file, firstChunk, lastChunk) {
      var info = wasmFS$JSMemoryRanges[file];
      for (var i = firstChunk; i <= lastChunk; i++) {
        var key = file + '/' + i;
        var had = titlePieces.get(key);
        titlePieces.delete(key);
        titlePieces.set(key, info.chunks[i].length);
        titleBytes += info.chunks[i].length - (had || 0);
      }
      for (var [key, size] of titlePieces) {
        if (titleBytes <= TITLE_FILE_KEEP_BYTES) break;
        var [oldFile, oldChunk] = key.split('/');
        if (oldFile == file && oldChunk >= firstChunk && oldChunk <= lastChunk) continue;
        if (wasmFS$JSMemoryRanges[oldFile]) delete wasmFS$JSMemoryRanges[oldFile].chunks[oldChunk];
        titlePieces.delete(key);
        titleBytes -= size;
      }
    }

    wasmFS$backends[backend] = {
      allocFile: async (file) => { /* nop */ },
      freeFile: async (file) => {
        wasmFS$JSMemoryRanges[file] = undefined;
      },

      write: async (file, buffer, length, offset) => {
        console.error('TODO: file writing in fetch backend? read-only for now');
      },

      read: async (file, buffer, length, offset) => {
        if (offset < 0 || length <= 0) {
          return 0;
        }
        try {
          await getFileRange(file, offset || 0, length);
        } catch (failedResponse) {
          return failedResponse.status === 404 ? -{{{ cDefs.ENOENT }}} : -{{{ cDefs.EBADF }}};
        }
        var fileInfo = wasmFS$JSMemoryRanges[file];
        length = Math.min(length, fileInfo.size-offset);
        if (length <= 0) {
          return 0;
        }
        var chunks = fileInfo.chunks;
        var chunkSize = fileInfo.chunkSize;
        var firstChunk = (offset / chunkSize) | 0;
        var lastChunk = ((offset+length-1) / chunkSize) | 0;
        var readLength = 0;
        for (var i = firstChunk; i <= lastChunk; i++) {
          var chunk = chunks[i];
          var start = Math.max(i*chunkSize, offset);
          var chunkStart = i*chunkSize;
          var end = Math.min(chunkStart+chunkSize, offset+length);
          HEAPU8.set(chunk.subarray(start-chunkStart, end-chunkStart), buffer+(start-offset));
          readLength = end - offset;
        }
        if (!fileInfo.whole && fileUrl(file).includes('/assets/title_files/')) {
          titlePiecesUsed(file, firstChunk, lastChunk);
        }
        return readLength;
      },
      getSize: async (file) => {
        try {
          await getFileRange(file, 0, 0);
        } catch (failedResponse) {
          return 0;
        }
        return wasmFS$JSMemoryRanges[file].size;
      },
    };
  },
});
