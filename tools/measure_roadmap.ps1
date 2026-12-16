# Read-only sampler for one or more explicitly selected AnkhCore processes. Does not start or stop the app.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][int[]]$ProcessId,
    [ValidateRange(1,259200)][int]$Seconds = 60,
    [ValidateRange(1,300)][int]$Interval = 5,
    [string]$OutFolder = (Join-Path $PSScriptRoot '..\build-test\measurements'),
    # Release gate: with -Gate the run fails when the program is left idle and costs more than these.
    [switch]$Gate,
    [double]$MaxMeanCpuPercent = 3,
    [int]$MaxPeakPrivateMB = 450,
    [int]$MaxGrowthMB = 60
)
$ErrorActionPreference = 'Stop'
if (!$ProcessId.Count -or ($ProcessId | Sort-Object -Unique).Count -ne $ProcessId.Count) { throw 'Select distinct processes.' }
$started = @{}
function Read-AnkhSample {
    $cpu = 0.0
    $privateBytes = $workingSet = $handles = $threads = 0L
    foreach ($id in $ProcessId) {
        $target = Get-Process -Id $id -ErrorAction SilentlyContinue
        if (!$target) { throw "Process $id unavailable. Trace stopped." }
        if ($target.ProcessName -notin @('AnkhCore', 'AnkhCore_TEST')) { throw 'Choose a running AnkhCore process.' }
        if ($started.ContainsKey($id) -and $target.StartTime -ne $started[$id]) { throw "Process $id restarted. Trace stopped." }
        $started[$id] = $target.StartTime
        $cpu += $target.TotalProcessorTime.TotalSeconds
        $privateBytes += $target.PrivateMemorySize64
        $workingSet += $target.WorkingSet64
        $handles += $target.HandleCount
        $threads += $target.Threads.Count
    }
    # Working sets may contain shared pages. Private bytes are the memory trend metric.
    [pscustomobject]@{CpuSeconds=$cpu; PrivateMemorySize64=$privateBytes; WorkingSet64=$workingSet; HandleCount=$handles; ThreadCount=$threads}
}
$target = Read-AnkhSample
$cores = [Environment]::ProcessorCount
$csvOptions = @{}
if ($PSVersionTable.PSVersion.Major -lt 6) { $csvOptions.NoTypeInformation = $true }
$null = New-Item -ItemType Directory -Force -Path $OutFolder
$file = Join-Path $OutFolder ("ankh-{0}-{1}.csv" -f ($ProcessId -join '_'),(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$timer = [Diagnostics.Stopwatch]::StartNew()
$firstMemory = $target.PrivateMemorySize64
$previousCpu = $target.CpuSeconds
$previousTime = 0.0
$cpuSum = 0.0
$peak = $firstMemory
try {
    while ($timer.Elapsed.TotalSeconds -lt $Seconds) {
        $remaining = $Seconds - $timer.Elapsed.TotalSeconds
        Start-Sleep -Milliseconds ([Math]::Max(1,[int](1000 * [Math]::Min([double]$Interval,$remaining))))
        $target = Read-AnkhSample
        $now = $timer.Elapsed.TotalSeconds
        $spent = $target.CpuSeconds
        $delta = $spent - $previousCpu
        $cpu = 100 * $delta / (($now - $previousTime) * $cores)
        $cpuSum += $delta
        $peak = [Math]::Max($peak,$target.PrivateMemorySize64)
        [pscustomobject]@{
            utc = [DateTime]::UtcNow.ToString('o')
            elapsed = [Math]::Round($now,3)
            cpuPercent = [Math]::Round($cpu,4)
            privateBytes = $target.PrivateMemorySize64
            workingSet = $target.WorkingSet64
            handles = $target.HandleCount
            threads = $target.ThreadCount
        } | Export-Csv -Path $file -Append @csvOptions
        $previousCpu = $spent
        $previousTime = $now
    }
} catch {
    $failure = $_
    [pscustomobject]@{
        stoppedUtc = [DateTime]::UtcNow.ToString('o')
        processIds = $ProcessId
        lastSampleSeconds = $previousTime
        requestedSeconds = $Seconds
        reason = $failure.Exception.Message
    } | ConvertTo-Json | Set-Content -LiteralPath "$file.interrupted.json" -Encoding utf8
    throw $failure
}
if ($Gate) {
    $over = @()
    $mean = 100 * $cpuSum / ($previousTime * $cores)
    if ($mean -gt $MaxMeanCpuPercent) { $over += "mean CPU $([Math]::Round($mean,2))% > $MaxMeanCpuPercent%" }
    if ($peak -gt $MaxPeakPrivateMB * 1MB) { $over += "peak private memory $([int]($peak/1MB)) MB > $MaxPeakPrivateMB MB" }
    if ($target.PrivateMemorySize64 - $firstMemory -gt $MaxGrowthMB * 1MB) { $over += "memory grew $([int](($target.PrivateMemorySize64-$firstMemory)/1MB)) MB > $MaxGrowthMB MB" }
    if ($over) { throw "Performance budget failed: $($over -join '; ') (trace: $file)" }
}
[pscustomobject]@{
    Trace = $file
    MeanCpuPercent = [Math]::Round(100 * $cpuSum / ($previousTime * $cores),4)
    PeakPrivateBytes = $peak
    PrivateGrowthBytes = $target.PrivateMemorySize64 - $firstMemory
    DurationSeconds = $previousTime
}
