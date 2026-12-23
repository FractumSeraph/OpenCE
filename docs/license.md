# License

This page is ChupathingyCE's, for its own code. For this fork as a whole
(AGPL-3.0-or-later) see the [README](../README.md#license); for the code this
fork wrote, the next section.

## This fork's own code

FractumSeraph's own code in this repository is licensed under the GNU
General Public License, version 3 or (at your option) any later version
(`GPL-3.0-or-later`), with the
[console SDK permission](#console-sdk-permission) below. That is the license
ChupathingyCE asks of contributions, so ChupathingyCE can use all of it, as
can any project under the GPL. It holds for what was committed before this
page said so, too.

It covers:

- the files that exist only in this fork, such as the BitTorrent map
  downloads (`port/linux/src/torrent*.c`, `map_torrents.c`), the fair play
  checks (`network_fairplay.c`), the game recordings (`network_recording.c`)
  and the replay viewer, Watch (`sightjack.c`), the shared ban lists, the
  browser build (`port/web`) and the self-hosting kit (`services`). The code
  files say so on their first line (`SPDX-License-Identifier`);
- this fork's changes to files that came from ChupathingyCE or OpenCE,
  whatever the rest of the file is under.

It doesn't cover, because it isn't ours to license:

- **OpenCE's code from 2026-10-19 on** (its commit `4b09168e7`), which is
  AGPL-3.0-or-later. A few whole files here came that way
  (`port/linux/game/ce_locale.h`, for one), and many files both projects
  have worked on hold some of it. To see which lines, for any file:

      git fetch https://github.com/OpenCommunityEdition/OpenCE main:refs/upstream/opence
      git fetch https://github.com/ChupathingyCE/chupathingyce main:refs/upstream/chupa
      python tools/opence_lines.py port/linux/game/network_distributed.c

- code others wrote and gave to this fork under their own terms: the browser
  build began as [web-halo](https://github.com/ecumene/web-halo) and its touch
  controls as [Halo Mobile](https://github.com/OMG-Guest/Halo-Mobile)'s, both
  CC0 1.0, so nothing stands in the way of using them under the GPL either;
- third-party code, fonts and art, and anything of Halo's.

The game built from all of it together, and each release of it, stays under
the AGPL-3.0-or-later, because OpenCE's code is in it. The GPL and the AGPL
allow that combination (section 13 of each).

## Chupathingy's

Chupathingy is free software: you can redistribute it and modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License or (at your option) any later
version (`GPL-3.0-or-later`). It comes with no warranty. The full text is in
[LICENSE](../LICENSE).

- **From 0.8.0.** The GPL applies from the commit that made the change
  onward, and so from release 0.8.0. Releases up to and including 0.7.5d, and
  the source at every commit before the change, were released under
  [CC0 1.0](../LICENSES/CC0-1.0.txt) and stay that way.
- **What Chupathingy builds on.** The Halo CE decompilation
  ([punpckhdq/halo](https://github.com/punpckhdq/halo) and
  [bnunu/halo-1](https://github.com/bnunu/halo-1)) and the port Chupathingy
  began from were released under CC0 1.0 when Chupathingy took them, which
  lets anyone build on them under any terms. Their later work is under their
  own licenses. Chupathingy's code, including its changes to theirs, is GPL
  from 0.8.0.
- **Delta.** Delta's code is GPL from 0.8.0 like the rest; earlier
  versions of it stay CC0 for anyone already using them. The protocol
  itself ([docs/delta/README.md](delta/README.md)) is a description anyone may
  implement, under any license, without using this code.
- **The Steam link code is MIT.** The Steam content client
  (`port/linux/src/steam_content`), the Steam bridge
  (`port/linux/src/steam_client_bridge.*`, `steam_bridge_*.c`,
  `posix_steam_bridge.c`, `port/windows/src/win32_steam_bridge.c`) and their
  tests are licensed under the [MIT license](../LICENSES/MIT.txt), copyright
  Milenko x Horrible Dev, so other projects can reuse them with credit. The
  Workshop screens that use them stay GPL like the rest of the game.
- **Third-party code, fonts and art** keep their own licenses, which are
  beside them (`port/third_party`, `port/assets/fonts`,
  `port/linux/ui/fonts`, `port/assets/prompts`, `port/assets/hud`,
  `port/assets/menus`).
  Every download carries two license files:
  `LICENSE.txt` (Chupathingy's) and `THIRD-PARTY-NOTICES.txt`, the notices
  and full license texts of everything else built in, made at build time
  from `port/notices/components.json` (`tools/third_party_notices.py`).
- **Other people's work.** Code and art used with their authors'
  permission, and what we use under their own licenses, are listed in
  [permissions.md](permissions.md).
- **Halo itself is not covered.** The license covers the work of
  Chupathingy's authors. It gives no rights in Halo, its maps or anything
  else Microsoft owns.
- **Source.** Each release's source is its tag in this repository.

## Console SDK permission

Chupathingy's code is also built for consoles by
Warthog ([warthog-xbox](https://github.com/ChupathingyCE/warthog-xbox),
[warthog-360](https://github.com/ChupathingyCE/warthog-360),
[warthog-wiiu](https://github.com/ChupathingyCE/warthog-wiiu) and
[warthog-switch](https://github.com/ChupathingyCE/warthog-switch)), and anyone may build
Warthog themselves with a console maker's SDK. This permission covers that:

> **Additional permission under GNU GPL version 3 section 7**
>
> If you modify this Program, or any covered work, by linking or combining
> it with the libraries of a Microsoft Xbox or Xbox 360 software development
> kit (such as the Xbox Development Kit and the Xbox 360 SDK, including
> their `xnet.lib` and Direct3D libraries), or a modified version of those
> libraries, containing parts covered by the terms of those kits' licenses,
> the licensors of this Program grant you additional permission to convey
> the resulting work. Corresponding Source for a non-source form of such a
> combination shall include the source code of the covered work, and need
> not include the source code of those libraries.

The permission only lifts the GPL's own objection. It grants no rights in
Microsoft's libraries, whose own terms still apply, and you may remove it
from your copies (section 7). Chupathingy's and Warthog's own published
builds are made only with free tools and libraries.
