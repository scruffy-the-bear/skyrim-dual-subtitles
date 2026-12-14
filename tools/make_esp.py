"""Generate DualSubs.esp: an ESL-flagged plugin with one quest that hosts the MCM.

Quest layout copied from vanilla quests with a scripted Player alias:
  VMAD  -> DualSubs_MCM on the quest, SKI_PlayerLoadGameAlias on the Player alias
           (SkyUI uses that alias to re-register the menu after every save load)
  DNAM  -> Start Game Enabled
  ALST/ALID/ALFR -> alias 0 "PlayerAlias" forced to PlayerRef (Skyrim.esm 0x14)

Usage: py make_esp.py <out.esp>
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import esp  # noqa: E402

QUEST_ID = 0x01000800   # first light-plugin object ID; high byte = master count (1)
PLAYER_REF = 0x00000014


def script(name, props=b"", nprops=0):
    return esp.wstring(name) + struct.pack("<BH", 0, nprops) + props


def vmad():
    out = struct.pack("<hhH", 5, 2, 1) + script("DualSubs_MCM")
    out += struct.pack("<BH", 2, 0) + esp.wstring("")          # no quest fragments
    out += struct.pack("<H", 1)                                  # one alias
    out += struct.pack("<HhI", 0, 0, QUEST_ID)                   # alias 0 of this quest
    out += struct.pack("<hhH", 5, 2, 1) + script("SKI_PlayerLoadGameAlias")
    return out


def quest():
    p = b""
    p += esp.sub("EDID", "DualSubs_MCMQuest")
    p += esp.sub("VMAD", vmad())
    p += esp.sub("DNAM", struct.pack("<HBBII", 0x0011, 0, 0, 0, 0))   # Start Game Enabled + Starts Enabled (as vanilla BardSongs)
    p += esp.sub("NEXT", b"")
    p += esp.sub("ANAM", struct.pack("<I", 1))
    p += esp.sub("ALST", struct.pack("<I", 0))
    p += esp.sub("ALID", "PlayerAlias")
    p += esp.sub("FNAM", struct.pack("<I", 0))
    p += esp.sub("ALFR", struct.pack("<I", PLAYER_REF))
    p += esp.sub("VTCK", struct.pack("<I", 0))
    p += esp.sub("ALED", b"")
    return esp.record("QUST", QUEST_ID, p)


def header(num_records):
    p = esp.sub("HEDR", struct.pack("<fII", 1.71, num_records, 0x801))
    p += esp.sub("CNAM", "DualSubs")
    p += esp.sub("SNAM", "Dual Language Subtitles: MCM menu. Requires SKSE, Address Library and SkyUI.")
    p += esp.sub("MAST", "Skyrim.esm")
    p += esp.sub("DATA", struct.pack("<Q", 0))
    return esp.record("TES4", 0, p, flags=0x200)  # ESL-flagged .esp


def build(path):
    body = esp.group("QUST", quest())
    with open(path, "wb") as f:
        f.write(header(1) + body)


if __name__ == "__main__":
    build(sys.argv[1])
    print("wrote", sys.argv[1], os.path.getsize(sys.argv[1]), "bytes")
