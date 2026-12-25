"""Asset-free regression tests: the engine's real code compiled against a fake world (README.md)."""

import functools
import os
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
HARNESS = Path(__file__).resolve().parent


def read(relative):
    """A source file of the repository, as the compiler reads it."""
    return (ROOT / relative).read_text(encoding="latin-1")


def _defined_only(line, defined, names):
    """An #if of nothing but defined() of names (with !, && and ||): whether it is taken; None for any other #if."""
    expression = re.sub(r"/\*.*?\*/|//.*", "", line.split("if", 1)[1]).strip()
    tested = re.findall(r"defined\s*\(?\s*(\w+)", expression)
    if not tested or any(name not in names for name in tested):
        return None
    words = re.sub(r"defined\s*\(\s*(\w+)\s*\)|defined\s+(\w+)",
                   lambda match: " True " if (match.group(1) or match.group(2)) in defined else " False ", expression)
    if not re.fullmatch(r"(\s|True|False|\(|\)|!|&&|\|\|)*", words):
        return None
    return eval(words.replace("&&", " and ").replace("||", " or ").replace("!", " not "))


def configured(source, defined=(), names=("HALO_64BIT",)):
    """The source as a build compiles it with the macros in defined and without the rest of names: their #ifdef,
    #ifndef and #if of only defined() resolved (the harness builds the 32-bit game, without HALO_64BIT), every other
    conditional kept."""
    lines, stack = [], []  # each open conditional: None if kept, else whether its branch is taken
    for line in source.splitlines(keepends=True):
        directive = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b\s*(\w*)", line)
        kind, name = directive.groups() if directive else (None, None)
        if kind in ("ifdef", "ifndef") and name in names:
            stack.append((name in defined) == (kind == "ifdef"))
            continue
        taken = _defined_only(line, defined, names) if kind == "if" else None
        if taken is not None:
            stack.append(taken)
            continue
        if kind in ("else", "elif", "endif") and stack and stack[-1] is not None:
            if kind == "elif":
                raise LookupError(f"#elif of {names} not resolved: {line.strip()}")
            if kind == "else":
                stack[-1] = not stack[-1]
            else:
                stack.pop()
            continue
        if kind in ("ifdef", "ifndef", "if"):
            stack.append(None)
        elif kind == "endif":
            stack.pop()
        if all(taken is not False for taken in stack):
            lines.append(line)
    return "".join(lines)


def function(source, name):
    """A function's definition (static, inline or not), taken by matching braces; LookupError if not found."""
    # (port, this fork: or with its name in brackets, which keeps a macro of
    # the name from it: static byte *(distributed_put)(...))
    match = re.search(r"^(?:static |__inline )?[\w *]+?(?:\b" + re.escape(name) + r"|\(" + re.escape(name) + r"\))"
                      r"\(\s*[^;{]*\)\s*\{", source, re.M)
    if not match:
        raise LookupError(f"function not found in the sources: {name}")
    end = source.index("{", match.start()) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


def inline(source, name):
    """An __inline header function, as a static one."""
    return function(source, name).replace("__inline", "static", 1)


def macro(source, name):
    """A #define's whole definition, its continued lines included (as a function-like macro the code calls)."""
    match = re.search(r"^[ \t]*#[ \t]*define[ \t]+" + re.escape(name) + r"\b", source, re.M)
    if not match:
        raise LookupError(f"macro not found in the sources: {name}")
    lines = []
    for line in source[match.start():].splitlines():
        lines.append(line)
        if not line.rstrip().endswith("\\"):
            break
    return "\n".join(lines) + "\n"


def enum_with(source, member):
    """The whole enum that declares a member."""
    at = source.index(member)
    start = source.rindex("enum", 0, at)
    return source[start:source.index("};", at) + 2]


def structure(source, name):
    """An actual named structure's definition, including nested unions/structures."""
    match = re.search(r"^struct\s+" + re.escape(name) + r"\s*\{", source, re.M)
    if not match:
        raise LookupError(f"structure not found in the sources: {name}")
    end = source.index("{", match.start()) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():source.index(";", end) + 1]


