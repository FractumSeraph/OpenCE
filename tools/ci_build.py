#!/usr/bin/env python3
"""Builds one port in one configuration, as the GitHub workflow does
(.github/workflows/build.yml), and collects what it built into dist/:

    python tools/ci_build.py linux debug
    python tools/ci_build.py android64 release
    python tools/ci_build.py server-x64 release --alpine
    python tools/ci_build.py linux profile
    python tools/ci_build.py web release
    python tools/ci_build.py freebsd64 release      (on FreeBSD)
    python tools/ci_build.py steamdeck release      (the Steam Deck's own build)

Builds are portable (any x86-64 processor; for the arm64 server, any
64-bit ARM), so they run on other computers. Debug builds skip link-time and profile-guided optimisation,
which only make the build slower; release builds use both, as a local
release build does (profile-guided optimisation needs clang 22 or later,
and is skipped with an older one). A profile build is a debug build with
configure.py --profile (the profiling build: the 32-bit Linux and Windows
builds and Android have one), so that the profiling build is built too:
dist/chupathingyce-<platform>-profile (the Android app's is Gradle's debug
variant). CI_COMPILER_LAUNCHER (ccache, say) is passed on as
--compiler-launcher.

The version comes from the environment (tools/version.py), which
ChupathingyCE's release workflows set: HALO_VERSION (0.5.0b, or
0.5.0b-nightly.42), and HALO_RELEASE_BUILD=1 for a release (whose version
must be VERSION's). Without them, a build is VERSION's -dev and never looks
for updates.

The Android app is signed with ChupathingyCE's key when
port/android/keystore.properties is there (the release workflows write it;
port/android/README.md): chupathingyce-android64-<config>.apk. Without it
(pull requests, forks), the debug build has the runner's own key,
chupathingyce-android64-debug-testkey.apk, which installs over nothing
signed with ChupathingyCE's key, and the release build is unsigned,
chupathingyce-android-release-unsigned.apk. The native 64-bit app
(android64) is the same app, built and named the same way:
chupathingyce-android64-<config>.apk and so on, and so is the native 32-bit
ARM app (android32), for a 32-bit-only Android such as a Galaxy Watch's.

The Steam Deck's build (steamdeck) is ninja linux64 configured with
--steam-deck (docs/steamdeck.md): Zen 2 code, the Deck's defaults, and no
updates of its own. It goes into dist/chupathingyce-steamdeck-<config>
with the Linux build's files and the Deck's launcher, chupathingy-deck.sh
(port/linux/steamdeck), which Steam's "Add a Non-Steam Game" starts. It is a
test build, published from 0.9.3a as Chupathingy-<version>-SteamDeck.zip
while the command repository's manifest says so.

The dedicated server (server-x86, server-x64, server-arm64:
tools/server_build.py) is built against musl, so that it is one static
program: on a musl system (Alpine Linux) as it is, or with --alpine in
Alpine's Docker container of the server's architecture (an x86 one runs on
an x86-64 machine, an arm64 one on an arm64 machine); it goes into
dist/chupathingyce-server-linux-<arch> (-debug for a debug build), with
its README and playlists. A release's server there is stripped of its debug
information; a debug build's keeps it. The Windows servers
(server-windows, server-windows64: tools/windows_build.py, on Windows) go
into dist/chupathingyce-server-windows-x86 and -x64, with start-server.bat
and its README (server/windows); their symbols are their PDBs, apart.

OpenCE's web build ("web": tools/web_build.py, port/web/README.md) needs
Emscripten (emcc on the PATH, as emsdk_env.sh puts it);
dist/halo-web-<config>/ is the whole site, which a static host serves as it
is. This fork's browser build (ninja browser) is built by web.yml.

    python tools/ci_build.py sums release/

writes release/SHA256SUMS: a line for each file of the folder (the
release's assets: the workflow zips each build there), "<sha256 hex>  <name>",
as sha256sum writes it and `sha256sum -c` reads it. OpenCE's workflow signs it
with OpenCE's release key (tools/release_sign.sh: SHA256SUMS.sig, checked
against deploy/release-key.pub) and publishes both with the release; the
fork's self-updater does not read it: its updates are checked with the
fork's own key (updates.json.sig and each zip's .sig, update_key.h).
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

from tools import package_check  # noqa: E402
from tools.version import base_version, commit, release_build, version  # noqa: E402

# what each port's build leaves, and what goes into dist/
OUTPUTS = {
    # (and the SDL3 each portable build brings, tools/linux_build.py, with its
    # zlib license, as the release carries the other libraries')
    "linux": ["build/linux/halo", "build/linux/libSDL3.so.0", "build/linux/SDL3-LICENSE.txt"],
    # the native 64-bit build (ninja linux64; tools/linux64_build.py)
    "linux64": ["build/linux64/halo", "build/linux64/libSDL3.so.0", "build/linux64/SDL3-LICENSE.txt"],
    # the Steam Deck's own build: ninja linux64 configured with --steam-deck
    # (BUILT_AS), with its launcher and notes (STEAM_DECK_FILES)
    "steamdeck": ["build/linux64/halo", "build/linux64/libSDL3.so.0"],
    # the native 64-bit FreeBSD build (ninja freebsd64; tools/unix64_build.py),
    # built on FreeBSD: SDL3 is the system's package (pkg install sdl3), not
    # brought along
    "freebsd64": ["build/freebsd64/halo"],
    "windows": ["build/windows/halo.exe", "build/windows/SDL3.dll"],
    # the native 64-bit build (ninja windows64; tools/windows_build.py)
    "windows64": ["build/windows64/halo.exe", "build/windows64/SDL3.dll"],
    "android": [],  # the APK, below
    # the native 64-bit app (ninja android64; tools/android64_build.py): the
    # same app, built with -Pnative64, its APK below
    "android64": [],
    # the native 32-bit ARM app (ninja android32; tools/android32_build.py):
    # the same app, built with -Pnative32, its APK below
    "android32": [],
    # the application (universal and self-contained: --portable), whole
    "macos": ["build/macos/ChupathingyCE.app"],
    # the dedicated server (ninja server-<arch>; tools/server_build.py)
    "server-x86": ["build/server-x86/chupathingyce-server"],
    "server-x64": ["build/server-x64/chupathingyce-server"],
    "server-arm64": ["build/server-arm64/chupathingyce-server"],
    "web": [],  # the site, below
    # the dedicated servers for Windows (ninja server-windows, server-windows64;
    # tools/windows_build.py)
    "server-windows": ["build/server-windows/chupathingyce-server.exe"],
    "server-windows64": ["build/server-windows64/chupathingyce-server.exe"],
}
# the builds made by another's ninja target, with options of their own
BUILT_AS = {"steamdeck": "linux64"}
# the Steam Deck's launcher and its notes, beside the game (port/linux/steamdeck)
# (packaged: the file that makes it a packaged install, packaged_install.h:
# it is updated by downloading the next one, its data and settings in
# ~/.local/share/chupathingyce)
STEAM_DECK_FILES = ["port/linux/steamdeck/chupathingy-deck.sh", "port/linux/steamdeck/README-steamdeck.txt",
    "port/linux/steamdeck/packaged"]
# RecompLauncher's description of the game (recomplauncher.com's format),
# copied into each desktop download and the AppImage's root
RECOMPLAUNCHER_FILE = "recomplauncher.json"
# the servers' Alpine Linux (--alpine), and Docker's name for each one's
# architecture
ALPINE_IMAGE = "alpine:3.22"
# (libstdc++-dev: the C++ library's static archive, for a Halo 2 server's Jolt
# Physics, tools/server_build.py)
ALPINE_PACKAGES = ["clang", "lld", "llvm", "gcc", "libstdc++-dev", "musl-dev", "linux-headers", "python3", "samurai",
                   "ccache"]
DOCKER_PLATFORMS = {"server-x86": "linux/386", "server-x64": "linux/amd64", "server-arm64": "linux/arm64"}
# the builds that have a profiling build (configure.py --profile:
# tools/linux_build.py configuration_defines)
PROFILE_PLATFORMS = {"linux", "windows", "android"}
# each Android build's Gradle output folder (the native 64-bit app's is
# its own, app/build.gradle) and its Gradle options
ANDROID_BUILDS = {
    "android": ("port/android/app/build/outputs/apk", []),
    "android64": ("port/android/app/build-native64/outputs/apk", ["-Pnative64"]),
    "android32": ("port/android/app/build-native32/outputs/apk", ["-Pnative32"]),
}


def run(command, cwd=ROOT):
    print("+", " ".join(str(part) for part in command), flush=True)
    if not os.environ.get("GITHUB_ACTIONS"):
        subprocess.run([str(part) for part in command], cwd=cwd, check=True)
        return
    # (on GitHub Actions: its output passed on as it comes, and a failed
    # command's compiler and linker errors made annotations too, which the
    # run's page shows, and the checks API gives without signing in)
    errors = []
    process = subprocess.Popen([str(part) for part in command], cwd=cwd, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, text=True, errors="replace")
    for line in process.stdout:
        sys.stdout.write(line)
        if re.search(r"error[:\s]|undefined (reference|symbol)|FAILED:", line) and len(errors) < 40:
            errors.append(line.strip())
    sys.stdout.flush()
    if process.wait():
        for line in errors:
            print(f"::error::{line[:400]}", flush=True)
        raise subprocess.CalledProcessError(process.returncode, command)


def write_sums(folder: Path) -> int:
    """folder/SHA256SUMS: each file's SHA-256 and name, in name order (the
    sums file itself and its signature left out)"""
    lines = []
    for path in sorted(folder.iterdir(), key=lambda item: item.name):
        if not path.is_file() or path.name in ("SHA256SUMS", "SHA256SUMS.sig"):
            continue
        digest = hashlib.sha256()
        with path.open("rb") as file:
            for chunk in iter(lambda: file.read(1 << 20), b""):
                digest.update(chunk)
        lines.append(f"{digest.hexdigest()}  {path.name}\n")
    if not lines:
        print(f"{folder}: no files to sum", file=sys.stderr)
        return 1
    (folder / "SHA256SUMS").write_text("".join(lines), encoding="utf-8", newline="\n")
    print(f"{folder / 'SHA256SUMS'}: {len(lines)} files", flush=True)
    return 0


def main() -> int:
    if len(sys.argv) == 3 and sys.argv[1] == "sums":
        return write_sums(Path(sys.argv[2]))
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("platform", choices=sorted(OUTPUTS))
    parser.add_argument("config", choices=["debug", "release", "profile"])
    parser.add_argument("--alpine", action="store_true",
                        help="a server: build it in Alpine Linux's Docker container (musl, static)")
    parser.add_argument("--without-ragdolls", action="store_true",
                        help="without ragdolls and their Jolt Physics (configure.py --without-ragdolls)")
    parser.add_argument("--window-rebase", action="store_true",
                        help="windows: the Xbox memory window wherever it fits (configure.py --window-rebase), "
                        "as Chupathingy32's Windows build has it")
    parser.add_argument("--halo2", action="store_true",
                        help="a 64-bit server with Halo 2 mode (configure.py --halo2), for a Halo 2 server's image")
    args = parser.parse_args()
    server = args.platform.startswith("server-")
    # (the repository whose releases are these builds, as GitHub names the one
    # this runs in: a fork's builds look for updates in the fork's releases,
    # port/linux/src/updater.c)
    repository = os.environ.get("GITHUB_REPOSITORY", "")
    if re.fullmatch(r"[A-Za-z0-9-]+/[A-Za-z0-9._-]+", repository):
        os.environ["HALO_UPDATE_REPOSITORY"] = repository
        os.environ["HALO_UPDATE_GAME_REPOSITORY"] = repository
        print(f"updates from {repository}", flush=True)
    if args.config == "profile" and args.platform not in PROFILE_PLATFORMS:
        parser.error(f"{args.platform} has no profiling build (configure.py --profile): "
                     f"{', '.join(sorted(PROFILE_PLATFORMS))} have one")
    # (the ninja target and build folder: build/<target>)
    target = BUILT_AS.get(args.platform, args.platform)
    if args.halo2 and args.platform not in ("server-x64", "server-arm64"):
        parser.error("--halo2 is for the 64-bit servers (the desktop builds and android64 always have it)")
    if args.alpine:
        if not server:
            parser.error("--alpine builds the servers only")
        return alpine_build(args.platform, args.config, args.halo2)

    configure = [sys.executable, "configure.py", "--portable"]
    if server:
        # (the profiles are the 32-bit game's, which the servers' clang may
        # not read; a server's work is light)
        configure.append("--pgo=off")
    if args.config == "release":
        configure.append("--release")
    else:
        configure += ["--lto=off", "--pgo=off"]
    if args.config == "profile":
        configure.append("--profile")
    launcher = os.environ.get("CI_COMPILER_LAUNCHER")
    if launcher:
        configure += ["--compiler-launcher", launcher]
    if args.without_ragdolls:
        configure.append("--without-ragdolls")
    # (the 64-bit builds of the desktop, and this fork's of Android, carry Halo 2 mode, which stays off until
    # the player picks it: configure.py --halo2)
    if target in ("macos", "linux64", "windows64", "android64") or args.halo2:
        configure.append("--halo2")
    if args.platform == "steamdeck":
        configure.append("--steam-deck")
    if args.window_rebase:
        if args.platform != "windows":
            parser.error("--window-rebase builds the 32-bit Windows build only")
        configure.append("--window-rebase")
    # a fork's release (FractumSeraph/OpenCE: every push to its main, the
    # workflow's HALO_FORK_RELEASE): VERSION's with -fs.<run number>, five
    # digits, which the updater orders by its suffix (updater_newer); a
    # release's build, whose updater looks for newer ones in the fork's
    # releases (HALO_UPDATE_REPOSITORY); the run number is its build number
    # too (HALO_BUILD_NUMBER: OpenCE's build information, which a client
    # tells the hosts it joins and halo --server shows, tools/linux_build.py
    # build_info_defines)
    if os.environ.get("HALO_FORK_RELEASE") == "1" and os.environ.get("GITHUB_RUN_NUMBER", "").isdigit():
        os.environ["HALO_VERSION"] = f"{base_version()}-fs.{int(os.environ['GITHUB_RUN_NUMBER']):05d}"
        os.environ["HALO_RELEASE_BUILD"] = "1"
        os.environ["HALO_BUILD_NUMBER"] = str(int(os.environ["GITHUB_RUN_NUMBER"]))
    # a release is VERSION's (or a fork's, as above), and nothing else is one
    if release_build() and version() != base_version() and not version().startswith(f"{base_version()}-fs."):
        print(f"error: a release build of {version()}, but VERSION is {base_version()}", file=sys.stderr)
        return 1
    print(f"version {version()}{' (a release)' if release_build() else ''}", flush=True)
    run(configure)

    if args.platform == "web":
        # the whole site (tools/web_build.py), its licences in licenses.txt
        run(["ninja", "web"])
        dist = ROOT / "dist" / f"halo-web-{args.config}"
        if dist.exists():
            shutil.rmtree(dist)
        shutil.copytree(ROOT / "build/web/site", dist)
        print(f"build/web/site -> {dist.relative_to(ROOT)}", flush=True)
        return 0
    apk_names = {}
    if args.platform in ANDROID_BUILDS:
        # the native part, then the app around it (Gradle's variant of the
        # same name), named for its signature
        run(["ninja", args.platform])
        gradlew = "gradlew.bat" if os.name == "nt" else "./gradlew"
        apks, options = ANDROID_BUILDS[args.platform]
        # (a profile build is Gradle's debug variant)
        variant = "release" if args.config == "release" else "debug"
        signed_apk = f"{apks}/{variant}/app-{variant}.apk"
        # (what Gradle calls the release build without a key: app/build.gradle)
        unsigned_apk = f"{apks}/release/app-release-unsigned.apk"
        for stale in (signed_apk, unsigned_apk):
            (ROOT / stale).unlink(missing_ok=True)
        run([gradlew, "--console=plain", "-q", *options, f"assemble{variant.capitalize()}"],
            cwd=ROOT / "port/android")
        if (ROOT / "port/android/keystore.properties").exists():
            apk, name = signed_apk, f"chupathingyce-{args.platform}-{args.config}.apk"
        elif variant == "debug":
            apk, name = signed_apk, f"chupathingyce-{args.platform}-{args.config}-testkey.apk"
        else:
            apk, name = unsigned_apk, f"chupathingyce-{args.platform}-release-unsigned.apk"
        outputs = [apk]
        apk_names[apk] = name
    else:
        run(["ninja", target])
        outputs = OUTPUTS[args.platform]

    if server:
        return server_dist(args.platform, args.config, outputs)

    dist = ROOT / "dist" / f"chupathingyce-{args.platform}-{args.config}"
    if dist.exists():
        shutil.rmtree(dist)
    dist.mkdir(parents=True)
    for output in outputs:
        if (ROOT / output).is_dir():
            # (a bundle: its symbolic links as they are, for its signature)
            shutil.copytree(ROOT / output, dist / Path(output).name, symlinks=True)
        else:
            shutil.copy2(ROOT / output, dist / apk_names.get(output, Path(output).name))
        print(f"{output} -> {dist.relative_to(ROOT)}", flush=True)
    if args.platform == "macos":
        # (the SDL3 inside it, the build's own: zlib license)
        shutil.copy2(ROOT / "build/macos/third_party/SDL3/LICENSE.txt", dist / "SDL3-LICENSE.txt")
    if args.platform in ("windows", "windows64"):
        # the symbols of halo.exe and SDL3.dll, apart (players do not need
        # them): tools/symbolize_crash.py reads debug.txt's crash lines and
        # the crash reports' calls (port/windows/src/win32_crash.c) with
        # them, and a debugger the reports' minidumps; halo.map, the
        # linker's map, names the functions without LLVM's tools
        symbols = ROOT / "dist" / f"chupathingyce-{args.platform}-{args.config}-symbols"
        sdl_arch = "x64" if args.platform == "windows64" else "x86"
        if symbols.exists():
            shutil.rmtree(symbols)
        symbols.mkdir(parents=True)
        # (and the program itself, which llvm-symbolizer reads the PDB
        # through: the download's, so the symbols are whole on their own)
        for pdb in [ROOT / f"build/{args.platform}/halo.pdb", ROOT / f"build/{args.platform}/halo.map",
                    ROOT / f"build/{args.platform}/halo.exe",
                    *sorted((ROOT / "build/windows/third_party").glob(f"SDL3-*/lib/{sdl_arch}/SDL3.pdb"))]:
            shutil.copy2(pdb, symbols)
            print(f"{pdb.relative_to(ROOT)} -> {symbols.relative_to(ROOT)}", flush=True)
        write_build_ids(symbols)
    keep_native_symbols(args.platform, args.config)
    # the fork's licence, the AGPL (OpenCE's, which the whole is under), and
    # ChupathingyCE's GPL, which its parts keep: each asks every copy to
    # carry its text
    shutil.copy2(ROOT / "LICENSE", dist / "LICENSE.txt")
    shutil.copy2(ROOT / "LICENSE.GPL-3.0", dist / "LICENSE.GPL-3.0.txt")
    # the game list's and the self-updater's TLS (port/third_party/mbedtls),
    # in every build (HALO_GAME_BROWSER), whose Apache license asks the same
    shutil.copy2(ROOT / "port/third_party/mbedtls/LICENSE", dist / "mbedtls-LICENSE.txt")
    # DualSense effect packing and SDL's PS5 output format/palette.
    for name in ("TriggerEffectGenerator", "SDL"):
        shutil.copy2(ROOT / f"port/third_party/dualsense/{name}-LICENSE.txt",
                     dist / f"dualsense-{name}-LICENSE.txt")
    # internet play's UPnP (port/third_party/miniupnpc), in every build,
    # whose BSD license asks binaries to carry its notice
    shutil.copy2(ROOT / "port/third_party/miniupnpc/LICENSE", dist / "miniupnpc-LICENSE.txt")
    # the text's fonts (port/assets/fonts), embedded in every build, whose
    # SIL Open Font License asks each copy to carry it
    shutil.copy2(ROOT / "port/assets/fonts/Overpass-OFL.txt", dist / "Overpass-OFL.txt")
    shutil.copy2(ROOT / "port/assets/fonts/CyborgInterfaceGothic-OFL.txt", dist / "CyborgInterfaceGothic-OFL.txt")
    # (Chupathingy Titles, the classic titles' face, which the overlay's
    # screens draw their titles in, and Halo Classic Title's public-domain statement)
    shutil.copy2(ROOT / "port/assets/fonts/ChupathingyTitles-OFL.txt", dist / "ChupathingyTitles-OFL.txt")
    # the overlay's fonts (port/linux/ui/fonts), in every build: Noto Sans's
    # license asks the same; Kenney's Input Prompts are CC0, credited all
    # the same
    shutil.copy2(ROOT / "port/linux/ui/fonts/OFL.txt", dist / "NotoSans-OFL.txt")
    shutil.copy2(ROOT / "port/linux/ui/fonts/KENNEY-CC0.txt", dist / "Kenney-Input-Prompts-CC0.txt")
    # the menus' XML parser (port/third_party/expat), in every build, whose
    # MIT license asks copies to carry its notice
    shutil.copy2(ROOT / "port/third_party/expat/COPYING", dist / "expat-COPYING.txt")
    # the movies' FFmpeg (tools/ffmpeg_build.py), linked in statically unless
    # configured --without-ffmpeg: its LGPL asks copies to carry its text and
    # where its source is (port/notices/FFmpeg-LICENSE.txt, components.json)
    if ffmpeg_built(args.platform):
        shutil.copy2(ROOT / "port/notices/FFmpeg-LICENSE.txt", dist / "FFmpeg-LICENSE.txt")
    if args.platform == "android":
        # the Steam Workshop screen's Steam client (port/android/host/steam_*.c):
        # Zstandard's decoder, whose BSD license asks binaries to carry its
        # notice (the LZMA SDK's decoder is public domain)
        shutil.copy2(ROOT / "port/third_party/zstd/LICENSE", dist / "zstd-LICENSE.txt")
    # voice chat's codec (port/third_party/opus), in every build, whose BSD
    # license asks binaries to carry its notice
    shutil.copy2(ROOT / "port/third_party/opus/COPYING", dist / "opus-COPYING.txt")
    # the decoder of MCC's Halo CE dialogue and music (port/third_party/celt,
    # Halo 2 mode's), whose BSD license asks the same
    shutil.copy2(ROOT / "port/third_party/celt/COPYING", dist / "celt-COPYING.txt")
    # the JSON tokenizer (port/third_party/jsmn) of the server browser's
    # lists and the dedicated server's API, in every build, whose MIT
    # license asks copies to carry its notice
    shutil.copy2(ROOT / "port/third_party/jsmn/LICENSE", dist / "jsmn-LICENSE.txt")
    # voice chat's speaker icons and the Mods menu's warning icons
    # (port/assets/icons/lucide, drawn into the menus' bitmaps), whose ISC
    # license asks copies to carry its notice
    shutil.copy2(ROOT / "port/assets/icons/lucide/LICENSE", dist / "lucide-LICENSE.txt")
    # the Steam content client's LZMA decoder (port/third_party/lzma), public
    # domain: its statement carried as a credit
    shutil.copy2(ROOT / "port/third_party/lzma/LICENSE", dist / "lzma-sdk-LICENSE.txt")
    # the Steam content client's and compressed maps' Zstandard
    # (port/third_party/zstd, BSD) and the Steam link's QR code
    # (port/third_party/qrcodegen, MIT), whose licenses ask binaries to carry
    # their notices
    shutil.copy2(ROOT / "port/third_party/zstd/LICENSE", dist / "zstd-LICENSE.txt")
    shutil.copy2(ROOT / "port/third_party/qrcodegen/LICENSE", dist / "qrcodegen-LICENSE.txt")
    # the Steam link code (port/linux/src/steam_content, the Steam bridge),
    # MIT: its notice carried with the binaries
    shutil.copy2(ROOT / "LICENSES/MIT.txt", dist / "steam-link-MIT.txt")
    # the bgfx renderer of the 64-bit desktop builds (tools/bgfx_build.py):
    # bgfx's, bx's and bimg's BSD licenses ask binaries to carry their
    # notices, as do glslang's and, on macOS, SPIRV-Cross's
    if (ROOT / "build" / target / "bgfx").is_dir():
        bgfx_sources = ROOT / "build/bgfx"
        bgfx_licenses = [("bgfx/LICENSE", "bgfx-LICENSE.txt"), ("bx/LICENSE", "bx-LICENSE.txt"),
                         ("bimg/LICENSE", "bimg-LICENSE.txt"),
                         ("bgfx/3rdparty/glslang/LICENSE.txt", "glslang-LICENSE.txt")]
        if args.platform == "macos":
            bgfx_licenses.append(("bgfx/3rdparty/spirv-cross/LICENSE", "SPIRV-Cross-LICENSE.txt"))
        for source, name in bgfx_licenses:
            shutil.copy2(bgfx_sources / source, dist / name)
    # the talking timer's voice, shipped with every build: CC BY 4.0 asks
    # copies to credit its creator
    shutil.copy2(ROOT / "port/assets/sound/talking_timer/LICENSE", dist / "talking-timer-voice-LICENSE.txt")
    if args.platform == "steamdeck":
        for name in STEAM_DECK_FILES:
            shutil.copy2(ROOT / name, dist / Path(name).name)
            print(f"{name} -> {dist.relative_to(ROOT)}", flush=True)
    # internet play's MQTT brokers, a file beside the game (network.brokers_file;
    # Android's APK has its own copy; the macOS application reads its settings
    # folder in Application Support, never beside the app, so it uses the
    # game's built-in list)
    if args.platform not in ANDROID_BUILDS and args.platform != "macos":
        shutil.copy2(ROOT / "port/assets/network/brokers.txt", dist / "brokers.txt")
        # the Custom Edition maps' torrents, likewise (maps.torrent_index)
        shutil.copy2(ROOT / "port/assets/network/map_torrents.txt", dist / "map_torrents.txt")
        # the master servers that list dedicated servers, for the server
        # browser and the dedicated server (network.masters_file and
        # server.masters_file, docs/dedicated_server.md)
        masters = ROOT / "port/assets/network/masters.txt"
        if masters.exists():
            shutil.copy2(masters, dist / "masters.txt")
    if args.platform in ("linux", "windows", "windows64"):
        # OpenCE's talking timer's clips, packed beside the game
        # (talking_timer_pack.py; not yet by lp64_build.py's 64-bit Linux,
        # FreeBSD and macOS builds)
        shutil.copy2(ROOT / "build" / args.platform / "talking-timer.bin", dist)
    if args.platform in ("linux", "linux64", "windows", "windows64"):
        # OpenCE's dedicated server's examples (halo --server: init.txt's
        # commands and gametype files, docs/dedicated_server.md, "Files");
        # ChupathingyCE's server, the fork's servers' own, has its
        # downloads of its own (server_dist). The gametypes in
        # deploy/gametypes, never gametypes/: that folder is the server
        # owner's (their web page writes it), and an update would put the
        # examples over their files (package_check.py)
        shutil.copy2(ROOT / "deploy/init.txt.example", dist / "init.txt.example")
        if args.platform in ("windows", "windows64"):
            shutil.copytree(ROOT / "deploy/gametypes", dist / "deploy" / "gametypes")
    if args.platform in ("linux", "linux64"):
        # halo --server's script, and the ways to deploy a server
        # (deploy/: systemd, Docker, Pterodactyl, Kubernetes, other panels)
        shutil.copy2(ROOT / "deploy/halo-server", dist / "halo-server")
        shutil.copytree(ROOT / "deploy", dist / "deploy", ignore=shutil.ignore_patterns("*.zip", "__pycache__"))
    # RecompLauncher's file (#2464), at the top of every desktop download,
    # beside the game: the launcher reads it only from a release, so each
    # release carries the repository's copy as it is then
    if args.platform not in ANDROID_BUILDS:
        shutil.copy2(ROOT / RECOMPLAUNCHER_FILE, dist / RECOMPLAUNCHER_FILE)
    return no_player_files(dist)


def no_player_files(dist: Path) -> int:
    """1, with each named, if dist holds a player's own file (config.toml, a
    log, a save: tools/package_check.py), which an update would put over the
    player's (#2029)"""
    found = package_check.check([dist])
    for line in found:
        print(f"error: a player's own file in a release package: {line}", file=sys.stderr)
    return 1 if found else 0


