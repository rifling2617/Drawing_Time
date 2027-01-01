# 공개용 ZIP과 Release 설명을 만든다. 사용: python3 release/package.py 출력폴더 (폴더 없이 실행하면 버전만 출력)
# 버전은 src/about.h의 APP_VERSION, 바뀐 점은 src/about.h의 개발 기록(HISTORY) 맨 위 항목에서 가져온다.
import hashlib, os, re, subprocess, sys, zipfile
from datetime import datetime, timedelta, timezone
from pathlib import Path

root = Path(__file__).resolve().parent.parent
text = lambda p: (root / p).read_text(encoding="utf-8")
about = text("src/about.h")
mail = re.search(r'#define DEV_MAIL L"([^"]+)"', text("src/dev.h"))[1]
tag = re.search(r'#define APP_VERSION L"([^"]+)"', about)[1]
if not re.fullmatch(r"v[0-9]+", tag): sys.exit(f"APP_VERSION은 v15 형식이어야 합니다: {tag}")      # 앱의 업데이트 확인이 이 형식만 알아본다
if len(sys.argv) < 2: print(tag); sys.exit()
out = Path(sys.argv[1]).resolve()

head, body = re.search(r'HISTORY = \{\s*\{ L"([^"]+)", L"[^"]*", \{(.*?)\} \}', about, re.S).groups()
if tag != head: sys.exit(f"버전이 서로 다릅니다: APP_VERSION {tag}, 개발 기록 맨 위 {head}")
changes = [re.sub(r"\\(.)", r"\1", s) for s in re.findall(r'L"((?:[^"\\]|\\.)*)"', body)]
if not changes: sys.exit("개발 기록에 바뀐 점이 없습니다")

# 파일 날짜는 소스의 마지막 커밋 시각. ZIP에는 시간대가 적히지 않으므로 늘 한국 시간으로 적어, 어느 PC에서 만들어도 같은 ZIP이 나오게 한다
if "SOURCE_DATE_EPOCH" not in os.environ:      # exe에 적히는 빌드 시각도 이 값을 쓴다
    os.environ["SOURCE_DATE_EPOCH"] = subprocess.run(["git", "log", "-1", "--format=%ct"], cwd=root, check=True, capture_output=True, text=True).stdout.strip()
when = datetime.fromtimestamp(int(os.environ["SOURCE_DATE_EPOCH"]), timezone(timedelta(hours=9))).timetuple()[:6]

out.mkdir(parents=True, exist_ok=True)
subprocess.run(["sh", root / "src/build.sh", out / "build"], check=True)     # 단위 테스트가 실패하면 여기서 멈춘다

readme = text("release/README.txt").replace("@VERSION@", tag).replace("@MAIL@", mail).replace("\n", "\r\n")
files = {
    "Drawing_Time.exe": (out / "build/Drawing_Time.exe").read_bytes(),
    "START_HERE.png": (root / "release/START_HERE.png").read_bytes(),
    "docs/README.txt": readme.encode("utf-8-sig"),       # 옛 메모장도 읽도록 BOM과 CRLF
    "docs/LICENSE.txt": (root / "LICENSE").read_bytes(),
    "docs/FONT_LICENSE.txt": (root / "src/FONT_LICENSE.txt").read_bytes(),
    "docs/QUOTES.md": (root / "src/QUOTES.md").read_bytes(),
}
target = out / f"Drawing_Time_{tag}.zip"
with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for name, data in files.items():
        info = zipfile.ZipInfo(name, when)
        info.compress_type, info.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16
        z.writestr(info, data)

sha = hashlib.sha256(target.read_bytes()).hexdigest()
notes = text("release/NOTES.md").replace("@CHANGES@", "\n".join("- " + c for c in changes)).replace("@VERSION@", tag).replace("@MAIL@", mail).replace("@SHA256@", sha)
(out / "notes.md").write_text(notes, encoding="utf-8")
print(target, sha)
