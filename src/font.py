# Pretendard(OFL 1.1)에서 앱에 필요한 글자만 추려 새 이름으로 저장한다. 예약된 글꼴 이름은 쓰지 않는다.
import sys
from fontTools.ttLib import TTFont
from fontTools import subset
src, dst, weight = sys.argv[1], sys.argv[2], sys.argv[3]
chars = {chr(c) for c in range(0x20, 0x7F)} | set("…“”‘’×→")
for hi in range(0xB0, 0xC9):
    for lo in range(0xA1, 0xFF):
        chars.add(bytes([hi, lo]).decode("euc-kr"))
f = TTFont(src)
o = subset.Options(); o.layout_features = []; o.hinting = False; o.name_IDs = ["*"]
s = subset.Subsetter(o); s.populate(text="".join(chars)); s.subset(f)
fam = "DrawTime " + weight
keep = [n for n in f["name"].names if n.nameID in (0, 13, 14)]
f["name"].names = [n for n in keep if n.platformID == 3]
for i, v in {1: fam, 2: "Regular", 3: fam + " 1.0", 4: fam, 5: "Version 1.0", 6: fam.replace(" ", "")}.items():
    f["name"].setName(v, i, 3, 1, 0x409)
f["OS/2"].usWeightClass = 400; f["OS/2"].fsSelection = 0x40; f["head"].macStyle = 0
f.save(dst)