def ffmpeg_built(platform: str) -> bool:
    """whether this build linked the movies' FFmpeg: its libraries are in its
    build folder (build/<platform>/ffmpeg, or ffmpeg-<arch> for each of the
    macOS application's architectures; ChupathingyCE's)"""
    folder = ROOT / "build" / platform
    return any(path.is_file() for pattern in ("ffmpeg/build/libavcodec/libavcodec.a",
                                              "third_party/ffmpeg-*/build/libavcodec/libavcodec.a")
               for path in folder.glob(pattern))


def alpine_build(platform: str, config: str, halo2: bool = False) -> int:
    """the server, built by this script in Alpine's container of its
    architecture with the checkout mounted in it (and its compile cache,
    with CCACHE_DIR in the checkout)"""
    environment = []
    for name in ("CI_COMPILER_LAUNCHER", "CCACHE_DIR", "CCACHE_BASEDIR", "CCACHE_MAXSIZE", "HALO_VERSION",
                 "HALO_RELEASE_BUILD", "HALO_UPDATE_REPOSITORY", "HALO_UPDATE_GAME_REPOSITORY", "HALO_FORK_RELEASE", "GITHUB_RUN_NUMBER"):
        value = os.environ.get(name)
        if not value:
            continue
        # (the checkout is /src in the container)
        if name in ("CCACHE_DIR", "CCACHE_BASEDIR") and Path(value).resolve().is_relative_to(ROOT):
            value = (Path("/src") / Path(value).resolve().relative_to(ROOT)).as_posix()
        environment += ["-e", f"{name}={value}"]
    # (the checkout's commit, which git in the container may not read: the
    # checkout's owner is another user there)
    environment += ["-e", f"HALO_COMMIT={commit()}"]
    script = f"apk add --no-cache -q {' '.join(ALPINE_PACKAGES)} && python3 tools/ci_build.py {platform} {config}{' --halo2' if halo2 else ''}"
    # (--pull=always: the image is one tag for every architecture, and Docker
    # runs one already there as it is, so after an x86 build the x64 one
    # would build in the x86 container)
    run(["docker", "run", "--rm", "--pull=always", "--platform", DOCKER_PLATFORMS[platform], "-v", f"{ROOT}:/src",
         "-w", "/src", *environment, ALPINE_IMAGE, "sh", "-c", script])
    return 0


