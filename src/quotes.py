# quotes.txt에서 앱용 quotes.h와 출처 문서 QUOTES.md를 만든다.
import re, sys
src = {}; rows = []
for ln in open("quotes.txt", encoding="utf-8"):
    ln = ln.strip()
    if not ln or ln[0] == "#": continue
    if ln[0] == "@": k, v = ln.split(" = ", 1); src[k] = v; continue
    t, w, s = [x.strip() for x in ln.split(" | ")]
    m = re.match(r"(@\w)\b ?(.*)", s)
    if m: s = src[m[1]] + (" " + m[2] if m[2] else "")
    rows.append((t, w, s))
assert len({r[0] for r in rows}) == len(rows), "중복"
assert not any("·" in r[0] + r[1] or '"' in r[0] + r[1] for r in rows)
with open("quotes.h", "w", encoding="utf-8") as f:
    f.write("// quotes.py가 만든 파일. 고칠 때는 quotes.txt를 고친다.\nstruct Quote { const wchar_t *text, *who; };\nstatic const Quote QUOTES[] = {\n")
    for t, w, s in rows: f.write(f'    {{ L"{t}", L"{w}" }},\n')
    f.write("};\n")
with open(sys.argv[1] if len(sys.argv) > 1 else "QUOTES.md", "w", encoding="utf-8") as f:
    f.write(f"# 명언 {len(rows)}개와 출처\n\n문장은 원문이나 영어 번역본을 직접 옮긴 의역이다. 길이를 맞추려고 줄인 것도 있다.\n\n")
    for i, (t, w, s) in enumerate(rows, 1): f.write(f"{i}. {t} ({w})\n   {s}\n")
print("명언", len(rows))
