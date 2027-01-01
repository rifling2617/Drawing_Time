# Drawing_Time

PC로 그림을 그리는 분을 위한 Windows용 작업 시간 앱입니다. 그림 프로그램에서 그리는 동안 시간이 오르고, 펜을 떼면 10초 뒤에 멈춥니다. 생각하면서 그리는 시간까지 세기 위해서이며, 설정에서 바로, 3초, 10초, 30초 중 고를 수 있습니다. 다른 창으로 넘어가면 바로 멈춥니다. 오늘, 이번 주, 이번 달에 그린 시간을 바탕화면에 보여 줍니다.

- 다운로드: [Releases](https://github.com/rifling2617/Drawing_Time/releases/latest)
- 개인정보: 날짜와 그린 시간만 내 PC에 저장합니다. 켤 때 한 번 GitHub에서 최신 버전 번호를 확인하며, 기록은 보내지 않습니다.
- 라이선스: 앱 코드는 [GPLv3](LICENSE) 또는 그 이후 버전(Copyright (C) 2026 lantern). `src/Medium.ttf`와 `src/Bold.ttf`는 Pretendard를 추린 글꼴로 [SIL OFL 1.1](src/FONT_LICENSE.txt)을 따릅니다. 명언의 출처는 [QUOTES.md](src/QUOTES.md)에 있습니다.

# 개발 메모 (v19, v1 이름: 그린시간)

- 빌드: `src/build.sh [출력 폴더]` (mingw-w64, C++17, Win32와 GDI+). 단위 테스트 포함
- Release: `about.h`의 `APP_VERSION`을 올려 main에 푸시하면 `.github/workflows/release.yml`이 빌드해 ZIP이 붙은 초안을 만든다. 게시는 사람이 누르고, 태그는 그때 생긴다. 게시 전에 main에 또 올리면 초안을 새로 만들므로 초안에서 손으로 고친 설명은 사라진다. ZIP의 사용 설명과 안내 그림, Release 설명의 틀은 `release/`에 있고, 바뀐 점은 `about.h`의 개발 기록에서 가져온다. `start_here.html`을 고치면 `release/START_HERE.png`도 다시 캡처할 것
- `core.h` 시간 계산과 움직임 판정, `main.cpp` 입력, 화면, 저장, `guide.h` 첫 실행 안내와 테스트 결과 파일, `dev.h` 개발자 이름, `settings.h` 설정 창, `theme.h` 색 테마, `about.h` 앱 정보와 개발 기록, `update.h` 업데이트 확인, `quotes.txt` 명언 원본(`quotes.py`가 `quotes.h`와 `QUOTES.md`를 만듦)
- 실행 파일 이름에 "demo"가 있거나 `--demo`를 주면 체험 모드. 체험은 마우스 드래그를 펜으로 센다
- `-DSHOT` 빌드에 `--demo --shot`을 주면 화면을 PNG로 저장
- 글꼴: Pretendard(OFL 1.1)를 추려 DrawTime이라는 이름으로 넣음. `font.py`, `FONT_LICENSE.txt`

## 펜 판정
- 표준 펜 신호(0x0D): 접촉(Tip Switch)일 때만 작업
- 와콤 전용 신호(0xFF00, 보고 0xDC, 종류 0x1E): 넷째 바이트의 0x01로 접촉 판정. 근거는 Ghost Pen(MIT) 개발 노트의 Intuos Pro M(056A:03F7) 분석이며 실기기 미확인
- 그 밖의 제조사 전용 신호: 접촉을 해석하지 못해 "움직임"으로 판정. 뗀 뒤 최대 약 0.5초 더 오르고, 띄운 채 움직여도 센다
- 뗀 뒤 고른 시간(`Tracker::idle`, 레지스트리 `idle`, 초)만큼 더 세고 멈춘다. 고르지 않았으면 `IDLE_DEF`(10초), 고를 수 있는 값은 `IDLE_S`. 기본값은 `core.h` 한 곳에서 바꾼다. 0이면 떼는 순간 멈춘다. 신호가 0.3초(`HOLD_MS`) 끊기면 뗀 것으로 본다
- 기다리는 중에 그림 프로그램이 앞에서 밀려나면 바로 멈추고, 돌아와도 다시 그을 때까지 오르지 않는다. 띄운 펜이 보내는 신호는 기다리는 시간을 늘리지 않는다
- 절대 좌표 마우스로 오는 펜: 태블릿이 연결됐을 때, 누른 채 움직이면 작업

## 확인한 것 (2026-12-24, Wine 9)
단위 테스트 31개, 명언 111개가 칸 안에 들어감, 명언 자동 교체, 작은 시간 표시(실시간, 클릭 통과, 멈춤과 태블릿 없음 표시, 위치 변경), 체험 흐름, 20분 알림, 그림 프로그램 밖에서 멈춤, 실제 모드에서 마우스 무시, 저장과 재시작, 자동 실행 등록, 이전 이름의 프로그램에서 기록과 자동 실행 인계, 최대화한 창 뒤로 숨음

v5: 마우스를 떼면 시간이 그대로 멈춤, 누른 채 가만히 있으면 0.3초 뒤 멈춤, X로 작은 창만 끄기, 톱니바퀴 메뉴, 작업 표시줄 표시 켜고 끄기, 작업 표시줄 버튼으로 앞으로 부르기와 닫기
v6: `20261224_Drawing_Time_Test_Report_v1.md` 참고
v7: Unit 31, Integration 40, 첫 실행 안내 E2E 14, 기존 Smoke, E2E, Regression 23개와 Performance, Security 통과. `guide_e2e.sh`가 안내를 처음부터 끝까지 마우스로 따라간다. 배포용 그림 안내는 `start_here.html`을 화면 캡처한 것
v8: 자동 실행을 사용자가 켤 때만 등록. 결과는 `20261225_Drawing_Time_Security_Report_v1.md` 참고
v19: 1분 미만은 초로 표시(`hm`). 화면을 다시 그릴지는 `shownTime`으로 정하므로 글의 형식을 바꾸면 둘을 함께 고칠 것. 그래프의 오지 않은 날은 빨간 "미래"이고, 한 달은 `drawFuture`가 구간으로 묶어 적음. X의 동작은 레지스트리 `closeQuit`(0 백그라운드 유지, 1 완전히 끄기), 안내를 본 정도는 `closeTold`(1은 v18까지의 안내, 2는 v19의 안내). 바탕화면 보기가 끝나면 `order()`가 바로 한 번, 0.7초 뒤 한 번 더 자리를 맞춤(Windows가 창을 하나씩 되살려 가끔 밀렸음)
v18: 색 테마(`theme.h`, 레지스트리 `theme` 0~7, 0은 시스템), 투명도(레지스트리 `clear`, 0~70%), 큰 창의 현재 시각. 쉬는 동안에는 `paint(false, true)`로 시각 한 줄만 고친다. **큰 창의 순서는 Windows에 맡긴다.** v17까지는 켜거나 부른 뒤 8초가 지나면 맨 뒤로 보내고, 바탕화면이 앞 창이 되면(빈 바탕화면을 누르거나 창을 닫을 때도) 맨 위로 올렸다. 이제 `order()`는 [바탕화면 보기]로 바탕화면이 창을 덮은 동안에만 위로 올렸다가 원래 자리로 되돌린다. 글자색을 바꾸면 `test_core.cpp`가 모든 테마의 대비 4.5를 확인한다. 카드가 높아져 v17까지 저장된 크기는 `loadPos`가 높이만 늘려 읽는다(레지스트리 `layout`). ZIP 안의 파일 날짜는 소스의 마지막 커밋 시각(한국 시간)
v17: 33종 테스트에서 나온 문제 수정. 시작할 때 `SetDefaultDllDirectories`로 DLL을 시스템 폴더에서만 찾음, 예비본 `record_backup.txt`, 기록 줄의 형식 검사, 저장 실패 알림, 글자 대비 4.5 이상(`test_app.cpp`가 확인하니 색을 바꿀 때 볼 것), exe 속성의 버전은 `build.sh`가 `APP_VERSION`에서 가져옴. 실제 Windows 시험은 `windows_e2e.ps1`(`.github/workflows/windows-test.yml`)
v16: 설정에 i 아이콘과 설명 풍선(`infoText`), 명언이 바뀌는 시간(레지스트리 `quoteMin`, 분, 기본값은 `core.h`의 `QUOTE_DEF`), 명언 칸의 안내, 메일로 의견 보내기(주소는 `dev.h`의 `DEV_MAIL`), 개발 기록에서 날짜 제거, 설정 창의 Tab 스크롤. 명언의 말한 사람 글자는 안내와 겹치지 않게 짧게 쓸 것(`test_app.cpp`가 확인). 결과는 `20261229_Drawing_Time_Test_Report_v7.md`
v15: 뗀 뒤 멈추기까지의 시간 설정(바로, 3초, 10초, 30초). 기존 사용자도 기본 10초가 된다. 첫 실행 안내의 연습은 떼는 신호를 확인하는 곳이라 늘 바로 멈춘다. 결과는 `20261229_Drawing_Time_Test_Report_v6.md`
v14: 문의 안내를 GitHub Issues로 바꾸고 겹치는 메뉴 3가지를 뺌. 작은 시간의 위치 다섯 칸은 화면에서만 없앴고, 레지스트리 `mini` 1~4가 저장된 사용자의 자리는 그대로 지킨다. 시험 추가: `data_e2e.sh`(이전, 오프라인, 장애 주입, 부하), `ui_e2e.sh`(키보드, 배율). 결과는 `20261229_Drawing_Time_Test_Report_v5.md`
v13: 켤 때 GitHub에서 최신 버전 확인(`update.h`). 릴리스 태그는 `v14`처럼 v와 숫자만 쓰고, 그래야 앱이 새 버전으로 알아본다. 시험은 `update_e2e.sh`. 라이선스를 GPLv3로 정함
v12: v11에서 생긴 작은 시간 창 가려짐 수정. 창 순서(GetWindow)를 보고 올릴지 정하지 말 것. 결과는 `20261227_Drawing_Time_Test_Report_v3.md`
v11: 최적화와 버그 4가지 수정. `paint(false)`는 초마다 바뀌는 곳만 그린다(그 범위 밖을 초마다 바꾸면 `rest` 비교에 넣을 것). 속도 비교는 `bench.sh`. 결과는 `20261226_Drawing_Time_Optimization_Report_v1.md`
v10: 아이콘을 시안 2번(스톱워치와 선)으로 교체(사용자 선택). 원본은 `src/icon/`. 7종 테스트 다시 통과
v9: 펜, 마우스, 둘 다 선택(레지스트리 `input` 0, 1, 2), 작은 창 자물쇠로 옮기기, 큰 창 버튼과 크기 조절, 새 아이콘. 결과는 `20261225_Drawing_Time_Test_Report_v2.md` 참고. 큰 창의 X는 숨기기이고 측정은 계속됨. `e2e.sh`의 `probe.c`는 반드시 `-mwindows`로 빌드(콘솔 창이 뜨면 그림판이 앞에서 밀려나 결과가 흔들림)

## 실제 Windows에서 본 것 (2026-12-24, 사용자 스크린샷, v3)
큰 창, 글꼴, 명언 표시

## 확인하지 못한 것
v5의 X 버튼과 작업 표시줄 버튼, v6의 설정 창, v7의 안내와 방송 화면에서 숨기기(OBS)의 실제 Windows 동작, 실제 펜 전부, 재부팅 후 자동 실행, Win+D 뒤 표시, 여러 배율의 모니터

## 명언
111개. 출처는 `src/QUOTES.md`. 번역은 직접 한 의역. 10분마다 교체(설정에서 30분, 1시간, 하루), 날마다 새로 섞고 한 바퀴 안에서는 겹치지 않음