def write_build_ids(symbols: Path) -> None:
    """build-ids.txt in a build's kept symbols: each program's build ID, the
    one its crash reports send (port/linux/src/crash_report.h), with the
    version and commit, so a report finds its symbols by its build_id
    (tools/symbolize_crash.py checks them against each other)"""
    sys.path.insert(0, str(ROOT / "tools"))
    import symbolize_crash  # noqa: E402

    lines = [f"# {version()} {commit()}"]
    for path in sorted(symbols.iterdir()):
        identity = None
        if path.suffix.lower() in (".exe", ".dll"):
            identity = symbolize_crash.pe_codeview_id(path.read_bytes())
        elif path.suffix.lower() == ".dsym":
            for arch, uuid in sorted(symbolize_crash.macho_uuids(path).items()):
                lines.append(f"{path.name} {arch} {uuid}")
            continue
        elif path.is_file() and path.read_bytes()[:4] == b"\x7fELF":
            identity = symbolize_crash.elf_build_id(path.read_bytes())
        if identity:
            lines.append(f"{path.name} {identity}")
    (symbols / "build-ids.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines), flush=True)


def keep_native_symbols(platform: str, config: str) -> None:
    """dist/chupathingyce-<platform>-<config>-symbols for the builds that are
    not Windows': the Linux programs with their debug information (the
    download carries it too), the Mac application's .dSYM (its program holds
    only a map to the objects, which are gone after the build), and the
    Android app's native libraries as linked, before the build strips the
    app's copies. Kept by the
    release workflow for crash reports; never part of a download."""
    symbols = ROOT / "dist" / f"chupathingyce-{platform}-{config}-symbols"
    if platform in ("linux", "linux64", "freebsd64", "steamdeck"):
        files = [ROOT / f"build/{BUILT_AS.get(platform, platform)}/halo"]
    elif platform == "android64":
        # (as linked, with their debug information: tools/android64_build.py
        # strips the app's copies)
        files = sorted((ROOT / f"build/{platform}/symbols").glob("*/*.so"))
    elif platform in ("android", "android32"):
        files = sorted((ROOT / f"build/{platform}/jniLibs").glob("*/*.so"))
    elif platform == "macos":
        files = []
    else:
        return
    if symbols.exists():
        shutil.rmtree(symbols)
    symbols.mkdir(parents=True)
    for file in files:
        shutil.copy2(file, symbols)
        print(f"{file.relative_to(ROOT)} -> {symbols.relative_to(ROOT)}", flush=True)
    if platform == "macos":
        for program in sorted((ROOT / "build/macos/ChupathingyCE.app/Contents/MacOS").iterdir()):
            if program.is_file():
                # (a failure is a warning: the release does not wait on symbols)
                result = subprocess.run(["dsymutil", str(program), "-o", str(symbols / f"{program.name}.dSYM")])
                if result.returncode != 0:
                    print(f"warning: dsymutil failed for {program.name}", flush=True)
    write_build_ids(symbols)


def strip_debug(program: Path) -> None:
    """removes a program's debug information (its symbols stay, for crash
    reports): llvm-strip, or binutils' strip"""
    tool = shutil.which("llvm-strip") or shutil.which("strip")
    if tool is None:
        raise SystemExit("error: no llvm-strip or strip to remove the release server's debug information")
    before = program.stat().st_size
    run([tool, "--strip-debug", program])
    print(f"{program.relative_to(ROOT)}: {before / 1e6:.1f} MB -> {program.stat().st_size / 1e6:.1f} MB "
          "(debug information removed)", flush=True)


# the Windows servers' platforms, and their downloads' architectures
WINDOWS_SERVERS = {"server-windows": "x86", "server-windows64": "x64"}


def server_dist(platform: str, config: str, outputs: list) -> int:
    """dist/chupathingyce-server-linux-<arch>[-debug]: the server, its
    README and docs, its playlists, its blocked names list, its license and the notices
    its parts' licenses ask for. A Windows one,
    dist/chupathingyce-server-windows-<arch>[-debug], also has start-server.bat
    and its own README.txt (server/windows), the guide (server/docs/windows.md),
    the brokers' list, and the server's README as README-server.md"""
    windows = platform in WINDOWS_SERVERS
    arch = WINDOWS_SERVERS[platform] if windows else platform[len("server-"):]
    name = f"chupathingyce-server-{'windows' if windows else 'linux'}-{arch}"
    dist = ROOT / "dist" / f"{name}{'' if config == 'release' else '-debug'}"
    output = outputs[0]
    if dist.exists():
        shutil.rmtree(dist)
    (dist / "playlists").mkdir(parents=True)
    shutil.copy2(ROOT / output, dist)
    # the full program (debug information and all), apart, for crash reports
    # (Windows': its PDB and the linker's map)
    symbols = ROOT / "dist" / f"{name}-{config}-symbols"
    if symbols.exists():
        shutil.rmtree(symbols)
    symbols.mkdir(parents=True)
    shutil.copy2(ROOT / output, symbols)
    if windows:
        for extra in (".pdb", ".map"):
            shutil.copy2((ROOT / output).with_suffix(extra), symbols)
        # (Windows' line ends, which cmd.exe's labels need)
        for source, copy in (("server/windows/start-server.bat", "start-server.bat"),
                             ("server/windows/README.txt", "README.txt")):
            text = (ROOT / source).read_text(encoding="utf-8").replace("\r\n", "\n")
            (dist / copy).write_bytes(text.replace("\n", "\r\n").encode("utf-8"))
        shutil.copy2(ROOT / "server/README.md", dist / "README-server.md")
        # port (this fork): internet play's brokers and the Windows guide
        shutil.copy2(ROOT / "port/assets/network/brokers.txt", dist / "brokers.txt")
        shutil.copy2(ROOT / "server/docs/windows.md", dist / "WINDOWS.md")
    else:
        if config == "release":
            # a release's download without its debug information (about 20 MB
            # of 33); build/server-<arch>/ keeps the full program, and a debug
            # build ships it
            strip_debug(dist / Path(output).name)
        shutil.copy2(ROOT / "server/README.md", dist / "README.md")
        # (the settings a host changes, in one file to run: as Windows'
        # start-server.bat)
        shutil.copy2(ROOT / "server/linux/start-server.sh", dist / "start-server.sh")
        (dist / "start-server.sh").chmod(0o755)
    for playlist in sorted((ROOT / "server/playlists").glob("*.txt")):
        shutil.copy2(playlist, dist / "playlists")
    # the docs the README links to (the example custom game type a playlist
    # above plays is not a file here: admin/ is the host's, and the server
    # writes it there at its first start, server_admin_first_start)
    (dist / "docs").mkdir()
    for page in sorted((ROOT / "server/docs").glob("*.md")):
        shutil.copy2(page, dist / "docs")
    # (sv_name_filter's list, read from the data folder)
    shutil.copy2(ROOT / "port/linux/host/blocked_names.txt", dist / "blocked_names.txt")
    # port (this fork): the maps' torrent index beside the program, as the
    # game's (maps.torrent_index): the approved map list, without which the
    # server shares no map (map_torrents.h); and internet play's brokers on
    # Linux too (the Windows server's above)
    shutil.copy2(ROOT / "port/assets/network/map_torrents.txt", dist / "map_torrents.txt")
    if not windows:
        shutil.copy2(ROOT / "port/assets/network/brokers.txt", dist / "brokers.txt")
    for source, name in (("LICENSE", "LICENSE.txt"),
                         ("port/third_party/mbedtls/LICENSE", "mbedtls-LICENSE.txt"),
                         ("port/third_party/miniupnpc/LICENSE", "miniupnpc-LICENSE.txt"),
                         ("port/third_party/expat/COPYING", "expat-COPYING.txt"),
                         ("port/assets/fonts/Overpass-OFL.txt", "Overpass-OFL.txt"),
                         ("port/assets/fonts/CyborgInterfaceGothic-OFL.txt", "CyborgInterfaceGothic-OFL.txt"),
                         ("port/assets/fonts/ChupathingyTitles-OFL.txt", "ChupathingyTitles-OFL.txt"),
                         ("port/linux/ui/fonts/OFL.txt", "NotoSans-OFL.txt"),
                         ("port/linux/ui/fonts/KENNEY-CC0.txt", "Kenney-Input-Prompts-CC0.txt")):
        shutil.copy2(ROOT / source, dist / name)
    write_build_ids(symbols)
    print(f"{output} -> {dist.relative_to(ROOT)}", flush=True)
    return no_player_files(dist)


if __name__ == "__main__":
    sys.exit(main())
