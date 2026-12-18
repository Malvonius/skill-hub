"""Pixel art for Götterfall (dark fantasy).

Run: python3 tools/make_art.py  -> writes PNGs into art/.
Sprites are drawn as char maps, then rendered at 2x detail: Scale2x edges, light from the
top left (rim light, core shadow), material dither. The game draws them at half size
(ART_SCALE), so world sizes stay as they were and the extra pixels become detail.
"""
from pathlib import Path
import colorsys
import re
import random

from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "art"

PAL = {
    ".": None,
    "k": (20, 16, 24), "d": (58, 58, 74), "s": (110, 112, 132), "l": (170, 174, 190),
    "c": (120, 28, 36), "C": (72, 16, 24), "f": (196, 150, 120), "g": (210, 168, 64),
    "w": (226, 226, 236), "e": (120, 255, 170), "z": (92, 112, 82), "Z": (56, 70, 52),
    "r": (74, 62, 52), "b": (206, 196, 172), "o": (66, 66, 78), "O": (42, 42, 52),
    "y": (255, 70, 40), "p": (110, 190, 255), "P": (225, 245, 255), "t": (84, 96, 104),
    "T": (52, 60, 68), "h": (112, 72, 42),
    "v": (128, 72, 176), "V": (70, 38, 104), "u": (64, 84, 150), "n": (232, 222, 210),
    "a": (190, 90, 40), "m": (150, 255, 255),
}

