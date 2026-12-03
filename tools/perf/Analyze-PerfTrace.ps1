[CmdletBinding()]
param(
    [Parameter(Mandatory, Position = 0)]
    [string[]] $Path,

    [ValidateSet('all', 'gameplay', 'full_map')]
    [string] $Mode = 'all',

    [ValidateRange(5, 60000)]
    [int] $GapMs = 50,

    [ValidateSet('player', 'camera', 'world', 'overlay')]
    [string] $Stream = 'player'
)

$ErrorActionPreference = 'Stop'
$poseViewOperations = 'map_state_read', 'vehicle_metadata', 'vehicle_positions', 'view_updater', 'view_dictionary'
$worldOperations = 'world_scan', 'plot_scan', 'inventory_scan', 'world_publish'
$gapOps = @{ player = 'snapshot_gap'; camera = 'camera_gap'; world = 'world_gap'; overlay = 'frame_gap' }
$traceMinimumMs = @{ player = 20; camera = 5; world = 1000; overlay = 20 }
$thresholdMs = [Math]::Max($GapMs, $traceMinimumMs[$Stream])

function Read-Captures([string] $File) {
    $capture = $null
    $number = 0
    foreach ($line in [IO.File]::ReadLines($File)) {
        if ($line -match '\[PerfCapture\] summary .*\bcomplete=([01])\b') {
            if ($null -ne $capture) { [pscustomobject]$capture }
            ++$number
            $capture = @{
                Number = $number
                Complete = $Matches[1] -eq '1'
                Ended = $false
                Dropped = $null
                Events = [System.Collections.Generic.List[object]]::new()
                Metrics = [System.Collections.Generic.List[object]]::new()
            }
            continue
        }
        if ($null -eq $capture) { continue }

        if ($line -match '\[PerfTrace\] recorded=\d+ dropped=(\d+)') {
            $capture.Dropped = [long]$Matches[1]
        } elseif ($line -match '\[PerfTrace\] op=(\w+) worker=(\w+) mode=(\w+) attach=(\d+) session=(\d+) start_us=(\d+) end_us=(\d+) reason=(\S+)(?: value=(\d+))?\s*$') {
            $capture.Events.Add([pscustomobject]@{
                Op = $Matches[1]
                Worker = $Matches[2]
                Mode = $Matches[3]
                SessionKey = "$($Matches[4])/$($Matches[5])"
                StartUs = [long]$Matches[6]
                EndUs = [long]$Matches[7]
                Reason = $Matches[8]
                Value = [long]$Matches[9]
            })
        } elseif ($line -match '\[PerfCapture\] (\w+) n=(\d+) p50_us=(\d+) p95_us=(\d+) p99_us=(\d+) max_us=(\d+) total_us=\d+ failures=(\d+)') {
            $capture.Metrics.Add([pscustomobject]@{
                Metric = $Matches[1]
                Samples = [long]$Matches[2]
                P50Us = [long]$Matches[3]
                P95Us = [long]$Matches[4]
                P99Us = [long]$Matches[5]
                MaxUs = [long]$Matches[6]
                Failures = [long]$Matches[7]
            })
        } elseif ($line -match '\[PerfCapture\] end\s*$') {
            $capture.Ended = $true
            [pscustomobject]$capture
            $capture = $null
        }
    }
    if ($null -ne $capture) { [pscustomobject]$capture }
}

function Get-OverlapUs($Events, $Gap) {
    [long]$covered = 0
    [long]$end = $Gap.StartUs
    foreach ($event in ($Events | Sort-Object StartUs)) {
        $start = [Math]::Max($Gap.StartUs, $event.StartUs)
        $stop = [Math]::Min($Gap.EndUs, $event.EndUs)
        if ($stop -gt $end) {
            $covered += $stop - [Math]::Max($start, $end)
            $end = $stop
        }
    }
    return $covered
}

