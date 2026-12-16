# Synthetic process objects only. Does not start or stop any real application.
$ErrorActionPreference = 'Stop'
$out = Join-Path $PSScriptRoot ("..\build-test\sampler-" + [guid]::NewGuid())
foreach ($mode in 'missing','restart','healthy') {
    $counter = @{calls=0}
    & {
        function Get-Process {
            [CmdletBinding()]param([int]$Id)
            if ($Id -eq 222) { $counter.calls++ }
            if ($Id -eq 222 -and $counter.calls -gt 1 -and $mode -eq 'missing') { return }
            $stamp = [datetime]'2026-01-01'
            if ($Id -eq 222 -and $counter.calls -gt 1 -and $mode -eq 'restart') { $stamp=$stamp.AddMinutes(1) }
            [pscustomobject]@{ProcessName='AnkhCore_TEST'; StartTime=$stamp; TotalProcessorTime=[timespan]::Zero
                PrivateMemorySize64=100; WorkingSet64=200; HandleCount=2; Threads=@(1,2)}
        }
        $folder = Join-Path $out $mode
        try {
            $result = & "$PSScriptRoot\measure_roadmap.ps1" -ProcessId 111,222 -Seconds 1 -Interval 1 -OutFolder $folder
        } catch {
            if ($mode -eq 'healthy') { throw }
            $record = Get-Content (Get-ChildItem $folder -Filter '*.interrupted.json').FullName -Raw | ConvertFrom-Json
            $pattern = if ($mode -eq 'missing') {'222 unavailable'} else {'222 restarted'}
            if ($record.reason -notmatch $pattern -or $record.processIds.Count -ne 2) { throw }
            return
        }
        if ($mode -ne 'healthy' -or $result.PeakPrivateBytes -ne 200) { throw "Unexpected sampler result for $mode" }
    }
}
Write-Output 'Passed missing process, restart and healthy aggregate'

# Exercise the candidate wrapper with synthetic samples in a separate test folder.
Copy-Item "$PSScriptRoot\soak_candidate.ps1","$PSScriptRoot\report_soak.py" -Destination $out
@'
param([int[]]$ProcessId,[int]$Seconds,[int]$Interval)
if (($ProcessId -join ',') -ne '111,222' -or $Seconds -ne 259200 -or $Interval -ne 60) { throw 'Bad arguments' }
$file=Join-Path $PSScriptRoot 'synthetic.csv'
1..4320 | ForEach-Object {
    [pscustomobject]@{utc=([datetime]'2026-01-01').AddMinutes($_).ToString('o')
        elapsed=$_*60; cpuPercent=0; privateBytes=1048576}
} | Export-Csv -LiteralPath $file -NoTypeInformation
[pscustomobject]@{Trace=$file}
'@ | Set-Content "$out\measure_roadmap.ps1"
& {
    function Get-Process {
        param([int]$Id)
        [pscustomobject]@{Path="$out\soak_candidate.ps1"; ProcessName='AnkhCore_TEST'; HasExited=$false}
    }
    $report=& "$out\soak_candidate.ps1" -UiId 111 -EngineId 222
    if (!(($report -join ' ') -match '72 h continuous coverage: yes') -or !(Test-Path "$out\synthetic.csv.sha256")) {throw 'Synthetic candidate failed'}
}
Write-Output 'Passed synthetic candidate wrapper'
