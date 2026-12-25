"""Halo 2's and Halo 3's files from the site: port/linux/src/title_download.c
run (port/linux/tests/title_download_test.c) on a folder standing in for the
site, whose list is services/selfhost/server/site-files.mjs's own where there
is a node. Nothing offered by default; a set downloaded whole and put in
place at once; gone on with after a stop or a lost connection; a player's
files never written over; bad lists and damaged files refused.

SPDX-License-Identifier: GPL-3.0-or-later
"""
import hashlib
import os
import random
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "port" / "linux" / "src"
SOURCES = [SRC / "title_download.c", SRC / "posix_files.c", ROOT / "port" / "common" / "content" / "game" / "content_sha256.c",
           ROOT / "port" / "linux" / "tests" / "title_download_test.c"]
HEADER = "# Halo 2 and Halo 3 files 1"
FILES = {"shared.map": 9_000_001, "coagulation.map": 5_000_000, "textures.dat": 70_000, "info/en/names.txt": 12}


@pytest.fixture(scope="module")
def tool(tmp_path_factory):
    if sys.platform == "win32":
        pytest.skip("built against the POSIX file layer")
    cc = next((path for path in map(shutil.which, ("clang", "cc", "gcc")) if path), None)
    if not cc:
        pytest.skip("no C compiler")
    folder = tmp_path_factory.mktemp("title_download")
    # (halo2_files.c's names of the sets alone: its search needs the game's)
    names = folder / "names.c"
    text = (SRC / "halo2_files.c").read_text(encoding="utf-8")
    names.write_text(f'#include <stdio.h>\n#include <strings.h>\n#include "{SRC / "halo2_files.h"}"\n'
                     + text[text.index("static const struct\n"):text.index("#ifdef HALO_HALO2")], encoding="utf-8")
    binary = folder / "title_download_test"
    flags = ["-std=gnu11", "-Wall", "-Wextra", "-Werror", "-O1", "-g", "-D_GNU_SOURCE", "-DHALO_HALO2",
             "-DTITLE_DOWNLOAD_STANDALONE", "-pthread"]
    build = subprocess.run([cc, *flags, "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                            *map(str, SOURCES), str(names), "-o", str(binary)], capture_output=True, text=True)
    if build.returncode != 0:
        build = subprocess.run([cc, *flags, *map(str, SOURCES), str(names), "-o", str(binary)],
                               capture_output=True, text=True)
    assert build.returncode == 0, build.stdout + build.stderr
    return binary


def digest(data):
    return hashlib.sha256(data).hexdigest()


class Site:
    """assets/title_files with one set, and its list"""

    def __init__(self, folder, name="halo2_mcc", files=FILES):
        self.folder = folder / "site"
        self.name = name
        self.files = {file: random.Random(file).randbytes(size) for file, size in files.items()}
        self.set = self.folder / "title_files" / name
        for file, data in self.files.items():
            (self.set / file).parent.mkdir(parents=True, exist_ok=True)
            (self.set / file).write_bytes(data)
        self.list([f"{name}/{file}\t{len(data)}\t{digest(data)}" for file, data in sorted(self.files.items())])

    def list(self, lines, header=HEADER):
        (self.folder / "title_files" / "files.txt").write_text("\n".join([header, *lines]) + "\n", encoding="utf-8")


def run(tool, site, root, game=2, files="mcc", kit=None, **environment):
    root.mkdir(exist_ok=True)
    result = subprocess.run([str(tool), str(site.folder), str(root), str(game), files, *([str(kit)] if kit else [])], capture_output=True, text=True,
                            timeout=60, env={**os.environ, **{key: str(value) for key, value in environment.items()}})
    assert result.returncode == 0, result.stdout + result.stderr
    assert "began twice" not in result.stdout
    return result.stdout


def check_whole(root, site, folder="maps_halo2_mcc"):
    here = {path.relative_to(root / folder).as_posix(): path.read_bytes()
            for path in (root / folder).rglob("*") if path.is_file()}
    assert here == site.files
    assert not (root / (folder + ".download")).exists()


def test_downloads_a_set_whole(tool, tmp_path):
    site = Site(tmp_path)
    out = run(tool, site, tmp_path / "root")
    size = sum(map(len, site.files.values()))
    assert f"offered 2 mcc {size}\n" in out and "offered 2 other 0\n" in out and "offered 3 mcc 0\n" in out
    assert f"done {size} of {size}\n" in out and f"bytes {size} finished 1 0\n" in out
    check_whole(tmp_path / "root", site)


def test_halo3_set_goes_in_its_own_folder(tool, tmp_path):
    site = Site(tmp_path, "halo3_xbox360", {"shared.map": 100, "guardian.map": 200, "info/a.mapinfo": 5})
    assert "done 305 of 305" in run(tool, site, tmp_path / "root", 3, "xbox360")
    check_whole(tmp_path / "root", site, "maps_halo3_xbox360")


def add_kit(site, data=None):
    """Halo's bloodgulch.map beside the site's set"""
    data = data or random.Random("kit").randbytes(3_000_000)
    folder = site.folder / "title_files"
    (folder / "halo1_kit").mkdir()
    (folder / "halo1_kit" / "bloodgulch.map").write_bytes(data)
    with (folder / "files.txt").open("a", encoding="utf-8") as listed:
        listed.write(f"halo1_kit/bloodgulch.map\t{len(data)}\t{digest(data)}\n")
    return data


ODST = {"shared.map": 4000, "h100.map": 9000, "fonts/font_package_icon.bin": 6, "info/h100.mapinfo": 5}


def test_odst_goes_in_its_own_folder_and_brings_halos_map(tool, tmp_path):
    site, root = Site(tmp_path, "halo3odst", ODST), tmp_path / "root"
    kit = add_kit(site)
    maps = root / "assets_halo" / "maps"
    total = sum(ODST.values()) + len(kit)
    out = run(tool, site, root, 6, kit=maps)
    assert f"offered odst {sum(ODST.values())}\n" in out and f"offered kit {len(kit)}\n" in out
    assert f"done {total} of {total}\n" in out and "finished 1 0" in out
    check_whole(root, site, "maps_halo3odst")
    assert [path.name for path in maps.iterdir()] == ["bloodgulch.map"]
    assert (maps / "bloodgulch.map").read_bytes() == kit


def test_halos_map_alone_and_not_when_it_is_not_wanted(tool, tmp_path):
    site, root = Site(tmp_path, "halo3odst", ODST), tmp_path / "root"
    kit = add_kit(site)
    assert "refused: bloodgulch.map is here already." in run(tool, site, root, 1, "kit")
    assert f"done {len(kit)} of {len(kit)}" in run(tool, site, root, 1, "kit", kit=root / "maps")
    assert (root / "maps" / "bloodgulch.map").read_bytes() == kit and not (root / "maps_halo3odst").exists()
    # (a set without it: the player has one)
    other = tmp_path / "other"
    assert "done " in run(tool, site, other, 6)
    assert [path.name for path in other.iterdir()] == ["maps_halo3odst"]


def test_a_players_own_bloodgulch_stays(tool, tmp_path):
    site, root = Site(tmp_path, "halo3odst", ODST), tmp_path / "root"
    kit = add_kit(site)
    (root / "maps").mkdir(parents=True)
    (root / "maps" / "bloodgulch.map").write_bytes(b"theirs")
    assert "failed " in run(tool, site, root, 6, kit=root / "maps")
    assert (root / "maps" / "bloodgulch.map").read_bytes() == b"theirs" and not (root / "maps_halo3odst").exists()
    # (the right one: not fetched again)
    (root / "maps" / "bloodgulch.map").write_bytes(kit)
    assert f"bytes {sum(ODST.values())} " in run(tool, site, root, 6, kit=root / "maps")


def test_a_site_without_halos_map_still_gives_the_set(tool, tmp_path):
    site, root = Site(tmp_path, "halo3odst", ODST), tmp_path / "root"
    assert "offered kit 0\n" in run(tool, site, root, 6, kit=root / "maps")
    check_whole(root, site, "maps_halo3odst")


def test_a_damaged_bloodgulch_is_refused(tool, tmp_path):
    site, root = Site(tmp_path, "halo3odst", ODST), tmp_path / "root"
    add_kit(site)
    assert "did not arrive whole" in run(tool, site, root, 6, kit=root / "maps", TEST_CORRUPT="bloodgulch")
    assert not list((root / "maps").iterdir())


def test_no_list_offers_nothing(tool, tmp_path):
    site = Site(tmp_path)
    for status in (404, 500):
        out = run(tool, site, tmp_path / "root", TEST_LIST_STATUS=status)
        assert "offered 2 mcc 0\n" in out and "refused: The site doesn't have these files." in out
    assert not list((tmp_path / "root").iterdir())


def test_goes_on_after_a_stop(tool, tmp_path):
    site, root = Site(tmp_path), tmp_path / "root"
    out = run(tool, site, root, TEST_STOP_AT=3)
    assert "stopped " in out and "finished 0 0" in out
    # (nothing the modes would take for a set until it is whole)
    assert not (root / "maps_halo2_mcc").exists()
    size = sum(map(len, site.files.values()))
    first = int(out.split("bytes ")[1].split()[0])
    second = run(tool, site, root)
    assert f"done {size} of {size}" in second
    assert first > 0 and int(second.split("bytes ")[1].split()[0]) == size - first
    check_whole(root, site)


def test_a_lost_connection_is_tried_again(tool, tmp_path):
    site = Site(tmp_path)
    assert "done " in run(tool, site, tmp_path / "root", TEST_FAIL_AT=2)
    check_whole(tmp_path / "root", site)


def test_no_connection_fails_and_keeps_what_is_here(tool, tmp_path):
    site, root = Site(tmp_path), tmp_path / "root"
    out = run(tool, site, root, TEST_FAIL_FROM=3)
    assert "failed " in out and "The connection to the site was lost" in out
    assert not (root / "maps_halo2_mcc").exists() and (root / "maps_halo2_mcc.download").is_dir()
    assert "done " in run(tool, site, root)
    check_whole(root, site)


def test_a_damaged_file_is_refused(tool, tmp_path):
    site, root = Site(tmp_path), tmp_path / "root"
    out = run(tool, site, root, TEST_CORRUPT="shared.map")
    assert "failed " in out and "shared.map did not arrive whole" in out
    assert not (root / "maps_halo2_mcc").exists()
    assert "done " in run(tool, site, root)
    check_whole(root, site)


def test_a_site_without_ranges(tool, tmp_path):
    small = Site(tmp_path, files={"shared.map": 1000, "a.map": 2000})
    assert "done 3000 of 3000" in run(tool, small, tmp_path / "root", TEST_WHOLE=1)
    large = Site(tmp_path / "large", files={"shared.map": 9_000_000})
    assert "failed " in run(tool, large, tmp_path / "other", TEST_WHOLE=1)


def test_a_new_list_checks_what_is_here_again(tool, tmp_path):
    site, root = Site(tmp_path), tmp_path / "root"
    assert "stopped " in run(tool, site, root, TEST_STOP_AT=5)
    whole = [file for file in site.files if (root / "maps_halo2_mcc.download" / file).is_file()]
    assert whole
    # (another version of the same size)
    site.files[whole[0]] = bytes(byte ^ 1 for byte in site.files[whole[0]])
    (site.set / whole[0]).write_bytes(site.files[whole[0]])
    site.list([f"{site.name}/{file}\t{len(data)}\t{digest(data)}" for file, data in sorted(site.files.items())])
    assert "done " in run(tool, site, root)
    check_whole(root, site)


def test_a_players_folder_is_left_alone(tool, tmp_path):
    site, root = Site(tmp_path), tmp_path / "root"
    (root / "maps_halo2_mcc").mkdir(parents=True)
    # (an empty one is taken: MAKE THE FOLDERS, or the player's own start)
    assert "done " in run(tool, site, root)
    check_whole(root, site)
    mine = tmp_path / "mine"
    (mine / "maps_halo2_mcc").mkdir(parents=True)
    (mine / "maps_halo2_mcc" / "my.map").write_bytes(b"mine")
    out = run(tool, site, mine)
    assert "failed " in out and "maps_halo2_mcc already has files" in out and "pieces 0 " in out
    assert [path.name for path in mine.rglob("*") if path.is_file()] == ["my.map"]


GOOD = "\t5\t" + "0" * 64
BAD = {
    "outside": "halo2_mcc/../a.map" + GOOD, "root": "halo2_mcc//etc/a" + GOOD, "hidden": "halo2_mcc/.a" + GOOD,
    "backslash": "halo2_mcc/a\\b.map" + GOOD, "drive": "halo2_mcc/c:a.map" + GOOD, "device": "halo2_mcc/con.map" + GOOD,
    "port": "halo2_mcc/x/COM1" + GOOD, "dot": "halo2_mcc/a." + GOOD, "deep": "halo2_mcc/a/b/c/d.map" + GOOD,
    "long": "halo2_mcc/" + "a" * 64 + GOOD, "empty": "halo2_mcc/" + GOOD, "twice": "halo2_mcc/SHARED.map" + GOOD,
    "no hash": "halo2_mcc/a.map\t5", "short hash": "halo2_mcc/a.map\t5\t" + "0" * 63,
    "long hash": "halo2_mcc/a.map\t5\t" + "0" * 65, "no size": "halo2_mcc/a.map\t\t" + "0" * 64,
    "zero": "halo2_mcc/a.map\t0\t" + "0" * 64, "minus": "halo2_mcc/a.map\t-5\t" + "0" * 64,
    "huge": "halo2_mcc/a.map\t99999999999999999999\t" + "0" * 64,
}


@pytest.mark.parametrize("line", BAD.values(), ids=BAD.keys())
def test_a_bad_line_refuses_its_set(tool, tmp_path, line):
    site = Site(tmp_path, files={"shared.map": 100})
    good = f"halo2_mcc/shared.map\t100\t{digest(site.files['shared.map'])}"
    # (the other sets' lines, and ones of sets to come, are no reason to)
    other = "halo3_mcc/shared.map" + GOOD
    site.list([good, line, other, "halo4_mcc/../x" + GOOD])
    out = run(tool, site, tmp_path / "root")
    assert "offered 2 mcc 0\n" in out and "offered 3 mcc 5\n" in out and "refused: " in out


def test_other_lists_are_none(tool, tmp_path):
    site = Site(tmp_path, files={"shared.map": 100})
    line = f"halo2_mcc/shared.map\t100\t{digest(site.files['shared.map'])}"
    site.list([line], header="<!DOCTYPE html>")
    assert "offered 2 mcc 0\n" in run(tool, site, tmp_path / "root")
    site.list([line.replace("shared.map", "a.map")])
    assert "offered 2 mcc 0\n" in run(tool, site, tmp_path / "root")


# ---------- the site's end

def node(script, *arguments):
    program = shutil.which("node")
    if not program:
        pytest.skip("no node")
    module = (ROOT / "services" / "selfhost" / "server" / "site-files.mjs").as_uri()
    result = subprocess.run([program, "--input-type=module", "-e",
                             f'import * as site from "{module}"; const args = process.argv.slice(1); {script}',
                             *map(str, arguments)], capture_output=True, text=True, timeout=60)
    assert result.returncode == 0, result.stderr
    return result.stdout


LIST = ("process.stdout.write(site.titleFileList(args[0], site.titleFileSets(JSON.parse(args[1])), args[2], "
        "(scope, text) => console.error(text)))")


def test_the_site_lists_only_what_its_config_names(tmp_path):
    site = Site(tmp_path)
    folder = site.folder / "title_files"
    for config in ("{}", '{"titleFiles":{}}', '{"titleFiles":{"sets":[]}}',
                   '{"titleFiles":{"sets":["halo3_mcc","maps"]}}'):
        assert node(LIST, folder, config, tmp_path / "hashes.json") == ""
    chosen = '{"titleFiles":{"sets":["halo2_mcc"]}}'
    text = node(LIST, folder, chosen, tmp_path / "hashes.json")
    assert text == (folder / "files.txt").read_text(encoding="utf-8").replace("\r\n", "\n")
    # (from the hashes kept, and again for a file that changed)
    assert node(LIST, folder, chosen, tmp_path / "hashes.json") == text
    (site.set / "shared.map").write_bytes(b"new")
    assert digest(b"new") in node(LIST, folder, chosen, tmp_path / "hashes.json")
    (site.set / "read me.txt").write_bytes(b"a name the games refuse")
    assert node(LIST, folder, chosen, tmp_path / "hashes.json") == ""