SPRITES = {
    "sigrun": [  # valkyrie with spear, facing right
        ".....kkkk.......",
        "....kllllk.w....",
        "...kslllslkww...",
        "...kssssskw.....",
        "...kfkfffk......",
        "....kffffk......",
        "...kcsssskk.....",
        "..kccslllsk.ll..",
        "..kccsssssklll..",
        "..kcckdddkk.ll..",
        "..kCcksssk..h...",
        "..kCckssskh.....",
        "..kCCkdkdkh.....",
        "...kkkd.dk......",
        "....kss.ssk.....",
        "....kkk.kkk.....",
    ],
    "draugr": [
        "................",
        ".....kkkk.......",
        "....kzzzzk......",
        "....kzezek......",
        "....kzzzzk......",
        ".....kZZk.......",
        "...kkrrrrkk.....",
        "..kzkrrrrkzk....",
        "..kzkrrrrk.zk...",
        "..kz.krrrk..k...",
        ".....krkrk......",
        ".....krkrk......",
        "....kzk.kzk.....",
        "....kkk.kkk.....",
        "................",
        "................",
    ],
    "grabwolf": [
        "................",
        "................",
        "................",
        ".kk.............",
        "kook.......kkk..",
        "kooOkkkkkkkoook.",
        ".kyoooooooooOok.",
        "..koooooooooook.",
        "...kOooooooOOk..",
        "...kOkkkkkkOk...",
        "...ko.....kok...",
        "..kk......kk....",
        "................",
        "................",
        "................",
        "................",
    ],
    "troll": [  # drawn at 12x12, scaled x2
        "...kkkkkk...",
        "..kttttttk..",
        ".kttyttyttk.",
        ".kttttttttk.",
        "kTkttbbttkTk",
        "kTTkttttkTTk",
        "kTttTTTTttTk",
        ".kttTTTTttk.",
        "..ktttttttk.",
        "..kTTk.kTTk.",
        "..kttk.kttk.",
        "..kkkk.kkkk.",
    ],
    "soul": [
        "..PP..",
        ".PppP.",
        "PppppP",
        "PppppP",
        ".PppP.",
        "..PP..",
    ],
    "spear": [
        "..........kk..",
        "hhhhhhhhhhllPP",
        "..........kk..",
    ],
    "axe": [
        "...kkk...",
        "..klllk..",
        ".klllllk.",
        ".kllhllk.",
        "..kkhkk..",
        "....h....",
        "....h....",
        "....h....",
        "....k....",
    ],
    "skull": [
        ".kbbbbk.",
        "kbbbbbbk",
        "kbebbebk",
        "kbbbbbbk",
        ".kbkbkb.",
        "..kbbk..",
    ],
    "ulf": [  # berserker, wolf pelt, red beard
        "....kkkkk.......",
        "...kdddddk......",
        "..kdsdddsdk.....",
        "...kfkffkk......",
        "...kfffffk......",
        "...kaaaaak......",
        "..kkaaaakkk.kk..",
        ".kddrrrrrddkllk.",
        ".kfkrrrrrkfkhlk.",
        ".kfkrrrrrkfkhk..",
        "..kkhhhhhkk.h...",
        "...krrkrrk..h...",
        "...krrkrrk......",
        "...kddkddk......",
        "..kkkk.kkkk.....",
        "................",
    ],
    "kassia": [  # seer of Delphi, hooded robe, rune light
        "......kkkk......",
        ".....kVVVVk.....",
        "....kVvvvvVk....",
        "....kVkffkVk....",
        "....kVfffkVk.mm.",
        ".....kVffVk.kmmk",
        "....kVvvvvVkkuk.",
        "...kVvvvvvvVku..",
        "...kVvgvvgvVk...",
        "...kVvvvvvvVk...",
        "...kVvvvvvvVk...",
        "...kVvvvvvvVk...",
        "..kVvvvvvvvvVk..",
        "..kVVvvvvvvVVk..",
        "...kkkkkkkkkk...",
        "................",
    ],
    "nikos": [  # ferryman's son, grey cloak, coin
        "................",
        ".....kkkkk......",
        "....kssssskk....",
        "...ksskkkssk....",
        "...ksk.ffkk.....",
        "...kskffffk.....",
        "...ksskffk......",
        "..ksssssssk.kk..",
        "..kssdsssdsk.gk.",
        "..ksfdsssdfk.gk.",
        "..ksksssssk.kk..",
        "...kssssssk.....",
        "...ksssssssk....",
        "...kdddddddk....",
        "....kk...kk.....",
        "................",
    ],
    "coin": [
        ".kggk.",
        "kgwggk",
        "kgggak",
        "kggaak",
        ".kaak.",
    ],
    "raven": [
        "...kk...",
        "..kOOk.k",
        "kkOOOOkk",
        ".kOOOyk.",
        "..kOOk..",
        "...kk...",
    ],
    "hammer": [
        "kkkkkkk",
        "klllllk",
        "klPllsk",
        "kkkhkkk",
        "...h...",
        "...h...",
        "...k...",
    ],
    "helbolt": [
        ".kVk.",
        "kvmvk",
        "Vmmmv",
        "kvmvk",
        ".kVk.",
    ],
    "runestone": [
        "...kkkk...",
        "..kttttk..",
        ".ktTttTtk.",
        ".ktpttttk.",
        ".kttpTttk.",
        ".ktTtpttk.",
        ".kttttptk.",
        ".ktTttttk.",
        "kkttTtttkk",
        "kkkkkkkkkk",
    ],
    "chest": [  # cursed chest
        "..kkkkkkkkkk..",
        ".khhhhhhhhhhk.",
        "khrrrrrrrrrrhk",
        "khrrrrrrrrrrhk",
        "kkkkkkggkkkkkk",
        "khrrrkgmgkrrhk",
        "khrrrrkggkrrhk",
        "khrrrrrkkrrrhk",
        "khVrrrrrrrrVhk",
        "kkkkkkkkkkkkkk",
    ],
    "shrine": [  # sacrifice shrine with blood runes
        "......kkkk......",
        ".....kcyyck.....",
        "....kcyyyyck....",
        ".....kcyyck.....",
        "......kkkk......",
        "...kkkkkkkkkk...",
        "..ktttttttttTk..",
        "..ktcttcttcttk..",
        "..ktttttttttTk..",
        "..kTtcttcttcTk..",
        "..ktttttttttTk..",
        ".kkkkkkkkkkkkkk.",
        ".kttttttttttttk.",
        "kTTTTTTTTTTTTTTk",
        "kkkkkkkkkkkkkkkk",
        "................",
    ],
    "gate": [  # gate into the realms, purple void
        "......kkkkkkkk......",
        "....kkttttttttkk....",
        "...kttTkkkkkkTttk...",
        "..ktTkkVVVVVVkkTtk..",
        "..ktkVVvvvvvvVVktk..",
        ".ktTkVvvmvvvvvVkTtk.",
        ".ktkVvvvvvvmvvvVktk.",
        ".ktkVvmvvvvvvvvVktk.",
        ".ktkVvvvvvvvvmvVktk.",
        ".ktkVvvvvmvvvvvVktk.",
        ".ktkVvvvvvvvvvvVktk.",
        ".ktkVvmvvvvvmvvVktk.",
        ".ktkVvvvvvvvvvvVktk.",
        ".ktkVvvvvmvvvvvVktk.",
        ".ktkVvvvvvvvvvvVktk.",
        ".ktkVvvvvvvvvvvVktk.",
        "kkTkVVVVVVVVVVVVkTkk",
        "kTTTkkkkkkkkkkkkTTTk",
        "kkkkkkkkkkkkkkkkkkkk",
    ],
}
SPRITES.update({
    "pillar": [  # broken rune pillar (Norse realms)
        "....kkkkkk......",
        "...kttttTtk.....",
        "...ktTttttkk....",
        "...kttpttTtk....",
        "...ktttpttTk....",
        "...kTttttptk....",
        "...ktttTttTk....",
        "...kttpttttk....",
        "...ktttpTttk....",
        "...kTttttptk....",
        "...ktttttttk....",
        "...ktTttTttk....",
        "..kkttttttTkk...",
        ".kTTttTtttTTTk..",
        "kTTTTTTTTTTTTTk.",
        "kkkkkkkkkkkkkkk.",
    ],
    "deadtree": [
        ".......k...k....",
        "..k...khk.khk...",
        ".khk..khk.kh.k..",
        "..khk.khkkhkkhk.",
        "...khkkhhhkhhk..",
        "....khhrhhhk....",
        ".....khrhhk.....",
        ".....khrhk......",
        ".....khrhk......",
        ".....khrhk......",
        ".....khrhhk.....",
        ".....khrrhk.....",
        "....khrrrhhk....",
        "...khhkrrkhhk...",
        "..khk.krrk.khk..",
        "..kk..kkkk..kk..",
    ],
    "rock": [
        "....kkkkkk......",
        "..kkdssssdkk....",
        ".kdsslllssddk...",
        ".kdsllsssssdkk..",
        "kddssssssdddsdk.",
        "kdssssdddddsssdk",
        "kddsddddddsssddk",
        ".kdddddkddddddk.",
        "..kkkkk.kkkkkk..",
    ],
    "column": [  # Greek column, cracked
        "..kkkkkkkkkk....",
        "..kbbbbbbbbk....",
        "...kkkkkkkk.....",
        "...kbnbnbnk.....",
        "...kbnbnbnk.....",
        "...kbnbkbnk.....",
        "...kbnbnknk.....",
        "...kbnbnbnk.....",
        "...kbnbnbnk.....",
        "...kbkbnbnk.....",
        "...kbnknbnk.....",
        "...kbnbnbnk.....",
        "..kkkkkkkkkk....",
        "..kbbbbbbbbk....",
        ".kbbbbbbbbbbk...",
        ".kkkkkkkkkkkk...",
    ],
    "crystal": [  # ice spire
        "......kk........",
        ".....kPPk.......",
        ".....kPpk.......",
        "....kPppk..kk...",
        "....kPppk.kPk...",
        "...kPpppukPpk...",
        "...kPppuukPpk...",
        "...kPppuukppuk..",
        "..kPpppuukppuk..",
        "..kPppuuukppuk..",
        "..kPppuuukpuuk..",
        ".kPpppuuukpuuk..",
        ".kPppuuuukkuuk..",
        "kkkkkkkkkkkkkkk.",
    ],
    "well": [  # Mimir's well: heals once
        "...kkkkkkkkkk...",
        "..khhhhhhhhhhk..",
        "..kh........hk..",
        "..kh........hk..",
        "..kh........hk..",
        ".kkkkkkkkkkkkkk.",
        "ksslssslsssslssk",
        "ksppppppppppppsk",
        "kspPppppppPpppsk",
        "ksppppPpppppppsk",
        "kdsssdssssdsssdk",
        "kddddddddddddddk",
        ".kkkkkkkkkkkkkk.",
    ],
    "hoard": [  # dragon hoard: gold once
        "......kkkk......",
        "....kkggwgkk....",
        "...kgggggggggk..",
        "..kggwgggggwggk.",
        ".kgggggkkgggggk.",
        ".kggggkcckggggk.",
        "kgggwgkcckgggggk",
        "kggggggkkgggwggk",
        "kkkkkkkkkkkkkkkk",
    ],
})
SPRITES.update({  # ground decals, tinted per realm in game
    "grass": [
        "..z.....",
        "z.zZ..z.",
        ".zZz.zZ.",
        ".ZzZzZz.",
        "ZZZZZZZZ",
    ],
    "bones": [
        "...bb.....",
        "..bnnb..bb",
        "...bb..bnb",
        ".bb...bnb.",
        "bnbbbbnb..",
        ".bb..bb...",
    ],
    "pebbles": [
        ".ss.....",
        "sdds..s.",
        ".dd..sdd",
        "...s.dd.",
        "..sdd...",
    ],
    "mushroom": [
        "........",
        ".mme....",
        "meeem.mm",
        ".hh.meem",
        ".hh..hh.",
        "zZhZzhhZ",
    ],
    "reeds": [
        ".h...h..",
        ".z..hz.h",
        ".z.z.z.z",
        "zz.z.zzz",
        "ZzZzZzZz",
    ],
    "embers": [
        "....y...",
        ".a....a.",
        "..dkd.y.",
        ".dsakd..",
        "..kdk...",
    ],
    "snowdrift": [
        "...ww.....",
        ".wwPPww...",
        "wPPwwPPww.",
        "lwwlwwwlww",
    ],
    "asphodel": [
        ".n...n..",
        "nbn.nbn.",
        ".n.z.n..",
        "..zZz.z.",
        ".ZzZzZz.",
    ],
    "shards": [
        "..aa.....",
        ".ahha..a.",
        ".aah..aha",
        "...a.hh..",
        "..kk.....",
    ],
    "chains": [
        ".ss..ss...",
        "s..ss..ss.",
        ".ss..ss..s",
        "......ss..",
    ],
    "brimstone": [
        "..y.....",
        ".yky..y.",
        "kdkdk.ky",
        ".kdk.kdk",
    ],
    "brazier": [  # fire bowl on a stand, lights the dark
        "....y....",
        "...yay.y.",
        "..yagay..",
        ".yagggay.",
        ".dsssssd.",
        "..dsssd..",
        "...dsd...",
        "...dsd...",
        "..dsssd..",
        ".ddddddd.",
    ],
    "frog": [
        ".e..e.",
        "zZzzZz",
        "zzZZzz",
        "Z.zz.Z",
    ],
    "crow": [
        "..kk..",
        ".kkOy.",
        "kkkk..",
        ".k.k..",
    ],
    "hare": [
        ".w.w..",
        ".w.w..",
        "wwww.w",
        "lwwwww",
        ".w..w.",
    ],
    "moth": [
        "m....m",
        "mmeemm",
        ".mmmm.",
        "..ee..",
    ],
    "lizard": [
        "....aa.",
        "aaaaa.y",
        ".a.a...",
    ],
    "rat": [
        "...dd.",
        "kddddy",
        ".d..d.",
    ],
    "skulls": [
        ".bbb..bbb.",
        "bnnnbbnnnb",
        "bkbkbbkbkb",
        "bnnnbbnnnb",
        ".bkb..bkb.",
    ],
})

