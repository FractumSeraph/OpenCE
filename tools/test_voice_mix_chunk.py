"""mix_voice (port/linux/src/dsound_sdl.c) gathers a voice's mono signal for
the HRTF in a buffer of one mix chunk (MIX_CHUNK_FRAMES). The
HRTF's share was zero for a longer mix, but a voice whose rendering was
still fading out was gathered all the same, past the buffer's end.

The source is read: the buffer's size, the one place it is written, and
the condition that place is under."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MIXER = (ROOT / "port/linux/src/dsound_sdl.c").read_text(encoding="utf-8")


def function(source, name):
    match = re.search(r"^(?:static )?[a-zA-Z][^;\n]*\b" + name + r"\((?:[^;{]*?)\)\s*\n\{", source, re.M | re.S)
    assert match, name
    return source[match.start():source.index("\n}\n", match.end()) + 3]


def test_the_mono_signal_is_gathered_only_in_a_mix_the_buffer_holds():
    # (port, this fork: OpenCE's mixer with ChupathingyCE's binaural rendering
    # in it, whose buffer is binaural_mono)
    body = function(MIXER, "mix_voice")
    assert "float binaural_mono[MIX_CHUNK_FRAMES];" in body
    # (written in one place, a frame at a time, only when binaural)
    writes = re.findall(r"^(\t+)(.*binaural_mono\[[^\]]*\]\s*=.*)$", body, re.M)
    assert len(writes) == 1 and "binaural_mono[frame] =" in writes[0][1]
    before = body[:body.index(writes[0][1])].rstrip().splitlines()[-1].strip()
    assert before == "if (binaural_on)"
    # (a longer mix is played a chunk at a time, before anything is mixed)
    split = body.index("if (frames > MIX_CHUNK_FRAMES)")
    assert split < body.index(writes[0][1])
    assert "mix_voice(stream, " in body[split:split + 600] and "return;" in body[split:split + 600]
