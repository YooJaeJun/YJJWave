# 회귀 검사: 고칠 때마다 한 번 돌린다. 결과는 맨 끝 한 줄 (통과/실패) + Saved/Regress/History.csv 에 한 줄씩 쌓인다.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1            # 빌드 + 세 스테이지 봇 + 벤치
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1 -NoBuild   # 이미 빌드했으면
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1 -NoBench   # 벤치 빼고 (빠르게)
# 실패 = 빌드 실패 · 에러/튕김 · 봇이 끝까지 못 감 · 벤치 fps 하한 아래. 난이도가 목표(BalanceTarget.csv Stage 줄) 밖이면 경고만.
# 실제 진행(YJJWave.sav)은 건드리지 않는다: 봇 전용 슬롯(AutoPilot.sav)을 백업했다가 되돌린다.
param(
    [switch]$NoBuild,
    [switch]$NoBench,
    # 세 스테이지를 처음부터: 게임 시간 상한(초)·배속
    [double]$PlayTime = 1500,
    [double]$PlaySpeed = 4,
    # 벤치: 편마다 마리 수·시간·fps 하한 (2026-12-19 기준 1만 대 1만 241fps)
    [int]$BenchUnits = 10000,
    [double]$BenchTime = 20,
    [double]$MinBenchFps = 180
)

# 한글 결과가 어느 셸에서도 안 깨지게
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$ProjectDir = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$Tools = Join-Path $ProjectDir "Tools"
$Logs = Join-Path $ProjectDir "Saved\Logs"
$Save = Join-Path $ProjectDir "Saved\SaveGames\AutoPilot.sav"
$SaveBackup = Join-Path $ProjectDir "Saved\SaveGames\AutoPilot.sav.regress"
$HistoryDir = Join-Path $ProjectDir "Saved\Regress"
$Problems = New-Object System.Collections.Generic.List[string]
$Warnings = New-Object System.Collections.Generic.List[string]
$Started = Get-Date

if (@(Get-Process UnrealEditor -ErrorAction SilentlyContinue).Count -gt 0) {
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

if (Test-Path $Save) { Copy-Item $Save $SaveBackup -Force }
try {
    # 2. 세 스테이지를 처음부터 봇이 끝까지
    $PlayLog = Join-Path $Logs "RunGame_Regress.log"
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Tools "RunGame.ps1") -Fresh -Time $PlayTime -Speed $PlaySpeed -ShotInterval 0 -Tag _Regress | Out-Null
    $PlayErrors = Count-Errors $PlayLog
    if ($PlayErrors -lt 0) { $Problems.Add("봇 판 기록 없음") }
    elseif ($PlayErrors -gt 0) { $Problems.Add("봇 판 에러 $PlayErrors") }

    $Target = Import-Csv (Join-Path $ProjectDir "Content\YJJWave\Data\BalanceTarget.csv") -Encoding UTF8 | Where-Object { $_.Name -eq "Stage" }
    $LostMin = [double]$Target.LostMin
    $LostMax = [double]$Target.LostMax
    $StageText = @()
    $Cleared = 0
    $StageLines = @(Select-String -Path $PlayLog -Encoding UTF8 -Pattern "\[Battle\] 스테이지 (\d+) (돌파|패배)[^:]*:.*시간 (\d+)초.*성벽 ([\d.]+)" -ErrorAction SilentlyContinue)
    foreach ($Line in $StageLines) {
        $M = $Line.Matches[0]
        $Stage = $M.Groups[1].Value
        $Lost = 1 - [double]$M.Groups[4].Value
        $LostPct = [Math]::Round($Lost * 100)
        if ($M.Groups[2].Value -eq "돌파") {
            $Cleared++
            $StageText += "$Stage 돌파 $($M.Groups[3].Value)초 잃음 $LostPct%"
            if ($Lost -lt $LostMin) { $Warnings.Add("스테이지 $Stage 너무 쉬움 (잃음 $LostPct%, 목표 $([Math]::Round($LostMin*100))~$([Math]::Round($LostMax*100))%)") }
            elseif ($Lost -gt $LostMax) { $Warnings.Add("스테이지 $Stage 너무 어려움 (잃음 $LostPct%)") }
        } else {
            $StageText += "$Stage 패배 $($M.Groups[3].Value)초"
            $Warnings.Add("스테이지 $Stage 에서 봇이 짐")
        }
    }
    $Done = @(Select-String -Path $PlayLog -Encoding UTF8 -Pattern "\[AutoPilot\] DONE (.+?):" -ErrorAction SilentlyContinue)
    if ($Done.Count -eq 0) { $Problems.Add("봇 판이 끝나지 않음 (튕김·멈춤)") }
    elseif ($Done[0].Matches[0].Groups[1].Value -eq "시간 끝") { $Warnings.Add("봇이 시간 상한 ${PlayTime}초 안에 다 못 깸") }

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
}
finally {
    if (Test-Path $SaveBackup) { Move-Item $SaveBackup $Save -Force }
}

# 4. 결과 한 줄 + 기록
$Commit = (& git -C $ProjectDir rev-parse --short HEAD) 2>$null
$Dirty = if ((& git -C $ProjectDir status --porcelain --untracked-files=no) 2>$null) { "+수정" } else { "" }
$Minutes = [Math]::Round(((Get-Date) - $Started).TotalMinutes, 1)
$Verdict = if ($Problems.Count -eq 0) { "통과" } else { "실패" }
$Summary = "회귀 검사: $Verdict ($Commit$Dirty, ${Minutes}분) | 스테이지 $Cleared/$($StageLines.Count): $($StageText -join ', ')"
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
