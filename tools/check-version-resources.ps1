param(
    [string]$RepositoryRoot = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'
$basePath = Join-Path $RepositoryRoot 'src\base.h'
$baseText = Get-Content -LiteralPath $basePath -Raw
$versionMatch = [regex]::Match($baseText, 'constexpr\s+wchar_t\s+kVersion\[\]\s*=\s*L"(?<version>\d+\.\d+\.\d+\.\d+)"')
if (-not $versionMatch.Success) { throw 'Could not read the four-part kVersion from src/base.h.' }
$version = $versionMatch.Groups['version'].Value
$parts = $version.Split('.') -join ','

foreach ($name in @('app.rc', 'setup.rc')) {
    $path = Join-Path $RepositoryRoot "src\$name"
    $text = Get-Content -LiteralPath $path -Raw
    foreach ($kind in @('FILEVERSION', 'PRODUCTVERSION')) {
        $match = [regex]::Match($text, "(?m)^\s*$kind\s+(?<value>[\d,]+)\s*$")
        if (-not $match.Success -or $match.Groups['value'].Value -ne $parts) {
            throw "$name $kind does not match kVersion $version."
        }
    }
    foreach ($kind in @('FileVersion', 'ProductVersion')) {
        $match = [regex]::Match($text, "VALUE\s+`"$kind`",\s*`"(?<value>[^`"]+)`"")
        if (-not $match.Success -or $match.Groups['value'].Value -ne $version) {
            throw "$name $kind string does not match kVersion $version."
        }
    }
    Write-Output "PASS $name numeric and display versions match $version"
}