foreach ($item in $Path) {
    $file = (Resolve-Path -LiteralPath $item).Path
    $captures = @(Read-Captures $file)
    if ($captures.Count -eq 0) {
        Write-Warning "$file contains no completed trace captures"
        continue
    }

    foreach ($capture in $captures) {
        if (!$capture.Complete -or !$capture.Ended) {
            Write-Warning "$file capture $($capture.Number) is incomplete"
            continue
        }
        if ($null -eq $capture.Dropped) {
            Write-Warning "$file capture $($capture.Number) has no timeline. Enable VEOX_PERF_TRACE."
            continue
        }
        if ($capture.Dropped -gt 0) {
            Write-Warning "$file capture $($capture.Number) dropped $($capture.Dropped) events. Overlap results are partial."
        }

        $captureStart = $capture.Events | Where-Object Reason -eq 'capture_started' | Select-Object -First 1
        $gaps = @($capture.Events | Where-Object {
            $_.Op -eq $gapOps[$Stream] -and ($Mode -eq 'all' -or $_.Mode -eq $Mode) -and
            ($_.EndUs - $_.StartUs) -ge ($thresholdMs * 1000)
        })
        $operations = @{}
        foreach ($event in $capture.Events) {
            if ($event.Op -in $gapOps.Values -or $event.Op -in 'scene', 'pose_pass') { continue }
            if (-not $operations.ContainsKey($event.SessionKey)) {
                $operations[$event.SessionKey] = [System.Collections.Generic.List[object]]::new()
            }
            $operations[$event.SessionKey].Add($event)
        }

        $longest = @($gaps | Sort-Object { $_.EndUs - $_.StartUs } -Descending | Select-Object -First 10)
        $longestOverlaps = @{}
        foreach ($gap in $longest) {
            $longestOverlaps[$gap.StartUs] = [System.Collections.Generic.List[object]]::new()
        }

        $rank = @{}
        foreach ($gap in $gaps) {
            $overlaps = $operations[$gap.SessionKey] | Where-Object {
                $_.StartUs -lt $gap.EndUs -and $_.EndUs -gt $gap.StartUs -and $_.EndUs -gt $_.StartUs
            } | Group-Object Op, Worker, Reason
            foreach ($group in $overlaps) {
                if (-not $rank.ContainsKey($group.Name)) {
                    $event = $group.Group[0]
                    $rank[$group.Name] = @{
                        Operation = $event.Op
                        Worker = $event.Worker
                        Reason = $event.Reason
                        Gaps = 0
                        OverlapUs = [long]0
                    }
                }
                $row = $rank[$group.Name]
                $covered = Get-OverlapUs $group.Group $gap
                ++$row.Gaps
                $row.OverlapUs += $covered
                if ($longestOverlaps.ContainsKey($gap.StartUs)) {
                    $longestOverlaps[$gap.StartUs].Add([pscustomobject]@{
                        Operation = $row.Operation
                        Reason = $row.Reason
                        OverlapUs = $covered
                    })
                }
            }
        }

        $ranked = @($rank.Values | ForEach-Object { [pscustomobject]$_ })
        [pscustomobject]@{
            File = $file
            Capture = $capture.Number
            Mode = $Mode
            Stream = $Stream
            GapThresholdMs = $thresholdMs
            Gaps = $gaps.Count
            DroppedEvents = $capture.Dropped
            AttachmentCount = @($capture.Events | Where-Object { $_.SessionKey -notlike '0/*' } |
                ForEach-Object { ($_.SessionKey -split '/', 2)[0] } | Sort-Object -Unique).Count
            WatchdogRefreshes = @($capture.Events | Where-Object {
                $_.Op -eq 'process_refresh' -and $_.Reason -eq 'watchdog'
            }).Count
            Metrics = $capture.Metrics.ToArray()
            Context = @($capture.Events | Where-Object { $_.Op -in 'scene', 'frame_cap', 'camera_source' } |
                Sort-Object StartUs | ForEach-Object {
                    [pscustomobject]@{
                        ElapsedMs = if ($captureStart) { ($_.StartUs - $captureStart.StartUs) / 1000 }
                        TimeUs = $_.StartUs
                        Session = $_.SessionKey
                        Mode = $_.Mode
                        Event = $_.Op
                        Reason = $_.Reason
                        Value = $_.Value
                    }
                })
            LongestGaps = @($longest | ForEach-Object {
                [pscustomobject]@{
                    ElapsedMs = if ($captureStart) { ($_.StartUs - $captureStart.StartUs) / 1000 }
                    StartUs = $_.StartUs
                    EndUs = $_.EndUs
                    DurationMs = ($_.EndUs - $_.StartUs) / 1000
                    Session = $_.SessionKey
                    Mode = $_.Mode
                    OverlappingOperations = ($longestOverlaps[$_.StartUs] |
                        Sort-Object OverlapUs -Descending | Select-Object -First 5 | ForEach-Object {
                            $label = if ($_.Reason -eq '-') { $_.Operation } else { "$($_.Operation)/$($_.Reason)" }
                            '{0} ({1:F1} ms)' -f $label, ($_.OverlapUs / 1000)
                        }) -join ', '
                }
            })
            Overlaps = @($ranked | Sort-Object OverlapUs, Gaps -Descending)
            PoseViewOverlaps = @($ranked | Where-Object { $_.Operation -in $poseViewOperations } |
                Sort-Object OverlapUs, Gaps -Descending)
            WorldWorkerOverlaps = @($ranked | Where-Object { $_.Worker -eq 'world' -and $_.Operation -in $worldOperations } |
                Sort-Object OverlapUs, Gaps -Descending)
        }
    }
}
