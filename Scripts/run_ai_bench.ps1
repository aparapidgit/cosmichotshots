# AI benchmark over several seeds (Cosmic Hotshots, UE 5.7).
#
# Runs full-grid races of the computer drivers (3 laps, 7 rivals, rubber banding off) through
# run_hover_test.ps1, once per track, difficulty and seed, and prints one line per race and the
# average and range per track and difficulty. One race alone says little about a change to the
# drivers: "ch.AI.TestSeed N" gives the same grid other drivers, so compare averages over seeds.
#
# Usage:
#   .\Scripts\run_ai_bench.ps1 -Label base
#   .\Scripts\run_ai_bench.ps1 -Label patience2 -ExtraCmds "ch.AI.OvertakePatience 2"
#   .\Scripts\run_ai_bench.ps1 -Label base -Seeds 0,1,2,3,4 -Tracks Corners -Difficulties 2
#
# Seed 0 is the drivers' own seeds (the race every other test runs). Difficulty: 0 Easy, 1 Normal, 2 Hard.
# Columns: winner's and last car's time (s), overtakes, pairs of cars that swapped places, wall touches
# and put-backs of the computer drivers, their seconds of drift and of boost and their overslides (all 7 together), and the passes forced after queueing (FORCE_PASS lines, only
# with ch.AI.OvertakePatience above 0): started before the winner finished, got past, still ahead 10 s later.
# Logs are kept as Saved\Logs\AIBench_<Label>_<Track>-d<Difficulty>_s<Seed>.log.

param(
    [Parameter(Mandatory = $true)][string]$Label,
    [string]$ExtraCmds = "",
    [int[]]$Seeds = @(0, 1, 2),
    [string[]]$Tracks = @("Test", "Corners"),
    [int[]]$Difficulties = @(1, 2),
    [int]$Laps = 3,
    [float]$Seconds = 240,
    [string]$EngineDir = "F:\UE 5.7\UE_5.7"
)

$maps = @{ Test = "/Game/Maps/TestTrack"; Corners = "/Game/Maps/Track_Corners" }
$logDir = Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\Logs"
$hoverTest = Join-Path $PSScriptRoot "run_hover_test.ps1"

# A forced pass counts from this long after the start (the grid is one queue) until this long before the winner finishes.
$forcedFrom = 10.0
$forcedBeforeFinish = 8.0
# A pass holds when the passed car has not taken the place back this long (s) after the pass was made.
$heldSeconds = 10.0

function Read-Race([string]$Path) {
    $overtakes = @(); $finishes = @(); $forced = @()
    $touches = 0; $respawns = 0; $boost = 0.0; $drift = 0.0; $overslides = 0
    foreach ($line in [System.IO.File]::ReadLines($Path)) {
        if ($line -match ' OVERTAKE (\S+) passed (\S+) t=([\d.]+)') {
            $overtakes += [pscustomobject]@{ By = $Matches[1]; Of = $Matches[2]; T = [double]$Matches[3] }
        }
        elseif ($line -match ' FINISH \S+ t=([\d.]+)') { $finishes += [double]$Matches[1] }
        elseif ($line -match 'AI_LAP .* boost=([\d.]+)s .*drift=([\d.]+)s .*touches=(\d+) .*overslides=(\d+) respawns=(\d+)') {
            $boost += [double]$Matches[1]; $drift += [double]$Matches[2]; $touches += [int]$Matches[3]; $overslides += [int]$Matches[4]; $respawns += [int]$Matches[5]
        }
        elseif ($line -match 'FORCE_PASS (\S+) t=([\d.]+) .*target=(\d+) result=(\w+) .*followed=([\d.]+)s') {
            $forced += [pscustomobject]@{ Car = $Matches[1]; T = [double]$Matches[2]; Target = "RaceVehicle_$($Matches[3])"; Result = $Matches[4]; Followed = [double]$Matches[5] }
        }
    }
    if ($finishes.Count -eq 0) { return $null }

    $pairs = @{}
    foreach ($o in $overtakes) { $pairs[(@($o.By, $o.Of) | Sort-Object) -join "|"] = $true }

    $started = 0; $passed = 0; $held = 0
    foreach ($f in $forced) {
        if ($f.T -lt $forcedFrom -or $f.T -gt $finishes[0] - $forcedBeforeFinish -or $f.Result -eq "otherTarget" -or $f.Result -eq "targetGone") { continue }
        $started++
        if ($f.Result -ne "passed") { continue }
        $passed++
        $end = $f.T + $f.Followed
        $back = $overtakes | Where-Object { $_.By -eq $f.Target -and $_.Of -eq $f.Car -and $_.T -gt $end - 1 -and $_.T -le $end + $heldSeconds }
        if (-not $back) { $held++ }
    }
    return [pscustomobject]@{
        Winner = $finishes[0]; Last = $finishes[-1]; Finished = $finishes.Count; Overtakes = $overtakes.Count; Pairs = $pairs.Count
        Touches = $touches; Respawns = $respawns; Boost = $boost; Drift = $drift; Overslides = $overslides; Forced = $started; Passed = $passed; Held = $held
    }
}