def overlay(rows: list[str], x: int, y: int, piece: list[str]) -> list[str]:
    """Pads rows to 32 wide and stamps piece at (x, y); '.' in piece is transparent."""
    out = [list(r.ljust(32, ".")) for r in rows] + [list("." * 32) for _ in range(32 - len(rows))]
    for dy, line in enumerate(piece):
        for dx, ch in enumerate(line):
            if ch != ".":
                out[y + dy][x + dx] = ch
    return ["".join(r) for r in out]


SPEAR = ["..k..", ".klk.", ".klk.", "kPlPk", "kPPPk", ".kPk."] + [".khk."] * 22 + [".kkk."]

# Native 32x32 creatures: drawn at full detail, so render() skips Scale2x for them.
HIRES = {
    "draugr": overlay([
        "",
        "",
        "...........kkkkkkk",
        ".........kksssslllkk",
        "........ksssssllllllk",
        ".......kdssssssssslllk",
        ".......kdkkkkkkkkkkkkk",
        ".......kzzzZzzzzzzzzk",
        ".......kzZzzzzkkzzkkzk",
        ".......kzZzzzzekzzekzk",
        ".......kZzzzzzzzzzzzk",
        "........kZzzbkbkbkbzk",
        ".........kZzbbbbbbkk",
        "..........kkZZZZZk",
        ".......kkkrrrrrrrrkkk",
        ".....kkzrrrrkrrrrrrrzkkkk",
        "....kzzkrrrkrrrrkrrrkzzzzzk",
        "....kzkrrrrrkrrrrrrkkkkzzbbk",
        "....kzkrrrkrrrrkrrrk...kkbbbk",
        "...kzzkrrrrrkrrrrrrk.....kbkbk",
        "...kzbkkhhhhhhhhhhhk......k.k",
        "...kbbkrrrrrrrrrrrrk",
        "....kk.krrrkrrkrrrrk",
        ".......kCCCk.kCCCCk",
        ".......kCCCk.kCCCCk",
        ".......kZzzk..kZzzk",
        ".......kZzzk..kZzzk",
        ".......kZzk...kZzzk",
        "......kZzzk....kZzk",
        "......kbbbk....kbbbk",
        ".....kbbkbk...kbkbbk",
        ".....kkkkkk...kkkkkk",
    ], 0, 0, []),
    "grabwolf": overlay([
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "...kk..kk",
        "..kOok.kOk",
        "..kOOkkOOk.................kk",
        ".kooooooook...............kook",
        "kooyoooooook...........kkkoOk",
        "kyyooooOOooOkkkkkkkkkkkoooOk",
        ".kooooooOOoooooooooooooooOOk",
        "kwkwooooOoookbkbkbkooooooOk",
        ".kwkwkkOooooOkbkbkoooooOOOk",
        "..k.k.kOOooooooooooooOOOOk",
        ".......kOOoOOOOOOOOOooOOOk",
        ".......kOOkkOOkkkkkkOOkOOk",
        ".......kOk.kOk.....kOk.kOk",
        "......kOk..kOk.....kOk..kOk",
        "......kOk...kOk...kOk....kOk",
        ".....kbbk...kbbk..kbbk...kbbk",
        ".....kkk....kkk...kkk....kkk",
    ], 0, 0, []),
    "sigrun": overlay(overlay([], 25, 1, SPEAR), 0, 0, [
        "...........kkkkk",
        ".........kkllllllk..kk",
        "........kllllllllk.kwwk",
        ".......klllsssslllkkwwwk",
        ".......kssllllllssslkwwk",
        ".......ksskkkkkkkksskkk",
        ".......kskffffffffkk",
        "......kgkfkkfffkkfk",
        "......kgkfffffffffk",
        "......kggkffffffkk",
        ".....kgggkkkffkkk",
        ".....kgkcckssssskkk",
        "....kgkcckslllllsssk",
        "....kkccksllsssllsssk....kkk",
        "...kcccksslsssslsssssk.kkfffk",
        "...kcCcksssslllssskkssssfffk",
        "...kcCcksslsssslssk.kkkkkkk",
        "...kcCCkhhhhghhhhhk",
        "...kCCCkdddddddddk",
        "...kCCCkdddkddkdddk",
        "...kCCkkdddkddkddddk",
        "....kCCkdddkddkddddk",
        "....kCkkkkkkkkkkkkkk",
        ".....kk.kssk..kssk",
        "........kssk..kssk",
        "........kllk..kllk",
        "........kssk..kssk",
        "........kssk..klsk",
        ".......kdddk..kdddk",
        "......kddddk..kddddk",
        "......kkkkkk..kkkkkk",
    ]),
}
AXE = [".kk.k.kk.", "kllkhkllk", "klllhlllk", "klllhlllk", "kllkhkllk", ".kkkhkkk."] + ["...khk..."] * 19 + ["...kkk..."]
STAFF = [".kkk.", "kmmmk", "kmPmk", "kmmmk", ".kkk."] + [".khk."] * 22 + [".kkk."]
SHIELD = ["...kkkkk", "..kgggggk", ".kgggaggggk", "kgggaaagggk", "kggaaaaaggk", "kgggaaagggk", "kggggagggk", ".kgggggggk", "..kgggggk", "...kkkkk"]
SWORD = ["..k", ".klk", ".klk", ".klk", ".klk", "kgggk", ".khk"]
HIRES.update({
    "ulf": overlay(overlay([], 20, 3, AXE), 0, 0, [
        "",
        ".....kk.........kk",
        ".....kbk.kkkkk.kbk",
        "......kbkdddddkbk",
        "......kbdsssssdbk",
        ".......kdssssssdk",
        "......kddddddddddk",
        "......kfkkfffkkfk",
        "......kfffffffffk",
        "......kaafffffaak",
        ".....kaaaaaffaaaak",
        ".....kaaaaaaaaaaak",
        "....kkkaaaaaaaaakkk",
        "...khhkkaaaaaaakkhhk",
        "..khhhrrkaaaaakrrhhhk",
        "..khhkrrrkaaakrrrkhhkkk",
        "..kffkrrrrkakrrrrkffffffk",
        "..kffkrrrrrkrrrrrkkffffk",
        "..kfk.krrrrrrrrrk..kkkk",
        "..kk..kddddgddddk",
        "......khhhhhhhhhk",
        "......krrrrkrrrrk",
        "......krrrrkrrrrk",
        "......krrrk.krrrk",
        "......kdddk.kdddk",
        "......khhhk.khhhk",
        "......kdddk.kdddk",
        ".....khhhhk.khhhhk",
        ".....khhhhk.khhhhk",
        ".....kkkkkk.kkkkkk",
    ]),
    "kassia": overlay(overlay([], 22, 2, STAFF), 0, 0, [
        "",
        "..........kkkk",
        ".........kVVVVkk",
        "........kVvvvvVVk",
        ".......kVvvvvvvvVk",
        "......kVvvVVVVVvvVk",
        "......kVvVkkkkkVvVk",
        "......kVvkffffffkVk",
        "......kVvkmffffmkVk",
        "......kVVkffffffkVk",
        ".....kVvVVkffffkVVk",
        ".....kVvvVVkkkkVVvVk",
        "....kVvvvvgvvvvgvvvVk",
        "....kVvvvvvgggggvvvvVkkk",
        "...kVvvvvvvvgvvvvvvVkffk",
        "...kVvvVvvvvgvvvvvVkkffk",
        "...kVvvVvvvvgvvvvvVk.kk",
        "...kVvvVvvvvgvvvvvVk",
        "...kVvVvvvvvgvvvvvVk",
        "..kVvvVvvvvvgvvvvvvVk",
        "..kVvvVvvvvvvvvvvvvVk",
        "..kVvVvvvvvvvvvvvvvVk",
        "..kVvVvvvvvvvvvvvvvvVk",
        ".kVvvVvvvvvvvvvvvvvvVk",
        ".kVvVvvvvvvvvvvvvvvvvVk",
        ".kVVvvvvvvvvvvvvvvvvVVk",
        ".kVVVuVVuVVuVVuVVuVVVVk",
        "..kkkkkkkkkkkkkkkkkkkk",
    ]),
    "nikos": overlay(overlay(overlay([], 17, 9, SWORD), 0, 0, [
        "",
        "........kkkkkk",
        ".......kcccccck",
        "......kcccccccck",
        ".......kkkkkkkk",
        "......kssssssssk",
        ".....ksslllllsssk",
        ".....kslskkkkkslsk",
        ".....ksskffffkssk",
        ".....ksskfkfkkssk",
        ".....ksskffffksk",
        "......kskffffkk",
        "......kkkkkkkk",
        "....kkccsssssscck",
        "...kcccsllllllsccck",
        "...kccssslsslsssccfk",
        "...kcksssslllssskffk",
        "...kckssssssssssk.kk",
        "...kkkhhhhghhhhhk",
        ".....kcckcckcckcck",
        ".....kcckcckcckcck",
        ".....kfffk..kfffk",
        ".....kfffk..kfffk",
        ".....khhhk..khhhk",
        ".....kgggk..kgggk",
        ".....kgggk..kgggk",
        ".....kgggk..kgggk",
        "....khhhhk..khhhhk",
        "....kkkkkk..kkkkkk",
    ]), 1, 13, SHIELD),
})
# Elite troll redrawn at 24x24 (was 12x12 doubled); Scale2x then gives 48 px with real detail.
SPRITES["troll"] = [r.ljust(24, ".") for r in [
    "........kkkkkkk",
    "......kkttttttTkk",
    ".....kttttttttttTk",
    "....kttTTttttTTttTk",
    "....ktkyykttkyyktTk",
    "....kttkkttttkkttTk",
    "...kkttttbttbttttTkk",
    "..kttkTtbkkkkbtTkttTk",
    ".kttTkkTTTTTTTTkkTttTk",
    "kttTTTttttttttttTTTtttk",
    "kttTkTttttTTttttTkTtTtk",
    "kttk.kTtttttttttTk.ktttk",
    "kTtk.kTTtttttttTTk.kTttk",
    "kTtk..kTTTTTTTTTk..kTttk",
    "kbbbk.krrhrrhrrrk..kbbbk",
    ".kbk..krrrhrrrhrk...kbk",
    "......krrrrrrrrrk",
    "......kTtTk.kTtTk",
    "......kTttk.kTttk",
    ".....kTtttk.kTtttk",
    ".....kTtttk.kTtttk",
    "....kbTbTbk.kbTbTbk",
    "....kkkkkkk.kkkkkkk",
    "",
]]
# Raven redrawn at 16x12 (was an 8x6 blob): spread wings, beak, red eye; its recolors follow.
SPRITES["raven"] = [r.ljust(16, ".") for r in [
    "..........kk",
    "...kk....kOOk",
    "..kOOk..kOdOk",
    "..kOOOkkOdOOk",
    ".kOyOkOOdOOk",
    "kddkOOOOOOOkkkk",
    ".kkOOOOOOOOOOOOk",
    "...kOOOOOOdOkkk",
    "....kOdOOdOk",
    "....kOOdOOk",
    ".....kOOOk",
    "......kkk",
]]
# Gorgon statue: snake hair, stone robe on a plinth (no longer a grey draugr).
HIRES["gorgone"] = overlay([
    "",
    "........k..k..k..k",
    ".......kzk.kzk.kzk.k",
    "......kzzkkzzkkzzkkzk",
    ".....kzkkllllllllkkzzk",
    ".....kzklssssssssslkzk",
    "....kzzklskkssskkslkzzk",
    "....kzk.lsekssseksl.kzk",
    ".....k..lssssssssslk.k",
    "........klssskkssslk",
    ".........klsssssslk",
    "..........kkllllkk",
    "........kkkslllskkk",
    "......kksslllllllsskk",
    ".....kslsklllllllkslsk",
    ".....kslkklssssslkklsk",
    ".....ksk.klsssssslk.ksk",
    ".....kssk.klssssslk.kssk",
    "......kk..klsssssslk.kk",
    ".........klssssssslk",
    ".........klsdssdsslk",
    "........klssdssdssslk",
    "........klsssdsssdsslk",
    ".......klssssdssssdsslk",
    ".......klsssssdsssssdslk",
    "......klssssssdssssssdslk",
    "......kddddddddddddddddk",
    "......kdssssssssssssssdk",
    "......kddddddddddddddddk",
    "......kkkkkkkkkkkkkkkkkk",
], 0, 0, [])
# New horde families (skeleton, spider, bat, ghoul); realm recolors below in RECOLOR.
HIRES.update({
    "skelett": overlay([
        "", "",
        ".........kkkkkk",
        "........kbnnnnbk",
        ".......kbnnnnnnbk",
        ".......kbkkbnkkbk",
        ".......kbkekbkekk",
        ".......kbnnnkbnnbk",
        "........kbnkkkbk",
        "........kbkbkbk",
        ".........kkkkk",
        "..........kbk",
        "......kkkkkbkkkkk.........kk",
        ".....kbbkbbbbbkbbk.......klk",
        ".....kbk.kbkbk.kbk......klk",
        ".....kbk.kbbbbk.kbk....klk",
        ".....kbk.kbkbk..kbk...klk",
        ".....kbk.kbbbbk.kbbk.klk",
        "....kbbk.kbkbk...kbbkkk",
        "....kbk...kbk.....kbghk",
        "....kk...kbbbk....kkhk",
        ".........kbkbk",
        "........kbk.kbk",
        "........kbk.kbk",
        "........kbk..kbk",
        "........kbk..kbk",
        ".......kbk...kbk",
        ".......kbk....kbk",
        "......kbbk....kbbk",
        "......kkkk....kkkk",
    ], 0, 0, []),
    "spinne": overlay([
        "", "", "", "", "", "",
        "..........kkkkkkkkkk",
        ".........kOOOOOOOOOOk",
        "........kOOdOOOOOOdOOk",
        "........kOOOdOOOOdOOOk",
        "..kkk...kOOOOddddOOOOk...kkk",
        ".kOOOk...kOOOOOOOOOOk...kOOOk",
        "kOk.kOk...kkOOOOOOkk...kOk.kOk",
        "kk...kOkkkkkkkkkkkkkkkkOk...kk",
        ".....kOOOOkOOOOOOOOkOOOOk",
        "..kkkkk..kOOyOOOOyOOk..kkkkk",
        ".kOOOk..kOOOOyOOyOOOOk..kOOOk",
        "kOk.kOk.kOOOOOOOOOOOOk.kOk.kOk",
        "kk..kOkkkkOOwOOOOwOOkkkkOk..kk",
        "....kOk..kkOkOOOOkOkk..kOk",
        "...kOk.....kkkkkkkk.....kOk",
        "..kOk....................kOk",
        "..kk......................kk",
    ], 0, 0, []),
    "fledermaus": overlay([
        "", "", "", "", "", "", "", "", "",
        "kk..........................kk",
        "kOk.........k....k.........kOk",
        "kOOk.......kOk..kOk.......kOOk",
        "kOOOk......kOOkkOOk......kOOOk",
        ".kOOOk....kOOOOOOOOk....kOOOk",
        ".kOOOOkkkkOOyOOOOyOOkkkkOOOOk",
        "..kOOOOOOOOOOOOOOOOOOOOOOOOk",
        "..kOOkOOOOOOOOwOOwOOOOOOkOOk",
        "...kk.kOOkOOOOOOOOOOkOOk.kk",
        ".......kk.kOOOOOOOOk.kk",
        "...........kOOOOOk",
        "............kkkkk",
    ], 0, 0, []),
    "ghul": overlay([
        "", "", "", "", "", "",
        "..........kkkkk",
        ".........kzzzzzk",
        "........kzzzzzzzk",
        "........kzkyzzkyk",
        "........kzzzzzzzk",
        ".........kzwkwkzk",
        "..........kkkkkk",
        ".......kkkzzzzzkk",
        ".....kkzzzZzzzzzzkk",
        "....kzzkZzZzzZzzkzzk",
        "...kzzk.kZzzZzzzk.kzzk",
        "..kzzk..kZzZzzZzk..kzzk",
        "..kzk...kzZzzzZzk...kzk",
        ".kbbk...kVVVVVVVk...kbbk",
        ".kbk....kVVkkVVVk....kbk",
        "..k.....kzzk.kzzk.....k",
        "........kzzk..kzzk",
        ".......kzzk....kzzk",
        ".......kzzk....kzzk",
        "......kbzk......kzbk",
        "......kkkk......kkkk",
    ], 0, 0, []),
})
SPRITES.update(HIRES)


