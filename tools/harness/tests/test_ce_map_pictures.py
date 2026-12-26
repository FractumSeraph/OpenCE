"""Where the menus' map list finds Halo PC's map pictures in a bitmaps.map (ui_map_list.c): Custom Edition's keeps
them in one resource at the offsets its ui.map gives, Halo PC retail's and MCC's each in its own resource elsewhere
(read at Custom Edition's offsets they were black boxes with a strip of noise, #1817); another file, or a table that
points outside its file, gives none. Crafted tables never give a picture outside the file."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run, structure  # noqa: E402

SOURCE = "port/common/ui/game/ui_map_list.c"
# (ChupathingyCE's: a bitmaps.map's header and table are content_resource_map.h's, its type
# CONTENT_RESOURCE_BITMAPS)
RESOURCE_HEADERS = ["port/linux/game/content_bytes.h", "port/linux/game/content_resource_map.h"]
CONSTANTS = ["CE_BITMAPS_MAXIMUM_RESOURCES", "CE_BITMAPS_MAXIMUM_PATHS_SIZE"]
FUNCTIONS = ["ce_bitmaps_header_valid", "ce_bitmaps_resource", "ce_picture_pixels"]
CASES = ["custom_edition", "halo_pc", "bounds", "headers", "crafted"]
# a fault in the code, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    "any-size-by-path": (("resource != NONE && table->resources.entries[resource].size == size", "resource != NONE"),
                         "ce_picture_pixels", "halo_pc"),
    # (a resource's range: content_resource_map.h's content_resource_holds)
    "range-that-wraps": (("offset - entry->offset <= entry->size - size", "offset + size <= entry->offset + entry->size"),
                         "content_resource_map.h", "bounds"),
    "resource-past-file": (("resource->offset <= table->file_size && resource->size <= table->file_size - resource->offset",
                            "TRUE"), "ce_bitmaps_resource", "bounds"),
    "table-past-file": (("content_resource_header_within(header, file_size)", "TRUE"), "ce_bitmaps_header_valid",
                        "headers"),
    "no-pixels-resource": (("offset >= entry->offset && size <= entry->size", "0 && size <= entry->size"),
                           "content_resource_map.h", "custom_edition"),
}


def generated(fault=None, faulty_function=None):
    source = read(SOURCE)
    text = "".join(f"#define {name} {constant(source, name)}\n" for name in CONSTANTS)
    text += structure(source, "ce_bitmaps_table") + "\n"
    for name in FUNCTIONS:
        code = function(source, name)
        if fault and name == faulty_function:
            code = mutated(code, *fault)
        text += code + "\n"
    headers = tuple((Path(path).name, read(path)) for path in RESOURCE_HEADERS)
    if fault and faulty_function.endswith(".h"):
        headers = tuple((name, mutated(header, *fault) if name == faulty_function else header)
                        for name, header in headers)
    return headers + (("under_test.inc", text),)


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("ce_map_pictures", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("ce_map_pictures", generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f"the code with a fault ({control}) passed '{case}': the test cannot see it"
