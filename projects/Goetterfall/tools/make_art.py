"""Placeholder pixel art for Götterfall (dark fantasy, <=16 colours per sprite).

Run: python3 tools/make_art.py  -> writes PNGs into art/.
Real art (itch.io packs) replaces these files later under the same names.
"""
from pathlib import Path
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
    "hel": [  # half living queen, half corpse
        ".......kkkkkkkkk........",
        "......kVgVVgVVgVk.......",
        ".....kVVVVVVVVVVVk......",
        "....kVVnnnnkbbbbVVk.....",
        "....kVnnnnnkbbbbbVk.....",
        "....kVnkcnnkbekbbVk.....",
        "....kVnnnnnkbbbbbVk.....",
        "....kVnncnnkbkbkbVk.....",
        ".....kVnnnnkbbbbVk......",
        "......kVkkkkkkkVk.......",
        ".....kVVVVVVVVVVVk......",
        "....kVvvvvvVVVVVVVk.....",
        "...kVvvvvvvVVVVVVVVk....",
        "..knkvvvvvvVVVVVVVkbk...",
        "..knkvvvvvvVVVVVVVkbk...",
        "..knkvvvvvvVVVVVVVkbk...",
        "...kkvvvvvvVVVVVVVkk....",
        "....kvvvvvvVVVVVVVk.....",
        "...kvvvvvvvVVVVVVVVk....",
        "...kvvvvvvvVVVVVVVVk....",
        "..kvvvvvvvvVVVVVVVVVk...",
        "..kvvvvvvvvVVVVVVVVVk...",
        "..kkkkkkkkkkkkkkkkkkk...",
        "........................",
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
SCALE = {"troll": 2, "hel": 2, "gate": 2, "aschetroll": 2, "fenrir": 3, "odin": 2, "harpyie": 2, "persephone": 3, "minotaur": 2, "ares": 3, "titanenbrut": 2, "furie": 2, "kronos": 3}

# Realm variants: same shape, new palette (name -> base sprite, char swaps).
RECOLOR = {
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
    "gorgone": ("draugr", {"z": "s", "Z": "d", "r": "s"}),
    "ares": ("ulf", {"a": "c", "d": "T", "r": "c", "s": "l"}),
    "titanenbrut": ("troll", {"t": "V", "T": "k", "y": "g", "b": "g"}),
    "furie": ("raven", {"O": "c", "y": "g"}),
    "kronos": ("hel", {"V": "k", "v": "O", "n": "g", "b": "g", "c": "y", "e": "y"}),
    "odin": ("hel", {"V": "T", "v": "t", "n": "P", "b": "l", "c": "p", "e": "p"}),
}
for _name, (_base, _swap) in RECOLOR.items():
    SPRITES[_name] = [row.translate(str.maketrans(_swap)) for row in SPRITES[_base]]


def sprite(name: str, rows: list[str]) -> None:
    h, w = len(rows), len(rows[0])
    assert all(len(r) == w for r in rows), name
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            col = PAL[ch]
            if col:
                img.putpixel((x, y), (*col, 255))
    s = SCALE.get(name, 1)
    if s > 1:
        img = img.resize((w * s, h * s), Image.NEAREST)
    img.save(OUT / f"{name}.png")


def ground() -> None:
    """32x32 seamless dark stone with cracks and moss."""
    rnd = random.Random(7)
    img = Image.new("RGBA", (32, 32))
    base = [(24, 22, 30), (27, 25, 33), (22, 20, 27)]
    for y in range(32):
        for x in range(32):
            img.putpixel((x, y), (*rnd.choice(base), 255))
    for _ in range(5):  # cracks
        x, y = rnd.randrange(32), rnd.randrange(32)
        for _ in range(rnd.randint(3, 7)):
            img.putpixel((x % 32, y % 32), (14, 12, 18, 255))
            x += rnd.choice((-1, 0, 1))
            y += 1
    for _ in range(6):  # moss
        img.putpixel((rnd.randrange(32), rnd.randrange(32)), (34, 44, 32, 255))
    img.save(OUT / "ground.png")


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    for key, rows in SPRITES.items():
        sprite(key, rows)
    ground()
    print("art written:", sorted(p.name for p in OUT.glob("*.png")))
