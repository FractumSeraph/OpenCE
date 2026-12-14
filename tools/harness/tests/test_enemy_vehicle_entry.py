"""Enemy vehicle entry's network versions (OpenCE 1.0.9's 45)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import constant, read


def test_enemy_vehicle_entry_keeps_older_versions_when_disabled():
    limits = read("port/linux/include/halo_port_limits.h")
    current = constant(limits, "HALO_PORT_NETWORK_VERSION")
    assert current >= 45
    assert constant(limits, "HALO_PORT_NETWORK_VERSION_OLDEST") == 43
    assert constant(limits, "HALO_PORT_NETWORK_VERSION_OLDEST_MCC") == 44


# (port, this fork: enemy vehicle entry is ChupathingyCE's OpenCE
# compatibility wire's, source/networking/opence_wire*.c and units.c's seat
# hook, which tools/test_opence_wire.py checks; OpenCE's network_coop.c
# decision and its harness case, enemy_vehicle_entry.c, are not used)
