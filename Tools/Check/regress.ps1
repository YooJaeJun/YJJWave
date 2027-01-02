# 회귀 검사: 고칠 때마다 한 번 돌린다. 결과는 맨 끝 한 줄 (통과/실패) + Saved/Regress/History.csv 에 한 줄씩 쌓인다.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1            # 빌드 + 세 스테이지 봇 + 벤치
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1 -NoBuild   # 이미 빌드했으면
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1 -NoBench   # 벤치 빼고 (빠르게)
# 실패 = 빌드 실패 · 에러/튕김 · 봇이 끝까지 못 감 · 벤치 fps 하한 아래. 난이도가 목표(BalanceTarget.csv Stage 줄) 밖이면 경고만.
# 봇은 화면 없이 기다리지 않고(-NoDraw) 난수 씨앗을 달리한 판 셋을 동시에 돈다. 한 판은 운에 따라 몇 배씩 길어져서 셋을 함께 본다.
# 벤치는 진짜 시간을 재는 것이라 봇이 다 끝난 뒤 혼자 돈다.
# 실제 진행(YJJWave.sav)과 봇 저장(AutoPilot.sav)은 건드리지 않는다 (RunGame.ps1 이 사본으로 돌린다).
param(
    [switch]$NoBuild,
    [switch]$NoBench,
    # 세 스테이지를 처음부터: 게임 시간 상한(초)·난수 씨앗 (씨앗마다 한 판)
    [double]$PlayTime = 1500,
    [int[]]$Seeds = @(1, 2, 3),
    # 벤치: 편마다 마리 수·시간·fps 하한 (2026-12-19 기준 1만 대 1만 241fps)
    [int]$BenchUnits = 10000,
    [double]$BenchTime = 20,
    [double]$MinBenchFps = 180,
    # 다른 프로그램이 CPU 를 이만큼(%) 넘게 쓰고 있으면 판을 하나씩 돌리고 벤치는 건너뛴다 (게임을 켜 두면 1.5배까지 느리게 나온다)
    [double]$BusyCpu = 15
)

# 한글 결과가 어느 셸에서도 안 깨지게
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$ProjectDir = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$Tools = Join-Path $ProjectDir "Tools"
$Logs = Join-Path $ProjectDir "Saved\Logs"
$HistoryDir = Join-Path $ProjectDir "Saved\Regress"
$Problems = New-Object System.Collections.Generic.List[string]
$Warnings = New-Object System.Collections.Generic.List[string]
$Started = Get-Date

# 스레드가 하나뿐인 것은 이미 끝났는데 목록에만 남은 껍데기다 (재부팅해야 사라진다)
if (@(Get-Process UnrealEditor -ErrorAction SilentlyContinue | Where-Object { $_.Threads.Count -gt 1 }).Count -gt 0) {
    Write-Host "회귀 검사: 중단 - UnrealEditor 가 떠 있다 (공유 엔진, 끝날 때까지 기다린다)"
    exit 2
}

# 1. 빌드 (UI 정적 검사 포함)
if (-not $NoBuild) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Tools "Build.ps1") | Out-Null
    if ($LASTEXITCODE -ne 0) {
        Write-Host "회귀 검사: 실패 - 빌드 실패 (Saved/Logs/Build.log)"
        exit 1
    }
}

function Count-Errors([string]$Path) {
    if (-not (Test-Path $Path)) { return -1 }
    return @(Select-String -Path $Path -Encoding UTF8 -Pattern "Error:|Fatal error|Ensure condition failed").Count
}

# 사용자가 게임 같은 무거운 것을 켜 두었으면 방해하지 않는다: 판은 하나씩, 벤치는 건너뛴다 (어차피 숫자도 못 믿는다)
$Busy = [Math]::Round((1..3 | ForEach-Object { Start-Sleep -Milliseconds 500; (Get-CimInstance Win32_Processor | Measure-Object LoadPercentage -Average).Average } | Measure-Object -Average).Average)
$Quiet = $Busy -gt $BusyCpu
if ($Quiet -and -not $NoBench) { $NoBench = $true; $Warnings.Add("벤치 건너뜀: 다른 프로그램이 CPU 를 ${Busy}% 쓰는 중") }

