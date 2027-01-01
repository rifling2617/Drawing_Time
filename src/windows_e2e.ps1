# 실제 Windows에서 하는 시험. 사용: windows_e2e.ps1 -Out [빌드 폴더] -Part [app|order|data|security]
# 새로 빌드한 앱(out/new)과 공개된 v15, v17을 쓴다. 기록과 설정을 지우고 시작하므로 쓰던 PC가 아니라 시험용 Windows에서만 돌릴 것
param([string]$Out, [ValidateSet('app', 'order', 'data', 'security')][string]$Part)
if (-not $env:GITHUB_ACTIONS) { throw '시험용 Windows에서만 실행하세요. 이 시험은 앱의 기록과 설정을 지웁니다.' }
$ErrorActionPreference = 'Continue'; [Console]::OutputEncoding = [Text.Encoding]::UTF8; $script:Fails = 0
function ok($t, $v) { if ($v) { "PASS $t" } else { "FAIL $t"; $script:Fails++ } }
Add-Type @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class U {
  public delegate bool P(IntPtr h, IntPtr l);
  [DllImport("user32")] static extern bool EnumWindows(P p, IntPtr l); [DllImport("user32")] static extern bool EnumChildWindows(IntPtr w, P p, IntPtr l);
  [DllImport("user32")] public static extern bool IsWindowVisible(IntPtr h); [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p); [DllImport("user32")] static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y); [DllImport("user32")] public static extern void mouse_event(uint f, int x, int y, uint d, IntPtr e); [DllImport("user32")] public static extern void keybd_event(byte k, byte s, uint f, IntPtr e);
  [DllImport("user32")] public static extern int GetGuiResources(IntPtr p, int k); [DllImport("user32")] static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
  public struct R { public int L, T, Ri, B; }
  public static string Cls(IntPtr h) { var s = new StringBuilder(99); GetClassName(h, s, 99); return s.ToString(); }
  public static string Text(IntPtr h) { var s = new StringBuilder(999); GetWindowText(h, s, 999); return s.ToString(); }
  public static IntPtr Find(string c, uint pid = 0) { IntPtr f = IntPtr.Zero; EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (Cls(h) == c && (pid == 0 || p == pid)) { f = h; return false; } return true; }, IntPtr.Zero); return f; }
  [DllImport("user32")] public static extern bool AllowSetForegroundWindow(int p); [DllImport("user32")] public static extern IntPtr GetAncestor(IntPtr h, uint k); [DllImport("user32")] public static extern bool ShowWindow(IntPtr h, int n); [DllImport("user32")] static extern IntPtr GetTopWindow(IntPtr h); [DllImport("user32")] static extern IntPtr GetWindow(IntPtr h, uint k); [DllImport("user32")] static extern IntPtr WindowFromPoint(Pt p); struct Pt { public int X, Y; } [DllImport("user32")] static extern int GetWindowLong(IntPtr h, int i);
  public static int Rank(IntPtr w) { int n = 0; for (var h = GetTopWindow(IntPtr.Zero); h != IntPtr.Zero && h != w; h = GetWindow(h, 2)) n++; return n; }      // 앞에서부터 몇 번째 창인지
  public static IntPtr At(int x, int y) { Pt p; p.X = x; p.Y = y; return WindowFromPoint(p); } public static bool Top(IntPtr h) { return (GetWindowLong(h, -20) & 8) != 0; }
  public static List<string> All(uint pid) { var a = new List<string>(); EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid) { a.Add(Cls(h) + (IsWindowVisible(h) ? " 보임 " : " 숨김 ") + Text(h)); } return true; }, IntPtr.Zero); return a; }
  public static List<IntPtr> Wnds(uint pid) { var a = new List<IntPtr>(); EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid && Cls(h).StartsWith("DrawTime")) a.Add(h); return true; }, IntPtr.Zero); return a; }
  public static int[] Rect(IntPtr h) { R r; GetWindowRect(h, out r); return new[] { r.L, r.T, r.Ri, r.B }; }
  public static bool Alive(IntPtr h) { IntPtr r; return SendMessageTimeout(h, 0, IntPtr.Zero, IntPtr.Zero, 2, 5000, out r) != IntPtr.Zero; }
  public static void Key(byte k) { keybd_event(k, 0, 0, IntPtr.Zero); keybd_event(k, 0, 2, IntPtr.Zero); System.Threading.Thread.Sleep(120); }
  public static void Pull(int x, int y, int dx, int dy) { SetCursorPos(x, y); System.Threading.Thread.Sleep(200); mouse_event(2, 0, 0, 0, IntPtr.Zero); for (int i = 1; i <= 20; i++) { System.Threading.Thread.Sleep(20); SetCursorPos(x + dx * i / 20, y + dy * i / 20); } System.Threading.Thread.Sleep(100); mouse_event(4, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(400); }
  public static void Drag(int x, int y, int ms) { SetCursorPos(x, y); System.Threading.Thread.Sleep(80); mouse_event(2, 0, 0, 0, IntPtr.Zero); var t = Environment.TickCount64; int i = 0; while (Environment.TickCount64 - t < ms) { mouse_event(1, i % 80 < 40 ? 3 : -3, i % 20 < 10 ? 2 : -2, 0, IntPtr.Zero); i++; System.Threading.Thread.Sleep(8); } mouse_event(4, 0, 0, 0, IntPtr.Zero); }
  public static void Click(int x, int y) { SetCursorPos(x, y); System.Threading.Thread.Sleep(150); mouse_event(2, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(30); mouse_event(4, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(400); }
  [DllImport("advapi32", CharSet=CharSet.Unicode, SetLastError=true)] static extern bool LogonUser(string u, string d, string p, int t, int v, out IntPtr h);
  public static string As(string user, string pw, string file, bool write) { IntPtr h; if (!LogonUser(user, ".", pw, 2, 0, out h)) return "로그인 실패 " + Marshal.GetLastWin32Error(); using (var s = new Microsoft.Win32.SafeHandles.SafeAccessTokenHandle(h)) return System.Security.Principal.WindowsIdentity.RunImpersonated(s, () => { try { if (write) System.IO.File.AppendAllText(file, "x"); else System.IO.File.ReadAllText(file); return "됨"; } catch (UnauthorizedAccessException) { return "거부"; } catch (Exception e) { return e.GetType().Name; } }); }
  [DllImport("kernel32")] static extern bool QueryProcessCycleTime(IntPtr h, out ulong c); public static double Cyc(IntPtr h) { ulong c; QueryProcessCycleTime(h, out c); return c; }      // 짧게 여러 번 도는 앱은 TotalProcessorTime에 잡히지 않아 CPU 주기를 센다
  public static void Flood(int n) { for (int i = 0; i < n; i++) mouse_event(1, i % 2 == 0 ? 1 : -1, 0, 0, IntPtr.Zero); }
}
'@
if (-not ('U' -as [type])) { throw '시험 도구를 만들지 못했습니다' }      # 도구 없이 이어 가면 실패가 통과로 보일 수 있다
$Out = (Resolve-Path $Out).Path; $K = 'HKCU:\Software\DrawTime'; $D = "$env:LOCALAPPDATA\DrawTime"; $R = "$D\record.txt"; $T = Join-Path $env:RUNNER_TEMP 'dt'; mkdir -Force $T | Out-Null
function stopAll { Get-Process Drawing_Time, Drawing_Time_Demo -ErrorAction Ignore | Stop-Process -Force; Start-Sleep -Milliseconds 500 }
function fresh { stopAll; Remove-Item -Recurse -Force $D, $K -ErrorAction Ignore; New-Item -Force $K | Out-Null; mkdir -Force $D | Out-Null; reg_ guideDone 1; reg_ closeTold 2 }
function reg_($n, $v) { Set-ItemProperty $K $n $v -Type DWord }
function app($dir, $wait = 2500) { $p = Start-Process "$dir\Drawing_Time.exe" -PassThru; Start-Sleep -Milliseconds $wait; $p }
function sec { $d = (Get-Date).ToString('yyyy-MM-dd'); $l = Get-Content $R -ErrorAction Ignore | Where-Object { $_ -like "$d *" }; if ($l) { [int]($l -split ' ')[1] } else { 0 } }
$N = "$Out\new"; foreach ($v in 15, 17, 18) { Expand-Archive "$Out\v$v.zip" "$T\v$v" -Force }
"INFO $((Get-CimInstance Win32_OperatingSystem).Caption) $([Environment]::OSVersion.Version)"

if ($Part -eq 'app') {
'== Unit, Fuzz'
& "$Out\test_core.exe" | Select-String 'FAIL|실패'; ok 'Unit Test 전체' ($LASTEXITCODE -eq 0)
& "$Out\fuzz_core.exe"; ok 'Fuzz Test' ($LASTEXITCODE -eq 0)
'== Integration (실제 Windows API)'; fresh
Push-Location $T; $p = Start-Process "$Out\test_app.exe" -PassThru; $null = $p.Handle; [void]$p.WaitForExit(180000); Get-Content -Encoding utf8 test_app.txt | Select-String '^(FAIL|INFO|실패)|PASS' | ForEach-Object { "  $_" }; ok 'Integration Test 전체' ($p.HasExited -and $p.ExitCode -eq 0); Pop-Location

'== Smoke, E2E'; fresh
$p = app $N; $w = [U]::Find('DrawTime', $p.Id); ok '켜지고 큰 창이 보임' ($w -ne 0 -and [U]::IsWindowVisible($w)); [U]::All($p.Id) | ForEach-Object { "  INFO $_" }; ok '응답함' ([U]::Alive($w))
ok 'exe 속성의 버전이 앱 버전과 같음' ((Select-String -Path "$PSScriptRoot\about.h" 'APP_VERSION L"v(\d+)"').Matches[0].Groups[1].Value -eq ((Get-Item "$N\Drawing_Time.exe").VersionInfo.FileVersion -replace '^.*\.', '')); "  INFO 파일 버전 $((Get-Item "$N\Drawing_Time.exe").VersionInfo.FileVersion)"
stopAll; [void][U]::SetCursorPos(5, 400); function snap($q) { [U]::Key(0x12); [void][U]::SetForegroundWindow([U]::Find('Progman')); Start-Sleep 1; $b = [Drawing.Bitmap]::new($q[2] - $q[0], $q[3] - $q[1]); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($q[0], $q[1], 0, 0, $b.Size); $a = [int[]]::new(600); foreach ($i in 0..599) { $a[$i] = $b.GetPixel([int](($i % 20 + .5) * $b.Width / 20), [int](([Math]::Floor($i / 20) + .5) * $b.Height / 30)).ToArgb() }; , $a }; function unlike($a, $b) { @(0..599 | Where-Object { $a[$_] -ne $b[$_] }).Count }; Add-Type -AssemblyName System.Drawing      # 600곳의 색을 비교한다
$p = app $N 2500; $q = [U]::Rect([U]::Find('DrawTime', $p.Id)); $on = snap $q; stopAll; $off = snap $q; reg_ hideCapture 1; $p = app $N 2500; $hid = snap $q; $vis = [U]::IsWindowVisible([U]::Find('DrawTime', $p.Id)); $d1 = unlike $on $off; $d2 = unlike $hid $off; $told = [U]::All($p.Id) -match '^#32770 보임'; stopAll; $off2 = snap $q; $odd = @(0..599 | Where-Object { $hid[$_] -ne $off[$_] }); $d3 = @($odd | Where-Object { $hid[$_] -ne $off2[$_] }).Count; "  INFO 숨긴 동안 달랐던 줄: $(($odd | ForEach-Object { [Math]::Floor($_ / 20) } | Group-Object | ForEach-Object { "$($_.Name)번 $($_.Count)곳" }) -join ', '). 앱을 끈 뒤에도 다른 곳 $d3, 앱과 상관없이 바뀐 곳 $(unlike $off $off2)"; "  INFO 창이 없을 때와 다른 점: 보통 $d1, 숨기기 $d2(그중 검은 점 $(@($hid | Where-Object { ($_ -band 0xFFFFFF) -eq 0 }).Count), 보통 창과 다른 점 $(unlike $hid $on)), 위치 $($q -join ',')"; $set = (Get-ItemProperty $K).hideCapture; if ($set) { ok '방송 화면에서 숨기기: 화면 캡처에 큰 창이 나오지 않음' ($d1 -gt 300 -and $d2 -lt 20 -and $vis) } else { ok '방송 화면에서 숨기기를 지원하지 않는 Windows: 켜진 것으로 두지 않고 알림' ($d2 -gt 300 -and $vis -and $told); '  SKIP 이 Windows에서는 숨기기를 확인할 수 없음' }
}
if ($Part -eq 'order') {
'== 창 순서'
@'
#include <windows.h>
int WINAPI wWinMain(HINSTANCE i, HINSTANCE p, LPWSTR a, int n) { WNDCLASSW c = { 0 }; MSG m; (void)p; (void)n; c.lpfnWndProc = DefWindowProcW; c.hInstance = i; c.hbrBackground = (HBRUSH)6; c.lpszClassName = L"OrderTest"; RegisterClassW(&c); CreateWindowW(L"OrderTest", a, WS_OVERLAPPEDWINDOW | WS_VISIBLE, _wtoi(a), 30, 420, 500, 0, 0, i, 0); while (GetMessageW(&m, 0, 0, 0) > 0) DispatchMessageW(&m); return 0; }
'@ | Set-Content "$T\win.c"; & C:\mingw64\bin\gcc.exe -municode -mwindows -o "$T\win.exe" "$T\win.c"
function form($x) { $f = Start-Process "$T\win.exe" "$x" -PassThru; Start-Sleep 2; $script:forms += @($f); [U]::Find('OrderTest', $f.Id) }
function desktop { $sh.ToggleDesktop(); Start-Sleep 2 }
$sh = New-Object -ComObject Shell.Application; $wa = [U]::Rect([U]::Find('Progman')); "  INFO 바탕화면 $($wa -join ',')"; $right = $wa[2] - 300
foreach ($i in 1..10) { $h = [U]::At(300, $wa[3] - 150); if ([U]::Cls($h) -in 'SysListView32', 'Progman', 'WorkerW', 'SHELLDLL_DefView') { break }; $fg = [U]::GetAncestor($h, 2); "  INFO 바탕화면을 가린 창을 최소화: $([U]::Cls($fg))"; [void][U]::ShowWindow($fg, 6); Start-Sleep 1 }
$A = form $right; $B = form ($right - 160); "  INFO 시험용 창 $A $B, 보임 $([U]::IsWindowVisible($A)) $([U]::IsWindowVisible($B)), 순서 A $([U]::Rank($A)) B $([U]::Rank($B)), 클릭할 곳의 창 $([U]::At(($right - 145), 510))"
foreach ($v in 'v17', 'new') { $new = $v -eq 'new'; $say = { param($t, $x) if ($new) { ok $t $x } else { "  INFO v17: $(if ($x) { '정상' } else { '문제 재현' }) - $t" } }      # 공개된 v17에서는 문제가 재현되는지만 적는다
    fresh; $p = app $(if ($new) { $N } else { "$T\v17" }) 3000; $w = [U]::Find('DrawTime', $p.Id); $q = [U]::Rect($w); $tx = $q[0] + 130; $ty = $q[1] + 34      # 큰 창의 이름 줄
    & $say '켠 뒤 12초 동안 그대로 두어도 순서가 바뀌지 않음' $(& { $r0 = [U]::Rank($w) -lt [U]::Rank($A); Start-Sleep 12; $r0 -and [U]::Rank($w) -lt [U]::Rank($A) })
    [U]::Click($tx, $ty); & $say '큰 창을 누르면 앞으로 옴' ([U]::Rank($w) -lt [U]::Rank($A) -and [U]::Rank($w) -lt [U]::Rank($B)); $a0 = [U]::Rect($A); $b0 = [U]::Rect($B); [U]::Click($b0[0] + 15, $b0[3] - 20); & $say '다른 창을 누르면 그 창만 앞으로 옴' ([U]::Rank($B) -lt [U]::Rank($w) -and [U]::Rank($w) -lt [U]::Rank($A))
    $dx = 300; $dy = $wa[3] - 150; $c = [U]::Cls([U]::At($dx, $dy)); [U]::Click($dx, $dy); Start-Sleep 1; "  INFO 빈 바탕화면을 누름: $c, 앞 창 $([U]::Cls([U]::GetForegroundWindow()))"; & $say '빈 바탕화면을 눌러도 순서가 바뀌지 않음' ([U]::Rank($B) -lt [U]::Rank($w) -and [U]::Rank($w) -lt [U]::Rank($A) -and -not [U]::Top($w))
    [U]::Click($b0[0] + 15, $b0[3] - 20); Start-Sleep 1; desktop; "  INFO 바탕화면 보기: 앞 창 $([U]::Cls([U]::GetForegroundWindow())), 큰 창 맨 위 $([U]::Top($w)), 그 자리의 창 $([U]::Cls([U]::At($tx, $ty)))"; & $say '[바탕화면 보기]에서도 큰 창이 보임' ([U]::At($tx, $ty) -eq $w)
    desktop; "  INFO 되돌림: 앞 창 $([U]::Cls([U]::GetForegroundWindow())) $([U]::Text([U]::GetForegroundWindow())), 순서 B $([U]::Rank($B)) 큰 창 $([U]::Rank($w)) A $([U]::Rank($A))"; & $say '끝나면 원래 순서로 돌아옴' ([U]::Rank($B) -lt [U]::Rank($w) -and [U]::Rank($w) -lt [U]::Rank($A) -and -not [U]::Top($w))
    if ($new) { $good = 0; foreach ($i in 1..8) { [U]::Click($b0[0] + 15, $b0[3] - 20); Start-Sleep 1; desktop; desktop; if ([U]::Rank($B) -lt [U]::Rank($w) -and [U]::Rank($w) -lt [U]::Rank($A)) { $good++ } else { "  INFO ${i}번째: B $([U]::Rank($B)) 큰 창 $([U]::Rank($w)) A $([U]::Rank($A))" } }; ok "바탕화면 보기를 8번 되풀이해도 원래 순서로 돌아옴($good/8)" ($good -eq 8) }
    [U]::Click($b0[0] + 15, $b0[3] - 20); [U]::Click(700, $wa[3] - 12); Start-Sleep -Milliseconds 300; "  INFO 작업 표시줄을 누름: 앞 창 $([U]::Cls([U]::GetForegroundWindow()))"; $allow = [U]::AllowSetForegroundWindow($p.Id); [void][U]::PostMessage($w, 0x8001, [IntPtr]0, [IntPtr]0x0202); Start-Sleep 1; "  INFO 아이콘을 누른 뒤: 권한 $allow, 앞 창 $([U]::Cls([U]::GetForegroundWindow()))"; & $say '알림 영역의 아이콘을 누르면 앞으로 오고 맨 위 창은 아님' ([U]::Rank($w) -lt [U]::Rank($B) -and -not [U]::Top($w)); Start-Sleep 10; & $say '부르고 10초가 지나도 뒤로 가지 않음' ([U]::Rank($w) -lt [U]::Rank($B)); [U]::Click($b0[0] + 15, $b0[3] - 20); & $say '부른 뒤에도 다른 창을 누르면 그 창이 앞으로 옴' ([U]::Rank($B) -lt [U]::Rank($w))
    Start-Process $(if ($new) { "$N\Drawing_Time.exe" } else { "$T\v17\Drawing_Time.exe" }); Start-Sleep 3; & $say '한 번 더 실행하면 켜져 있던 창이 앞으로 옴' ([U]::Rank($w) -lt [U]::Rank($B)); "  INFO 앞 창 $([U]::Cls([U]::GetForegroundWindow()))"; [U]::Click($b0[0] + 15, $b0[3] - 20); & $say '그 뒤에도 다른 창을 누르면 그 창이 앞으로 옴' ([U]::Rank($B) -lt [U]::Rank($w)) }
$forms | Stop-Process -Force
}
if ($Part -ne 'order') {
'== 그림 프로그램 준비'; fresh; reg_ input 1; reg_ idle 0; $p = app $N; $paint = Get-Command mspaint -ErrorAction Ignore
$canvas = $null
if ($paint) { Start-Process mspaint; Start-Sleep 6; $c = Get-Process mspaint -ErrorAction Ignore | Select-Object -First 1; if ($c) { $canvas = $c.MainWindowHandle } }
if (-not $canvas) { '  INFO 그림판이 없는 Windows라 이름이 mspaint.exe인 시험용 창을 씀'
    @'
Add-Type -AssemblyName System.Windows.Forms; $f = New-Object Windows.Forms.Form; $f.Text = 'Canvas'; $f.StartPosition = 'Manual'; $f.Left = 50; $f.Top = 50; $f.Width = 500; $f.Height = 450; [Windows.Forms.Application]::Run($f)
'@ | Set-Content "$T\c.ps1"; Copy-Item "$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe" "$T\mspaint.exe"; $c = Start-Process "$T\mspaint.exe" "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File $T\c.ps1" -PassThru; Start-Sleep 6
    $canvas = [IntPtr]::Zero; foreach ($i in 1..10) { $c.Refresh(); if ($c.MainWindowHandle -ne 0) { $canvas = $c.MainWindowHandle; break }; Start-Sleep 1 } }
function front { [U]::Key(0x12); [void][U]::SetForegroundWindow($canvas); Start-Sleep -Milliseconds 700 }
front; $q = [U]::Rect($canvas); $cx = [int](($q[0] + $q[2]) / 2); $cy = [int](($q[1] + $q[3]) / 2); "  INFO 캔버스 $($q -join ',') 앞 창 $([U]::Cls([U]::GetForegroundWindow()))"
if ($Part -eq 'app') {
'== E2E'
$a = sec; [U]::Drag($cx, $cy, 4000); Start-Sleep 11; $b = sec; ok "그림 프로그램에서 4초 그으면 3~5초 저장됨($a > $b)" ($b - $a -ge 3 -and $b - $a -le 5)
$m = [U]::Find('DrawTimeMini', $p.Id); ok '그리는 동안 작은 시간이 뜸' ([U]::IsWindowVisible($m))
$lk = [U]::Rect([U]::Find('DrawTimeX', $p.Id)); [U]::Click($lk[0] + 12, $lk[1] + 13); Start-Sleep -Milliseconds 500; $r0 = [U]::Rect($m); [U]::Pull($r0[0] + 50, $r0[1] + 14, -150, 220); $r1 = [U]::Rect($m); ok "자물쇠를 풀고 끌면 작은 시간이 따라 옴($($r0[0]),$($r0[1]) > $($r1[0]),$($r1[1]))" ($r1[0] -eq $r0[0] - 150 -and $r1[1] -eq $r0[1] + 220 -and (Get-ItemProperty $K).miniX -eq $r1[0])
$lk = [U]::Rect([U]::Find('DrawTimeX', $p.Id)); [U]::Click($lk[0] + 12, $lk[1] + 13); Start-Sleep -Milliseconds 500; [U]::Pull($r1[0] + 50, $r1[1] + 14, 100, 60); $r2 = [U]::Rect($m); ok '다시 고정하면 끌리지 않고, 누르면 아래 그림 프로그램에 닿음' (($r2 -join ',') -eq ($r1 -join ',') -and [U]::GetAncestor([U]::At($r1[0] + 50, $r1[1] + 14), 2) -eq $canvas)
$w = [U]::Find('DrawTime', $p.Id); [void][U]::PostMessage($w, 0x8001, [IntPtr]0, [IntPtr]0x0202); Start-Sleep 1; $q0 = [U]::Rect($w); [U]::Pull($q0[0] + 130, $q0[1] + 34, -80, 30); $q1 = [U]::Rect($w); ok '이름 줄을 끌면 큰 창이 따라 옴' ($q1[0] -eq $q0[0] - 80 -and $q1[1] -eq $q0[1] + 30); [U]::Pull($q1[0] + 21, $q1[1] + 300, -60, 0); $q2 = [U]::Rect($w); ok "왼쪽 가장자리를 끌면 넓어지고 오른쪽은 제자리($($q1 -join ',') > $($q2 -join ','))" ($q2[0] -eq $q1[0] - 60 -and $q2[2] -eq $q1[2]); [U]::Pull($q2[0] + 21, $q2[1] + 300, 60, 0); [U]::Pull($q1[0] + 130, $q1[1] + 34, 80, -30); front
ok '레지스트리 자동 실행을 저절로 등록하지 않음' (-not (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' DrawTime -ErrorAction Ignore))

'== X 단추'
function pressX { $w = [U]::Find('DrawTime', $p.Id); [void][U]::PostMessage($w, 0x8001, [IntPtr]0, [IntPtr]0x0202); Start-Sleep 1; $q = [U]::Rect($w); $s = ($q[2] - $q[0]) / 360; [U]::Click($q[2] - [int](49 * $s), $q[1] + [int](41 * $s)); Start-Sleep 2; $p.Refresh() }
pressX; $w = [U]::Find('DrawTime', $p.Id); ok '기본: X를 누르면 창만 숨고 계속 실행됨' (-not $p.HasExited -and $w -ne 0 -and -not [U]::IsWindowVisible($w))
front; $a = sec; [U]::Drag($cx, $cy, 3000); Start-Sleep 11; $b = sec; ok "창을 닫은 뒤에도 시간을 잼($a > $b)" ($b - $a -ge 2)
reg_ closeQuit 1; [void][U]::PostMessage($w, 0x8001, [IntPtr]0, [IntPtr]0x0202); Start-Sleep 11; front; $a = sec; [U]::Drag($cx, $cy, 3000); pressX; $b = sec; ok "완전히 끄기: X를 누르면 프로그램이 꺼지고 방금 그린 시간까지 저장됨($a > $b)" ($p.HasExited -and $b - $a -ge 2 -and $b - $a -le 4)
reg_ closeQuit 0; reg_ closeTold 1; $p = app $N; pressX; $told = @([U]::All($p.Id) -match '^#32770 보임').Count; ok '이전 안내를 본 사람에게도 X의 안내가 한 번 나옴' ($told -eq 1 -and (Get-ItemProperty $K).closeTold -eq 2); [U]::Key(0x0D); Start-Sleep 1; $p.Refresh(); ok '안내를 닫으면 창만 숨고 계속 실행됨' (-not $p.HasExited -and -not [U]::IsWindowVisible([U]::Find('DrawTime', $p.Id)))
pressX; ok '안내는 두 번 나오지 않음' (@([U]::All($p.Id) -match '^#32770 보임').Count -eq 0); stopAll; $p = app $N; front

'== Abuse Case'
$dt = (Get-Date).ToString('yyyy-MM-dd'); 1..8 | ForEach-Object { Start-Process "$N\Drawing_Time.exe" }; Start-Sleep 4; ok '여러 번 동시에 켜도 하나만 남음' (@(Get-Process Drawing_Time).Count -eq 1)
$a = sec; front; [U]::SetCursorPos($cx, $cy) | Out-Null; $s = [Diagnostics.Stopwatch]::StartNew(); [U]::Flood(60000); "  INFO 마우스 신호 6만 개 $($s.ElapsedMilliseconds)ms"; Start-Sleep 3; $p = Get-Process Drawing_Time; $w = [U]::Find('DrawTime', $p.Id); ok '신호를 연타해도 멈추지 않음' ([U]::Alive($w)); Start-Sleep 9; ok '누르지 않은 움직임은 세지 않음' ((sec) -eq $a)
$rnd = [Random]::new(7); $hs = [U]::Wnds($p.Id); foreach ($i in 1..4000) { $msg = (0x8001, 0x8002, 0x8003, 0x0200, 0x0201, 0x0202, 0x001A, 0x007E, 0x0100, 0x0215)[$rnd.Next(10)]; if ($msg -eq 0x8001) { $l = $rnd.Next(0x300, 0x400); if ($l -in 0x0405, 0x0205) { continue } } else { $l = $rnd.Next() }; if ($msg -in 0x0202, 0x0201) { $l = 0x7000700 }; [void][U]::PostMessage($hs[$rnd.Next($hs.Count)], $msg, [IntPtr]$rnd.Next(), [IntPtr]$l) }
Start-Sleep 5; $p.Refresh(); ok '밖에서 이상한 창 메시지 4천 개를 보내도 살아 있음' (-not $p.HasExited -and [U]::Alive($w)); Get-Process msedge, chrome -ErrorAction Ignore | Stop-Process -Force -ErrorAction Ignore
}

if ($Part -eq 'data') {
'== Fault Injection, Concurrency, Recovery'
fresh; reg_ input 1; reg_ idle 0; "2024-02-29 3600`n2026-12-01 7200`n" | Set-Content -NoNewline $R; $bad = 0
foreach ($i in 1..12) { $p = app $N 1500; front; [U]::Drag($cx, $cy, 400 + $i * 90); Stop-Process $p -Force; Start-Sleep -Milliseconds 300; $x = Get-Content $R; if ($x[0] -ne '2024-02-29 3600' -or $x[1] -ne '2026-12-01 7200' -or ($x | Where-Object { $_ -notmatch '^\d{4}-\d\d-\d\d \d+$' })) { $bad++ } }; ok '그리는 중에 12번 강제로 꺼도 기록이 온전함' ($bad -eq 0)
$a = sec; $p = app $N 1500; front; $h = [IO.File]::Open($R, 'Open', 'Read', 'Read'); [U]::Drag($cx, $cy, 3000); Start-Sleep 11; $mid = sec; $h.Close(); Start-Sleep 11; $b = sec; ok "다른 프로그램이 기록을 잡고 있다 놓으면 밀린 시간까지 저장($a, $mid, $b)" ($mid -eq $a -and $b -ge $a + 2)
stopAll; Set-ItemProperty $R IsReadOnly $true; $p = app $N; front; [U]::Drag($cx, $cy, 2500); Start-Sleep 12; $w = [U]::Find('DrawTime', $p.Id); ok '읽기 전용 기록이어도 앱이 계속 돎' ([U]::Alive($w)); "  INFO 창 이름: $([U]::Text($w))"; Set-ItemProperty $R IsReadOnly $false; stopAll
$x = Get-Content $R -Raw; [IO.File]::WriteAllBytes($R, [byte[]]::new(64)); $p = app $N; ok '0으로 채워진 기록은 원본을 따로 남기고 예비본에서 바로 되살림' ((Test-Path "$D\record_damaged.txt") -and (Get-Content $R -Raw) -eq $x); stopAll
Get-ChildItem $D | ForEach-Object { "  INFO 기록 폴더: $($_.Name) $($_.Length)" }

'== Migration (공개된 v15, v17, v18에서)'
foreach ($v in 15, 17, 18) { fresh; reg_ input 1; reg_ quoteMin 30; reg_ idle 3; Set-ItemProperty $K apps 'my paint.exe|b.exe'; "2024-02-29 3600`n2025-12-31 7261`n" | Set-Content -NoNewline $R; $o = app "$T\v$v"; $s0 = Get-Item $K | Select-Object -Expand Property | Sort-Object; $v0 = $s0 | Where-Object { $_ -ne 'updateTold' } | ForEach-Object { "$_=$((Get-ItemProperty $K).$_)" }
    $n_ = app $N 4000; $o.Refresh(); ok "v$v 위에 켜면 이전 것을 끝내고 이어받음" ($o.HasExited -and -not $n_.HasExited); $v1 = Get-Item $K | Select-Object -Expand Property | Sort-Object | Where-Object { $_ -ne 'updateTold' } | ForEach-Object { "$_=$((Get-ItemProperty $K).$_)" }; ok "v$v 설정 그대로" (($v0 -join ';') -eq ($v1 -join ';')); ok "v$v 기록 그대로" ((Get-Content $R -Raw) -eq "2024-02-29 3600`n2025-12-31 7261`n") }

'== 업데이트 확인 (실제 GitHub, 한 번씩)'
fresh; $p = app "$T\v15" 9000; $u = (Get-ItemProperty $K).updateTold; "  INFO v15가 알린 버전: $u"; if ($u) { ok 'v15가 실제 GitHub에서 새 버전을 알아봄' ($u -ge 16) } else { '  SKIP 공용 IP 한도 때문에 답을 못 받았을 수 있음' }
fresh; $p = app $N 9000; ok '지금 버전에서는 알리지 않음' (-not (Get-ItemProperty $K).updateTold); ok 'TCP, UDP로 듣는 포트가 없음' (-not (Get-NetTCPConnection -OwningProcess $p.Id -State Listen -ErrorAction Ignore) -and -not (Get-NetUDPEndpoint -OwningProcess $p.Id -ErrorAction Ignore))
foreach ($round in 1..5) { fresh; Get-Process msedge, chrome, iexplore -ErrorAction Ignore | Stop-Process -Force; $p = app "$Out\v1" 9000; if ((Get-ItemProperty $K).updateTold) { $q = [U]::Rect([U]::Find('DrawTime', $p.Id)); Get-Process mspaint -ErrorAction Ignore | Out-Null; [U]::Click($q[0] + 70, $q[1] + 41); foreach ($i in 1..30) { Start-Sleep 1; $b = @(Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -like '*github.com/rifling2617/Drawing_Time/releases/latest*' }); if ($b) { break } }; "  INFO 누른 뒤 ${i}초(${round}번째)"; ok "새 버전 단추를 누르면 브라우저가 공식 다운로드 페이지를 엶($($b[0].Name))" ($b.Count -ge 1); Get-Process msedge, chrome, iexplore, firefox -ErrorAction Ignore | Stop-Process -Force } else { '  SKIP GitHub의 답을 받지 못함' } }
New-NetFirewallRule -DisplayName dt -Direction Outbound -Program "$N\Drawing_Time.exe" -Action Block | Out-Null; fresh; reg_ input 1; reg_ idle 0; $p = app $N; front; [U]::Drag($cx, $cy, 2500); Start-Sleep 11; ok '인터넷이 막혀도 재고 저장함' ((sec) -ge 2); Remove-NetFirewallRule -DisplayName dt
}

if ($Part -eq 'security') {
'== DLL 끼워 넣기 (모의 공격)'
fresh; $p = app $N 5000; $mods = Get-Process -Id $p.Id | Select-Object -Expand Modules | ForEach-Object ModuleName; stopAll
$known = (Get-Item 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\KnownDLLs').Property | ForEach-Object { (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\KnownDLLs').$_ }
$try = @($mods + 'version.dll', 'hid.dll', 'winhttp.dll', 'uxtheme.dll', 'dwmapi.dll', 'cryptbase.dll', 'textshaping.dll', 'propsys.dll', 'profapi.dll', 'windowscodecs.dll', 'mspaint.exe' | Where-Object { $_ -notlike '*.exe' } | ForEach-Object { $_.ToLower() } | Sort-Object -Unique | Where-Object { $_ -notin ($known | ForEach-Object { $_.ToLower() }) -and $_ -ne 'ntdll.dll' })
"  INFO 시도한 DLL $($try.Count)개"; $e = "$T\plant"; mkdir -Force $e | Out-Null; @'
#include <windows.h>
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) { char b[600], n[300]; (void)p; if (r == DLL_PROCESS_ATTACH) { char *s; GetModuleFileNameA(h, n, 300); s = strrchr(n, '\\'); wsprintfA(b, "C:\\planted_%s", s ? s + 1 : n); CloseHandle(CreateFileA(b, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0)); } return TRUE; }
'@ | Set-Content "$T\evil.c"; & C:\mingw64\bin\gcc.exe -shared -o "$T\evil.dll" "$T\evil.c" -luser32; Copy-Item "$N\Drawing_Time.exe" $e
foreach ($m in $try) { Get-ChildItem $e -Filter *.dll | Remove-Item -Force; Copy-Item "$T\evil.dll" "$e\$m"; Remove-Item "C:\planted_*" -ErrorAction Ignore; $q = Start-Process "$e\Drawing_Time.exe" -WorkingDirectory $e -PassThru; Start-Sleep -Milliseconds 1800; if (Test-Path "C:\planted_*") { $hit += @($m) }; stopAll; Get-Process WerFault -ErrorAction Ignore | Stop-Process -Force }
ok "실행 파일 옆의 가짜 DLL을 하나도 불러오지 않음 [$($hit -join ', ')]" (-not $hit)

'== 다른 계정, Defender'
fresh; $p = app $N; stopAll; "2026-12-01 1" | Set-Content $R; $pw = 'aA1!' + [Guid]::NewGuid().ToString('N').Substring(0, 9); <# 14자를 넘으면 net user가 되묻는다 #> net user dtother $pw /add | Out-Null; $open = "$env:PUBLIC\dt.txt"; 'x' | Set-Content $open
$a = [U]::As('dtother', $pw, $open, $false); $b = [U]::As('dtother', $pw, $R, $false); $c = [U]::As('dtother', $pw, $R, $true); ok "다른 Windows 계정은 기록을 읽지도 고치지도 못함(공용 파일 읽기 $a, 기록 읽기 $b, 쓰기 $c)" ($a -eq '됨' -and $b -eq '거부' -and $c -eq '거부' -and (Get-Content $R -Raw).Trim() -eq '2026-12-01 1'); net user dtother /delete | Out-Null
$mp = Get-ChildItem 'C:\ProgramData\Microsoft\Windows Defender\Platform\*\MpCmdRun.exe', 'C:\Program Files\Windows Defender\MpCmdRun.exe' -ErrorAction Ignore | Select-Object -First 1; $st = Get-MpComputerStatus -ErrorAction Ignore; "  INFO Defender $($st.AMEngineVersion) 정의 $($st.AntivirusSignatureVersion) 서비스 $($st.AMServiceEnabled)"
$ex = try { @((Get-MpPreference -ErrorAction Stop).ExclusionPath) } catch { @() }; $ex | Where-Object { $_ } | ForEach-Object { Remove-MpPreference -ExclusionPath $_ -ErrorAction Ignore }      # 시험용 PC는 드라이브 전체가 검사에서 빠져 있다
if ($mp) { foreach ($f in (Resolve-Path "$N\Drawing_Time.exe").Path, (Resolve-Path "$Out\v17.zip").Path, (Resolve-Path "$T\v17\Drawing_Time.exe").Path) { $o = & $mp -Scan -ScanType 3 -File $f -DisableRemediation 2>&1; "  INFO Defender $(Split-Path $f -Leaf): 코드 $LASTEXITCODE, $($o | Select-Object -Last 1)" } }

'== Performance'
fresh; $s = [Diagnostics.Stopwatch]::StartNew(); $p = Start-Process "$N\Drawing_Time.exe" -PassThru; while ([U]::Find('DrawTime', $p.Id) -eq 0 -or -not [U]::IsWindowVisible([U]::Find('DrawTime', $p.Id))) { Start-Sleep -Milliseconds 5; if ($s.ElapsedMilliseconds -gt 20000) { break } }; "  INFO 켜는 시간 $($s.ElapsedMilliseconds)ms"; Start-Sleep 12
$mhz = (Get-CimInstance Win32_Processor | Select-Object -First 1).MaxClockSpeed; function cpu($c, $ms) { [Math]::Round(([U]::Cyc($p.Handle) - $c) / ($mhz * 1000 * $ms) * 100, 2) }
$c0 = [U]::Cyc($p.Handle); $g0 = [U]::GetGuiResources($p.Handle, 0); Start-Sleep 20; $cpu = cpu $c0 20000; $p.Refresh(); "  INFO 쉬는 중 CPU $cpu%(코어 1개 기준, 주기로 계산), 메모리 $([Math]::Round($p.PrivateMemorySize64 / 1MB, 1))MB, GDI $g0"; ok '쉬는 중 CPU 3% 미만(0이면 측정 실패)' ($cpu -gt 0 -and $cpu -lt 3)
reg_ input 1; stopAll; $p = app $N 3000; front; $c0 = [U]::Cyc($p.Handle); $s = [Diagnostics.Stopwatch]::StartNew(); [U]::Drag($cx, $cy, 10000); $cpu = cpu $c0 $s.ElapsedMilliseconds; "  INFO 그리는 중 CPU $cpu%"; ok '그리는 중 CPU 10% 미만(0이면 측정 실패)' ($cpu -gt 0 -and $cpu -lt 10); ok 'GDI 객체가 늘어나지 않음' ([U]::GetGuiResources($p.Handle, 0) -lt 200)
}
}
stopAll; Stop-Process -Name mspaint -Force -ErrorAction Ignore; "실패 $script:Fails"; exit $script:Fails
