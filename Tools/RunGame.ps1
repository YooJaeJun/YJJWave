# 게임을 창 모드로 띄워 오토파일럿(또는 벤치마크)을 돌리고, 로그 요약과 스크린샷을 남긴다.
#   powershell -File Tools/RunGame.ps1                      # 봇이 90초(게임 시간) 플레이
#   powershell -File Tools/RunGame.ps1 -Bench 5000 -Time 30 # 편마다 5000마리 깔고 30초 맞붙임 (성능 측정)
#   powershell -File Tools/RunGame.ps1 -Fast -Stage 3 -Time 60 -ShotInterval 5   # 화면 확인: 기다리지 않고 계산되는 대로
#   powershell -File Tools/RunGame.ps1 -NoDraw -Fresh -Time 1500                 # 규칙·밸런스 확인: 화면 없이 가장 빠르게 (여럿을 동시에 띄워도 된다, -Tag 를 다르게)
# -Fast 와 -NoDraw 에서는 프레임 시간(fps)이 뜻이 없다. 성능은 -Bench 로만 잰다.
# 스크린샷: Saved/Screenshots/Play_*.png, 로그: Saved/Logs/RunGame.log
param(
    [string]$EngineDir = "D:\source\repos\UnrealEngine\Engine",
    [int]$Bench = 0,
    [double]$Time = 90,
    [double]$Speed = 1,
    [double]$ShotInterval = 15,
    [int]$ResX = 1920,
    [int]$ResY = 1080,
    [string]$Lang = "",
    [string]$Tag = "",
    # 추가 콘솔 명령 (쉼표로). 예: -Exec "stat RHI, stat unit"
    [string]$Exec = "",
    # 오토파일럿 전용 저장 슬롯(AutoPilot.sav)을 지우고 처음부터 (영혼·특성·깬 스테이지 0)
    [switch]$Fresh,
    # 한 프레임 = 게임 1/30초로 못 박고 기다리지 않는다 (메뉴·대사·결과 창 대기도 함께 빨라진다)
    [switch]$Fast,
    # -Fast 에 더해 화면도 그리지 않는다 (사진 없음)
    [switch]$NoDraw,
    # 봇이 시작할 스테이지 (1부터, 0이면 진행한 곳)
    [int]$Stage = 0,
    # 난수 씨앗 (0이면 매번 다르게)
    [int]$Seed = 0,
    # 이만큼(실제 초) 안에 안 끝나면 끈다 (0이면 알아서)
    [int]$Limit = 0,
    # 게임 창을 띄운다 (보조 모니터가 있으면 거기에). 기본은 창 없이 화면 밖에서 그린다: 사진은 똑같이 남고 사용자를 방해하지 않는다
    [switch]$Show,
    # 소리를 켠다 (기본은 -NoSound)
    [switch]$Sound
)

$ProjectDir = Resolve-Path (Join-Path $PSScriptRoot "..")
$Project = Join-Path $ProjectDir "YJJWave.uproject"
$Editor = Join-Path $EngineDir "Binaries\Win64\UnrealEditor.exe"
$Log = Join-Path $ProjectDir "Saved\Logs\RunGame$Tag.log"

if ($NoDraw) { $Fast = $true }
if (-not $NoDraw) { Remove-Item (Join-Path $ProjectDir "Saved\Screenshots\Play_*.png") -ErrorAction SilentlyContinue }
# 늘 사본으로 돌린다: 실제 진행(YJJWave.sav)도, 봇이 진행해 둔 저장(AutoPilot.sav)도 바뀌지 않는다. -Fresh 면 빈 저장
$Slot = "AutoPilot_Run$Tag"
$Saves = Join-Path $ProjectDir "Saved\SaveGames"
# 예비 저장과 랭킹도 함께 지운다 (남아 있으면 빈 저장에서 시작하지 못한다)
$SlotFiles = "", "_Backup", "_Ranking" | ForEach-Object { Join-Path $Saves "$Slot$_.sav" }
Remove-Item $SlotFiles -ErrorAction SilentlyContinue
if (-not $Fresh -and (Test-Path (Join-Path $Saves "AutoPilot.sav"))) { Copy-Item (Join-Path $Saves "AutoPilot.sav") (Join-Path $Saves "$Slot.sav") }

$AllExec = "yjj.AutoPlay 1, yjj.AutoPlayTime $Time, yjj.AutoPlaySpeed $Speed, yjj.ShotInterval $ShotInterval, yjj.Bench $Bench, t.MaxFPS 0, r.VSync 0"
if ($Stage -gt 0) { $AllExec += ", yjj.TestStage $Stage" }
if ($Exec) { $AllExec += ", $Exec" }
$GameArgs = @(
    "`"$Project`"", "-game", "-windowed", "-ResX=$ResX", "-ResY=$ResY", "-nosplash", "-unattended", "-Multiprocess", "-YJJSave=$Slot",
    "-ExecCmds=`"$AllExec`"", "-abslog=`"$Log`""
)
if ($Lang) { $GameArgs += "-yjjlang=$Lang" }
if ($Show -and -not $NoDraw) {
    Add-Type -AssemblyName System.Windows.Forms
    $Screen = [System.Windows.Forms.Screen]::AllScreens | Sort-Object Primary | Select-Object -First 1
    $GameArgs += @("-WinX=$($Screen.Bounds.X)", "-WinY=$($Screen.Bounds.Y)")
} else { $GameArgs += "-RenderOffScreen" }
if ($Seed -ne 0) { $GameArgs += "-YJJSeed=$Seed" }
if ($Fast) { $GameArgs += @("-benchmark", "-fps=30") }
if ($NoDraw) { $GameArgs += "-nullrhi" }
if (-not $Sound) { $GameArgs += "-NoSound" }

# -Multiprocess: 켤 때마다 cmd 창으로 Build.bat 을 부르는 SDK 확인을 건너뛴다 (그 창이 사용자를 가리고, 시작도 3~10초 늦다)
$Process = Start-Process -FilePath $Editor -ArgumentList $GameArgs -PassThru
# 벤치 말고는 뒤에서 조용히: 사용자가 쓰는 프로그램에 CPU 를 먼저 내준다
if ($Bench -eq 0) { $Process.PriorityClass = "BelowNormal" }
if ($Limit -le 0) { $Limit = if ($Fast) { 240 } else { [int](($Time / [Math]::Max($Speed, 0.1)) * 3 + 180) } }
if (-not $Process.WaitForExit($Limit * 1000)) {
    Write-Host "Timed out ($Limit s)"
    # 바로 죽이면 프로세스가 dll 을 잡은 채 남는 일이 있어, 먼저 창을 닫아 본다
    $Process.CloseMainWindow() | Out-Null
    if (-not $Process.WaitForExit(15000)) { & taskkill /F /T /PID $Process.Id | Out-Null }
}
Remove-Item $SlotFiles -ErrorAction SilentlyContinue

Select-String -Path $Log -Encoding UTF8 -Pattern "\[Audio\]|\[AutoPilot\]|\[Save\]|\[Battle\] 스테이지|\[Bench\]|\[Run\] 시작|\[Data\]|\[Art\]|Error:|Ensure condition failed|Fatal|\[Battle\] 성벽" | ForEach-Object { $_.Line }
if (-not $NoDraw) { Get-ChildItem (Join-Path $ProjectDir "Saved\Screenshots\Play_*.png") -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName } }
