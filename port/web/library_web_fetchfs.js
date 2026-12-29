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
 *   trip to the server for each. And what a menu or a level is known to
 *   read comes ahead of the game's reads, TITLE_PREFETCH_AT_ONCE pieces at
 *   a time (assets/title-reads/<set>.json, made by
 *   port/web/tools/title-reads.mjs): the game reads a dozen files by turns,
 *   which read-ahead in one file cannot guess. A piece no list has is
 *   fetched as it is read, so an old list costs time alone. These requests
 *   pass the browser's HTTP cache by (no-store), which answers one request
 *   for an address at a time, ranges of it too: the page keeps the pieces
 *   itself (fetch_path_normalization.js).
 */

addToLibrary({
  $wasmFS$JSMemoryRanges: {},

  _wasmfs_create_fetch_backend_js__deps: [
    'platform_web_title_level',
    '$UTF8ToString',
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
        titleListStart(url, info.chunkSize);
        info.pending.set(i, (async () => {
          try {
            var early = await titlePrefetched(url, i);
            if (early) {
              if (wasmFS$JSMemoryRanges[file] === info) {
                info.chunks[i] = early;
                titlePiecesUsed(file, i, i);
              }
              return;
            }
            var response = await fetch(url, {cache: 'no-store', headers:{'Range': `bytes=${start}-${start + info.chunkSize - 1}`}});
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

    // what a set's menu (its list "") and levels (the lists named by their
    // files) read, "file number:piece file number:piece ...": the pieces of
    // the list under way, asked for before the game does
    var TITLE_PREFETCH_AT_ONCE = 6;     // (the browser's connections to a site)
    var TITLE_PREFETCH_UNREAD = 96;     // pieces fetched that the game has not read yet
    var titleLists = new Map();         // a set's address to its lists, once here
    var titleEarly = new Map();         // "address#piece" to the promise of its bytes
    var titleQueue = [];
    var titleUnderWay = 0;
    var titleListNow = '';
    var titleAsked = new Set();         // the pieces the game's own reads have asked for
    // (an address with its double slashes, a mount's, made one)
    function titleAddress(url) {
      return url.replace(/([^:/])\/{2,}/g, '$1/');
    }
    function titleSplit(url) {
      var at = url.lastIndexOf('/');
      var folder = url.slice(0, at);
      // (a file in a folder of the set's, info/: in no list)
      var root = /^(.*\/assets\/)title_files\/([^/]+)$/.exec(folder);
      return root && {folder, lists: `${root[1]}title-reads/${root[2]}.json`};
    }
    function titleListStart(url, chunkSize) {
      url = titleAddress(url);
      var where = titleSplit(url);
      if (!where) return;
      if (!titleLists.has(where.folder)) {
        titleLists.set(where.folder, null);
        fetch(where.lists).then((response) => response.ok ? response.json() : null).then((lists) => {
          if (!lists || lists.piece !== chunkSize) return;
          titleLists.set(where.folder, lists);
          titleListRun(where.folder, lists, titleLevelList());
        }).catch(() => { /* (each piece as it is read) */ });
        return;
      }
      var lists = titleLists.get(where.folder);
      var name = titleLevelList();
      if (lists && titleListNow !== `${where.folder}/${name}`) titleListRun(where.folder, lists, name);
    }
    // the list of the level the game last began to load (web_platform.c)
    function titleLevelList() {
      var level = UTF8ToString(_platform_web_title_level()).toLowerCase();
      return level && level !== 'mainmenu' ? `${level}.map` : '';
    }
    function titleListRun(folder, lists, name) {
      titleListNow = `${folder}/${name}`;
      titleEarly.clear();
      titleQueue = (lists.reads[name] || '').split(' ').filter(Boolean).map((read) => {
        var [file, piece] = read.split(':');
        return {url: `${folder}/${lists.files[file]}`, piece: Number(piece), size: lists.piece};
      }).filter((next) => !titleAsked.has(`${next.url}#${next.piece}`));
      titleQueueGo();
    }
    function titleQueueGo() {
      while (titleQueue.length && titleUnderWay < TITLE_PREFETCH_AT_ONCE && titleEarly.size < TITLE_PREFETCH_UNREAD) {
        var {url, piece, size} = titleQueue.shift();
        titleUnderWay++;
        titleEarly.set(`${url}#${piece}`, titleFetchEarly(url, piece, size));
      }
    }
    async function titleFetchEarly(url, piece, size) {
      try {
        // (its size and version, which the page keeps pieces by: no request)
        await fetch(url, {method: 'HEAD'});
        var response = await fetch(url, {cache: 'no-store', headers: {'Range': `bytes=${piece * size}-${(piece + 1) * size - 1}`}});
        return response.status === 206 ? new Uint8Array(await response.arrayBuffer()) : null;
      } catch (_e) {
        return null;
      } finally {
        titleUnderWay--;
        titleQueueGo();
      }
    }
    // a piece the list fetched, or is fetching; none: it is the read's to fetch
    function titlePrefetched(url, i) {
      url = titleAddress(url);
      var key = `${url}#${i}`;
      var early = titleEarly.get(key);
      titleAsked.add(key);
      if (early) {
        titleEarly.delete(key);
        titleQueueGo();
      } else if (titleQueue.length) {
        titleQueue = titleQueue.filter((next) => next.piece !== i || next.url !== url);
      }
      return early;
    }

    var TITLE_AHEAD_PIECES = 8;
    var TITLE_FILE_KEEP_BYTES = 192 * 1024 * 1024;
    var titlePieces = new Map();   // "file/chunk" to its size, the oldest read first
    var titleBytes = 0;
    // the pieces a read is waiting for or copying, "file/chunk" to how many
    // reads: never let go of. (A read of several pieces waits for the last
    // while other files' reads go on: they let go of its first ones, and the
    // page stopped at a piece that was not there.)
    var titleInUse = new Map();
    function titleHold(file, firstChunk, lastChunk, by) {
      for (var i = firstChunk; i <= lastChunk; i++) {
        var key = file + '/' + i;
        var count = (titleInUse.get(key) || 0) + by;
        if (count > 0) titleInUse.set(key, count); else titleInUse.delete(key);
      }
    }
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
        if (titleInUse.has(key)) continue;
        var [oldFile, oldChunk] = key.split('/');
        if (oldFile == file && oldChunk >= firstChunk && oldChunk <= lastChunk) continue;
        if (wasmFS$JSMemoryRanges[oldFile]) delete wasmFS$JSMemoryRanges[oldFile].chunks[oldChunk];
        titlePieces.delete(key);
        titleBytes -= size;
      }
    }

    // the bytes getFileRange has there, into the game's memory
    function copyRange(file, buffer, length, offset, title) {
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
      if (!fileInfo.whole && title) {
        titlePiecesUsed(file, firstChunk, lastChunk);
      }
      return readLength;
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
        // (a Halo 2 or Halo 3 file's pieces: held until they are copied)
        var title = fileUrl(file).includes('/assets/title_files/');
        var pieceSize = __wasmfs_fetch_get_chunk_size(file);
        var firstHeld = Math.floor(offset / pieceSize);
        var lastHeld = Math.floor((offset+length-1) / pieceSize);
        if (title) titleHold(file, firstHeld, lastHeld, 1);
        try {
          try {
            await getFileRange(file, offset || 0, length);
          } catch (failedResponse) {
            return failedResponse.status === 404 ? -{{{ cDefs.ENOENT }}} : -{{{ cDefs.EBADF }}};
          }
          return copyRange(file, buffer, length, offset, title);
        } finally {
          if (title) titleHold(file, firstHeld, lastHeld, -1);
        }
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