def constant(source, name):
    """An enum constant's or #define's integer value, following a name it is set to (as the port's capacities are)."""
    match = re.search(r"\b" + re.escape(name) + r"\s*=\s*(\w+)", source) or \
        re.search(r"#define\s+" + re.escape(name) + r"\s+(\w+)", source)
    if not match:
        raise LookupError(f"constant not found in the sources: {name}")
    value = match.group(1)
    if re.fullmatch(r"0x[0-9A-Fa-f]+|\d+", value):
        return int(value, 0)
    return constant(source + read("port/linux/include/halo_port_capacity.h"), value)


def port_limits():
    """halo_port_limits.h as the desktop builds read it, which the harness tests: without a console's limits
    (HALO_CONSOLE_PLAYERS, HALO_CONSOLE_LIMITS), whose numbers come first in the file, where constant() would find
    them."""
    return configured(read("port/linux/include/halo_port_limits.h"),
                      names=("HALO_CONSOLE_PLAYERS", "HALO_CONSOLE_LIMITS"))


def mutated(text, before, after):
    """The code with one deliberate fault (a negative control); LookupError once the code no longer has it."""
    if text.count(before) != 1:
        raise LookupError(f"negative control no longer applies (found {text.count(before)} times): {before!r}")
    return text.replace(before, after, 1)


_directory = tempfile.TemporaryDirectory(prefix="halo-harness-")


CHECK_FAILED = 1  # a case's exit status when a CHECK fails (harness.h)


@functools.lru_cache(maxsize=None)
def build(test, generated, sources=()):
    """tests/<test>.c compiled with the generated includes ((name, text), ...) for the game's 32-bit ABI."""
    work = Path(_directory.name) / f"{test}-{abs(hash((generated, sources))):x}"
    work.mkdir(parents=True, exist_ok=True)
    for name, text in generated:
        (work / name).write_text(text, encoding="utf-8")
    # Windows asks to elevate a program whose name contains "update", "setup" or "install".
    executable = work / ("case.exe" if os.name == "nt" else "case")
    # (SSE2 floating point, as the Windows build's: x87's wider registers can
    # keep one of two equal computations at more precision than the other,
    # which an exact comparison sees, as clang 22 on Ubuntu did in
    # test_elevator_prediction)
    command = [os.environ.get("CC", "clang"), "-m32", "-msse2", "-mfpmath=sse", "-std=gnu99", "-O2", "-Wall", "-Werror", "-Wno-unused-function",
               "-Wno-unused-variable", "-I", str(HARNESS / "include"), "-I", str(ROOT / "source" / "cseries"),
               # (the Halo 2 and 3 modes' hooks in the functions read: nothing here, as in every build without the modes)
               "-include", str(ROOT / "port/linux/include/halo2_hooks.h"),
               # (the units ChupathingyCE keeps in port/common, copied into the work folder: their "../../../linux/..." headers)
               "-I", str(ROOT / "port/common/content/game"), "-I", str(ROOT / "port/common/input/host"),
               "-I", str(work), str(HARNESS / "tests" / f"{test}.c"), *(str(work / source) for source in sources),
               "-o", str(executable)]
    # MSVC's runtime includes maths; there is no separate m.lib on Windows.
    if os.name == "nt":
        command.extend(["-D_CRT_SECURE_NO_WARNINGS", "-D_CRT_NONSTDC_NO_WARNINGS",
                        "-I", str(ROOT / "port/windows/include/posix")])
    else:
        command.append("-lm")
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(f"{test}.c does not compile:\n{result.stderr}")
    return executable


def build_with_mutex(test, generated):
    """Use the platform's real mutex while running the fixture without game startup."""
    if os.name != "nt":
        return build(test, generated)
    threads = read("port/windows/src/win32_posix.c")
    names = ("mutex_section", "pthread_mutex_lock", "pthread_mutex_unlock")
    code = '#include <windows.h>\n#include <pthread.h>\n' + "\n".join(function(threads, name) for name in names)
    return build(test, generated + (("mutex.c", code),), ("mutex.c",))


def run(executable, case, cwd=None):
    """Run one case: (exit status, output)."""
    result = subprocess.run([str(executable), case], cwd=cwd, capture_output=True, text=True, errors="replace", timeout=60)
    return result.returncode, (result.stdout + result.stderr).strip()
