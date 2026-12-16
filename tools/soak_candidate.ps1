# Pass the merged candidate UI and engine IDs. Never launches or closes the app.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][int]$UiId,
    [Parameter(Mandatory)][int]$EngineId,
    [ValidateSet(24,72)][int]$Hours=72
)
$ErrorActionPreference='Stop'
if ($UiId -eq $EngineId) { throw 'Two different processes are required.' }
$ui=Get-Process -Id $UiId
$engine=Get-Process -Id $EngineId
if (!$ui.Path -or $ui.Path -ne $engine.Path -or $ui.ProcessName -notin @('AnkhCore','AnkhCore_TEST')) {
    throw 'Select the UI and engine of the same candidate executable.'
}
function Get-CandidateHash([string]$Path) {
    $stream=[IO.File]::OpenRead($Path)
    $sha=[Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $sha.Dispose() }
}
$hash=(Get-CandidateHash $ui.Path)
$result=& "$PSScriptRoot/measure_roadmap.ps1" -ProcessId $UiId,$EngineId -Seconds ($Hours*3600) -Interval 60
$result
if ($ui.HasExited -or $engine.HasExited -or (Get-CandidateHash $ui.Path) -ne $hash) {
    throw 'Candidate identity changed.'
}
$hash | Set-Content -LiteralPath "$($result.Trace).sha256" -Encoding ascii
python "$PSScriptRoot/report_soak.py" --interval 60 --warmup 300 --require-hours $Hours $result.Trace
if ($LASTEXITCODE) { throw 'The trace failed the continuity check.' }