function Format-Range($Rows, [string]$Name, [string]$Format) {
    $m = $Rows | Measure-Object -Property $Name -Average -Minimum -Maximum
    return ("{0:$Format} ({1:$Format}..{2:$Format})" -f $m.Average, $m.Minimum, $m.Maximum)
}

$summary = @()
foreach ($track in $Tracks) {
    if (-not $maps.ContainsKey($track)) { Write-Error "Unknown track '$track' (Test, Corners)"; exit 1 }
    foreach ($difficulty in $Difficulties) {
        $rows = @()
        foreach ($seed in $Seeds) {
            $cmds = "ch.Test.ScriptedInput 6,ch.Race.Laps $Laps,ch.Race.AIOpponents 7,ch.Race.AIDifficulty $difficulty,ch.AI.RubberBanding 0,ch.AI.TestSeed $seed"
            if ($ExtraCmds) { $cmds = "$cmds,$ExtraCmds" }
            & $hoverTest -Fps 60 -Seconds $Seconds -LogInterval 60 -TimeoutSeconds 900 -Map $maps[$track] -EngineDir $EngineDir -ExtraCmds $cmds *> $null
            $log = Join-Path $logDir "AIBench_${Label}_${track}-d${difficulty}_s${seed}.log"
            Copy-Item (Join-Path $logDir "HoverTest_60.log") $log -Force
            $race = Read-Race $log
            if (-not $race) { Write-Output ("{0,-10} {1,-8} d{2} seed {3}: no finisher (see {4})" -f $Label, $track, $difficulty, $seed, $log); continue }
            $rows += $race
            Write-Output ("{0,-10} {1,-8} d{2} seed {3}: winner {4,7:F2}  last {5,7:F2}  finished {6}  overtakes {7,3}  pairs {8,2}  touches {9,3}  respawns {10}  drift {14,5:F1}s  boost {15,5:F1}s  overslides {16,2}  forced {11,2}  passed {12,2}  held {13,2}" -f `
                $Label, $track, $difficulty, $seed, $race.Winner, $race.Last, $race.Finished, $race.Overtakes, $race.Pairs, $race.Touches, $race.Respawns, $race.Forced, $race.Passed, $race.Held,
                $race.Drift, $race.Boost, $race.Overslides)
        }
        if ($rows.Count -gt 0) {
            $summary += ("{0,-10} {1,-8} d{2} avg of {3}: winner {4}  last {5}  overtakes {6}  pairs {7}  touches {8}  respawns {9}  drift {13}s  boost {14}s  overslides {15}  forced {10} passed {11} held {12}" -f `
                $Label, $track, $difficulty, $rows.Count, (Format-Range $rows Winner "F1"), (Format-Range $rows Last "F1"), (Format-Range $rows Overtakes "F0"),
                (Format-Range $rows Pairs "F0"), (Format-Range $rows Touches "F0"), ($rows | Measure-Object Respawns -Sum).Sum,
                ($rows | Measure-Object Forced -Sum).Sum, ($rows | Measure-Object Passed -Sum).Sum, ($rows | Measure-Object Held -Sum).Sum,
                (Format-Range $rows Drift "F0"), (Format-Range $rows Boost "F0"), ($rows | Measure-Object Overslides -Sum).Sum)
        }
    }
}
Write-Output ""
$summary | ForEach-Object { Write-Output $_ }