def big_hel() -> list[str]:
    """48x48 Hel: living queen left, corpse right, soul staff; outline added last."""
    n = 48
    g = [["."] * n for _ in range(n)]

    def put(x: int, y: int, ch: str) -> None:
        if 0 <= x < n and 0 <= y < n:
            g[y][x] = ch

    def ell(cx: float, cy: float, rx: float, ry: float, left: str, right: str = "") -> None:
        for y in range(n):
            for x in range(n):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1:
                    put(x, y, left if x < 24 or not right else right)

    def rect(x0: int, y0: int, x1: int, y1: int, ch: str) -> None:
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                put(x, y, ch)

    for y in range(22, 46):  # robe: royal left, rotten right
        hw = 8 + (y - 22) * 10 / 23
        for x in range(int(23.5 - hw), int(23.5 + hw) + 1):
            put(x, y, "v" if x < 24 else "V")
    for x in range(25, 43):  # tattered right hem
        if x % 3 == 0:
            put(x, 45, ".")
        if x % 5 == 0:
            put(x, 44, ".")
    rect(7, 44, 23, 44, "g")
    for i, y in enumerate((26, 28, 30, 32)):  # ribs through the rot
        rect(25, y, 32 - i, y, "b")
    rect(24, 25, 24, 35, "b")
    rect(10, 34, 23, 34, "g")
    ell(23.5, 22.5, 12, 2.5, "v", "V")
    rect(18, 21, 29, 21, "g")
    rect(6, 27, 12, 30, "v")  # sleeve to the staff
    rect(33, 25, 36, 28, "V")
    for i in range(6):  # bone arm, claws
        put(36 + i, 28 + i // 2 + i % 2, "b")
    for x, y in ((42, 32), (43, 33), (41, 33), (42, 34), (40, 34)):
        put(x, y, "b")
    rect(4, 10, 4, 45, "r")  # staff with a soul orb
    ell(4.5, 7, 2.6, 2.6, "e")
    put(4, 6, "w")
    rect(3, 29, 6, 30, "n")
    ell(23.5, 13, 9, 9.5, "V")  # hood and hair
    rect(14, 13, 16, 23, "V")
    rect(31, 13, 33, 23, "V")
    ell(23.5, 14, 5.6, 6.6, "f", "b")
    for x, y, ch in ((20, 12, "k"), (21, 12, "k"), (20, 13, "w"), (21, 13, "c"), (21, 18, "c"), (22, 18, "c"),
                     (24, 16, "k"), (25, 16, "k"), (28, 16, "k")):
        put(x, y, ch)
    rect(26, 12, 28, 14, "k")
    put(27, 13, "e")
    for x in range(24, 28):
        put(x, 18, "b" if x % 2 else "k")
    rect(17, 4, 30, 5, "g")  # crown
    for x, top in ((18, 3), (21, 2), (23, 1), (24, 1), (26, 2), (29, 3)):
        rect(x, top, x, 4, "g")
    for x, y, ch in ((20, 5, "c"), (23, 4, "e"), (24, 4, "e"), (27, 5, "c")):
        put(x, y, ch)
    ring = [(x, y) for y in range(n) for x in range(n) if g[y][x] == "."
            and any(0 <= x + dx < n and 0 <= y + dy < n and g[y + dy][x + dx] not in ".k"
                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    for x, y in ring:
        g[y][x] = "k"
    return ["".join(r) for r in g]


SPRITES["hel"] = big_hel()
SCALE = {"brazier": 2, "ashtree": 2, "graverock": 2, "obsidian": 2, "pillar": 2, "deadtree": 2, "column": 2, "crystal": 2, "rock": 2, "well": 2, "hoard": 2, "altar": 2, "hel": 2, "gate": 2, "fenrir": 3, "odin": 2, "persephone": 3, "ares": 3, "kronos": 3}

# Realm variants: same shape, new palette (name -> base sprite, char swaps).
RECOLOR = {
    "altar": ("runestone", {"t": "g", "T": "a", "p": "y"}),
    "ashtree": ("deadtree", {"h": "d", "r": "y"}),
    "graverock": ("rock", {"s": "z", "l": "Z", "d": "O"}),
    "obsidian": ("rock", {"s": "V", "l": "v", "d": "k"}),
    "ragna": ("sigrun", {"c": "v", "C": "V", "s": "o"}),
    "brokk": ("ulf", {"a": "y", "r": "T"}),
    "mara": ("kassia", {"v": "o", "V": "O", "u": "Z", "m": "e"}),
    "theron": ("nikos", {"d": "u", "s": "p"}),
    "wolfsbrut": ("grabwolf", {"o": "r", "O": "h"}),
    "aschetroll": ("troll", {"t": "r", "T": "h", "y": "a"}),
    "fenrir": ("grabwolf", {"o": "O", "O": "k"}),
    "einherjar": ("draugr", {"z": "s", "Z": "d", "r": "o", "e": "p"}),
    "schatten": ("draugr", {"z": "V", "Z": "k", "r": "V", "e": "w"}),
    "harpyie": ("raven", {"O": "a", "y": "g"}),
    "persephone": ("kassia", {"V": "Z", "v": "z", "m": "c", "u": "c", "g": "c"}),
    "minotaur": ("troll", {"t": "h", "T": "r", "b": "l"}),
    "ares": ("ulf", {"a": "c", "d": "T", "r": "c", "s": "l"}),
    "titanenbrut": ("troll", {"t": "V", "T": "k", "y": "g", "b": "g"}),
    "furie": ("raven", {"O": "c", "y": "g"}),
    "kronos": ("hel", {"f": "g", "V": "k", "v": "O", "n": "g", "b": "g", "c": "y", "e": "y"}),
    "odin": ("hel", {"f": "P", "V": "T", "v": "t", "n": "P", "b": "l", "c": "p", "e": "p"}),
    "moorgeist": ("schatten", {"V": "z", "k": "Z", "w": "e"}),
    "glutwolf": ("grabwolf", {"o": "y", "O": "a"}),
    "frostriese": ("troll", {"t": "p", "T": "u", "y": "P"}),
    "seelenfresser": ("raven", {"O": "v", "y": "m"}),
    "zyklop": ("troll", {"t": "b", "T": "s", "y": "c"}),
    "lavageist": ("schatten", {"V": "y", "k": "c", "w": "g"}),
    "grabspinne": ("spinne", {"O": "Z", "d": "z"}),
    "glutspinne": ("spinne", {"O": "h", "d": "a"}),
    "frostskelett": ("skelett", {"b": "p", "n": "P", "e": "m"}),
    "eisfledermaus": ("fledermaus", {"O": "u", "y": "m"}),
    "seelenspinne": ("spinne", {"O": "V", "d": "v", "y": "e"}),
    "bronzekrieger": ("skelett", {"b": "a", "n": "g", "e": "y"}),
    "steinghul": ("ghul", {"z": "s", "Z": "d", "V": "o"}),
    "hoellenspinne": ("spinne", {"O": "c", "d": "y"}),
    "tartarosghul": ("ghul", {"z": "v", "Z": "V", "V": "k"}),
    "loki": ("ragna", {"v": "z", "V": "Z", "o": "g", "w": "e"}),
}
for _name, (_base, _swap) in RECOLOR.items():
    SPRITES[_name] = [row.translate(str.maketrans(_swap)) for row in SPRITES[_base]]


HEROES = ["sigrun", "ulf", "kassia", "nikos", "ragna", "brokk", "mara", "theron", "loki"]
SKIN_KEEP = {".", "k", "f", "e", "y", "m", "p", "P"}  # outline, skin, glowing eyes stay


def blood(col: tuple) -> tuple:
    """Blutmond skin: hue pushed to crimson, darker."""
    h, l, sat = colorsys.rgb_to_hls(*(c / 255 for c in col))
    r, g, b = colorsys.hls_to_rgb(0.98, l * 0.85, min(1.0, sat + 0.35))
    return int(r * 255), int(g * 255), int(b * 255)


def gold(col: tuple) -> tuple:
    """Götterglanz skin: everything gilded, lights near white gold."""
    h, l, sat = colorsys.rgb_to_hls(*(c / 255 for c in col))
    r, g, b = colorsys.hls_to_rgb(0.12, min(0.85, l * 1.15 + 0.05), 0.75)
    return int(r * 255), int(g * 255), int(b * 255)


def ash(col: tuple) -> tuple:
    """Aschegrau skin: burnt grey with a warm ember tint."""
    h, l, sat = colorsys.rgb_to_hls(*(c / 255 for c in col))
    r, g, b = colorsys.hls_to_rgb(0.06, l * 0.95, sat * 0.15)
    return int(r * 255), int(g * 255), int(b * 255)


def night(col: tuple) -> tuple:
    """Nachtschatten skin: deep violet night."""
    h, l, sat = colorsys.rgb_to_hls(*(c / 255 for c in col))
    r, g, b = colorsys.hls_to_rgb(0.72, l * 0.8, min(1.0, sat + 0.25))
    return int(r * 255), int(g * 255), int(b * 255)


GLOW = {"e", "y", "m", "p", "P", "g"}  # emissive chars: never shaded


def scale2x(grid: list[list[str]]) -> list[list[str]]:
    """EPX/Scale2x on chars: doubles size and rounds stair-step edges."""
    h, w = len(grid), len(grid[0])
    at = lambda x, y: grid[y][x] if 0 <= x < w and 0 <= y < h else "."
    out = [["."] * (w * 2) for _ in range(h * 2)]
    for y in range(h):
        for x in range(w):
            p, a, b, c, d = at(x, y), at(x, y - 1), at(x + 1, y), at(x - 1, y), at(x, y + 1)
            e0 = a if c == a and c != d and a != b else p
            e1 = b if a == b and a != c and b != d else p
            e2 = c if d == c and d != b and c != a else p
            e3 = d if b == d and b != a and d != c else p
            out[y * 2][x * 2], out[y * 2][x * 2 + 1] = e0, e1
            out[y * 2 + 1][x * 2], out[y * 2 + 1][x * 2 + 1] = e2, e3
    return out


def tone(col: tuple, f: float) -> tuple:
    """f>0 lightens toward warm, f<0 darkens toward cool (hue-shifted ramps)."""
    if f >= 0:
        tgt = (255, 240, 210)
    else:
        tgt, f = (10, 8, 30), -f
    return tuple(int(c + (t - c) * f) for c, t in zip(col, tgt))


WALK_FRAMES = 4


def step_frame(grid: list[list[str]], f: int, s: int) -> list[list[str]]:
    """Walk frame f: frames 1 and 3 lift the left or right leg (bottom 30 %) by s rows."""
    if f % 2 == 0:
        return grid
    h, w = len(grid), len(grid[0])
    out = [row[:] for row in grid]
    cols = range(0, w // 2) if f == 1 else range(w // 2, w)
    for y in range(int(h * 0.7), h):
        for x in cols:
            out[y][x] = grid[y + s][x] if y + s < h else "."
    return out


def render(grid: list[list[str]], recolor=None, hires: bool = False) -> Image.Image:
    g = grid if hires else scale2x(grid)
    h, w = len(g), len(g[0])
    at = lambda x, y: g[y][x] if 0 <= x < w and 0 <= y < h else "."
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for y in range(h):
        for x in range(w):
            ch = g[y][x]
            col = PAL[ch]
            if not col:
                continue
            if recolor and ch not in SKIN_KEEP:
                col = recolor(col)
            if ch not in GLOW and ch != "k":
                ul, dr = at(x - 1, y - 1), at(x + 1, y + 1)
                if ul != ch and ul in (".", "k") or at(x, y - 2) in (".", "k"):
                    col = tone(col, 0.28)  # rim light
                elif dr != ch or at(x + 2, y + 2) != ch:
                    col = tone(col, -0.3)  # core shadow
                elif ((x * 73856093) ^ (y * 19349663)) % 9 == 0:
                    col = tone(col, -0.12)  # material grain
            elif ch == "k" and any(at(x + dx, y + dy) in GLOW for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                col = (60, 30, 40)  # glow bleeds into the outline
            img.putpixel((x, y), (*col, 255))
    return img


def sprite(name: str, rows: list[str], recolor=None, walk: bool = False) -> None:
    """Writes name.png; walk also writes name_walk.png, a strip of WALK_FRAMES frames."""
    w = len(rows[0])
    assert all(len(r) == w for r in rows), name
    grid = [list(r) for r in rows]
    hires = w >= 32  # detailed art: no Scale2x; scaled bosses grow blocky
    s = SCALE.get(name, 1)
    if s > 1:
        grid = [[ch for ch in row for _ in range(s)] for row in grid for _ in range(s)]
    img = render(grid, recolor, hires)
    img.save(OUT / f"{name}.png")
    if walk:
        sheet = Image.new("RGBA", (img.width * WALK_FRAMES, img.height))
        for f in range(WALK_FRAMES):
            sheet.paste(render(step_frame(grid, f, s if s > 1 else 2 if hires else 1), recolor, hires), (f * img.width, 0))
        sheet.save(OUT / f"{name}_walk.png")


def ground() -> None:
    """64x64 seamless flagstones (drawn at 32x32 world size): cells, mortar, cracks, moss."""
    rnd = random.Random(7)
    n = 64
    pts = [(rnd.uniform(0, n), rnd.uniform(0, n)) for _ in range(9)]
    shade = [rnd.uniform(-0.07, 0.07) for _ in pts]

    def near(x: float, y: float) -> tuple[int, float]:
        best, second, bi = 1e9, 1e9, 0
        for i, (px, py) in enumerate(pts):
            for ox in (-n, 0, n):
                for oy in (-n, 0, n):
                    d = (x - px - ox) ** 2 + (y - py - oy) ** 2
                    if d < best:
                        best, second, bi = d, best, i
                    elif d < second:
                        second = d
        return bi, second ** 0.5 - best ** 0.5

    img = Image.new("RGBA", (n, n))
    base = (26, 24, 32)
    for y in range(n):
        for x in range(n):
            i, edge = near(x + 0.5, y + 0.5)
            if edge < 1.6:
                col = (13, 11, 17)  # mortar
            else:
                col = tone(base, shade[i] + rnd.uniform(-0.04, 0.04))
                if edge < 3.0:
                    col = tone(col, 0.1 if (x + y) % 3 else -0.05)  # worn bevel
            img.putpixel((x, y), (*col, 255))
    for _ in range(7):  # cracks
        x, y = rnd.randrange(n), rnd.randrange(n)
        for _ in range(rnd.randint(4, 10)):
            img.putpixel((x % n, y % n), (12, 10, 16, 255))
            x += rnd.choice((-1, 0, 1))
            y += 1
    for _ in range(5):  # moss clumps
        cx, cy = rnd.randrange(n), rnd.randrange(n)
        for _ in range(9):
            img.putpixel(((cx + rnd.randint(-2, 2)) % n, (cy + rnd.randint(-2, 2)) % n), (*rnd.choice([(34, 46, 32), (42, 58, 36)]), 255))
    img.save(OUT / "ground.png")


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    data = (OUT.parent / "scripts/core/game_data.gd").read_text()
    enemy_block = data[data.index("const ENEMIES"):data.index("]", data.index("const ENEMIES"))]
    walkers = set(HEROES) | set(re.findall(r"res://art/(\w+)\.png", enemy_block))
    for key, rows in SPRITES.items():
        sprite(key, rows, walk=key in walkers)
    for hero in HEROES:
        sprite(f"{hero}_blut", SPRITES[hero], blood, walk=True)
        sprite(f"{hero}_gold", SPRITES[hero], gold, walk=True)
        sprite(f"{hero}_asche", SPRITES[hero], ash, walk=True)
        sprite(f"{hero}_nacht", SPRITES[hero], night, walk=True)
    ground()
    print("art written:", sorted(p.name for p in OUT.glob("*.png")))