# 2. 세 스테이지를 처음부터 봇이 끝까지, 씨앗마다 한 판씩 동시에 (바쁘면 하나씩)
$Bots = foreach ($Seed in $Seeds) {
    $Bot = Start-Process powershell -PassThru -WindowStyle Hidden -ArgumentList @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$(Join-Path $Tools "RunGame.ps1")`"",
        "-NoDraw", "-Fresh", "-Time", $PlayTime, "-ShotInterval", "0", "-Seed", $Seed, "-Tag", "_Regress$Seed")
    if ($Quiet) { $Bot | Wait-Process }
    $Bot
}
$Bots | Wait-Process -ErrorAction SilentlyContinue

$Target = Import-Csv (Join-Path $ProjectDir "Content\YJJWave\Data\BalanceTarget.csv") -Encoding UTF8 | Where-Object { $_.Name -eq "Stage" }
$LostMin = [double]$Target.LostMin
$LostMax = [double]$Target.LostMax
$Results = @()
foreach ($Seed in $Seeds) {
    $PlayLog = Join-Path $Logs "RunGame_Regress$Seed.log"
    $PlayErrors = Count-Errors $PlayLog
    if ($PlayErrors -lt 0) { $Problems.Add("봇 판 $Seed 기록 없음"); continue }
    if ($PlayErrors -gt 0) { $Problems.Add("봇 판 $Seed 에러 $PlayErrors") }
    $Results += @(Select-String -Path $PlayLog -Encoding UTF8 -Pattern "\[Battle\] 스테이지 (\d+) (돌파|패배)[^:]*:.*시간 (\d+)초.*성벽 ([\d.]+)" -ErrorAction SilentlyContinue) | ForEach-Object {
        $G = $_.Matches[0].Groups
        [PSCustomObject]@{ Stage = [int]$G[1].Value; Won = $G[2].Value -eq "돌파"; Time = [int]$G[3].Value; Lost = 1 - [double]$G[4].Value }
    }
    $Done = @(Select-String -Path $PlayLog -Encoding UTF8 -Pattern "\[AutoPilot\] DONE (.+?):" -ErrorAction SilentlyContinue)
    if ($Done.Count -eq 0) { $Problems.Add("봇 판 $Seed 이 끝나지 않음 (튕김·멈춤)") }
    elseif ($Done[0].Matches[0].Groups[1].Value -eq "시간 끝") { $Warnings.Add("봇 판 $Seed 이 ${PlayTime}초 안에 다 못 깸") }
}
# 스테이지마다: 돌파한 판 수 / 해 본 판 수, 걸린 시간들, 잃은 성 평균
$StageText = @()
$Cleared = 0
$Stages = @($Results | Group-Object Stage | Sort-Object { [int]$_.Name })
foreach ($Group in $Stages) {
    $Won = @($Group.Group | Where-Object { $_.Won })
    $Lost = ($Group.Group | Measure-Object Lost -Average).Average
    $LostPct = [Math]::Round($Lost * 100)
    $StageText += "$($Group.Name) 돌파 $($Won.Count)/$($Group.Count) $(($Group.Group.Time | Sort-Object) -join '·')초 잃음 $LostPct%"
    if ($Won.Count -gt 0) { $Cleared++ }
    if ($Won.Count -lt $Group.Count) { $Warnings.Add("스테이지 $($Group.Name) 에서 봇이 $($Group.Count - $Won.Count)번 짐") }
    if ($Lost -lt $LostMin) { $Warnings.Add("스테이지 $($Group.Name) 너무 쉬움 (잃음 $LostPct%, 목표 $([Math]::Round($LostMin*100))~$([Math]::Round($LostMax*100))%)") }
    elseif ($Lost -gt $LostMax) { $Warnings.Add("스테이지 $($Group.Name) 너무 어려움 (잃음 $LostPct%)") }
}

# 3. 벤치
$BenchFps = ""
if (-not $NoBench) {
    $BenchLog = Join-Path $Logs "RunGame_RegressBench.log"
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Tools "RunGame.ps1") -Bench $BenchUnits -Time $BenchTime -Speed 1 -ShotInterval 0 -Tag _RegressBench | Out-Null
    $BenchErrors = Count-Errors $BenchLog
    if ($BenchErrors -gt 0) { $Problems.Add("벤치 에러 $BenchErrors") }
    $Dense = @(Select-String -Path $BenchLog -Encoding UTF8 -Pattern "\[AutoPilot\] DENSE .*\((\d+) fps\)" -ErrorAction SilentlyContinue)
    if ($Dense.Count -eq 0) { $Problems.Add("벤치 결과 없음") }
    else {
        $BenchFps = [int]$Dense[0].Matches[0].Groups[1].Value
        if ($BenchFps -lt $MinBenchFps) { $Problems.Add("벤치 ${BenchFps}fps < 하한 ${MinBenchFps}fps") }
    }
}

# 4. 결과 한 줄 + 기록
$Commit = (& git -C $ProjectDir rev-parse --short HEAD) 2>$null
$Dirty = if ((& git -C $ProjectDir status --porcelain --untracked-files=no) 2>$null) { "+수정" } else { "" }
$Minutes = [Math]::Round(((Get-Date) - $Started).TotalMinutes, 1)
$Verdict = if ($Problems.Count -eq 0) { "통과" } else { "실패" }
$Summary = "회귀 검사: $Verdict ($Commit$Dirty, ${Minutes}분) | 스테이지 $Cleared/$($Stages.Count): $($StageText -join ', ')"
if ($BenchFps -ne "") { $Summary += " | 벤치 ${BenchUnits}x2 ${BenchFps}fps" }
foreach ($Problem in $Problems) { Write-Host "  문제: $Problem" }
foreach ($Warning in $Warnings) { Write-Host "  경고: $Warning" }
Write-Host $Summary

New-Item -ItemType Directory -Force $HistoryDir | Out-Null
$History = Join-Path $HistoryDir "History.csv"
if (-not (Test-Path $History)) { "Date,Commit,Verdict,Cleared,Stages,BenchFps,Problems,Warnings" | Out-File $History -Encoding utf8 }
$Row = @((Get-Date -Format "yyyy-MM-dd HH:mm"), "$Commit$Dirty", $Verdict, $Cleared, ($StageText -join ' / '), $BenchFps, ($Problems -join ' / '), ($Warnings -join ' / ')) | ForEach-Object { '"' + ($_ -replace '"', "'") + '"' }
($Row -join ',') | Out-File $History -Encoding utf8 -Append

if ($Problems.Count -gt 0) { exit 1 }
exit 0
