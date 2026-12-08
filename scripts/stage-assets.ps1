[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Platform,
    [Parameter(Mandatory)][string]$Configuration,
    [string]$SolutionDirectory
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($SolutionDirectory)) {
    $SolutionDirectory = Split-Path -Parent $PSScriptRoot
}

$assetsRoot = Join-Path $SolutionDirectory 'Assets'
$sourceDirectories = @(
    (Join-Path $assetsRoot 'Common'),
    (Join-Path (Join-Path $assetsRoot $Platform) $Configuration)
)
$outputDirectory = Join-Path (Join-Path (Join-Path $SolutionDirectory 'bin') $Platform) $Configuration
$destination = Join-Path $outputDirectory 'LIBS'
$copiedAny = $false

New-Item -ItemType Directory -Path $destination -Force | Out-Null

foreach ($sourceDirectory in $sourceDirectories) {
    if (-not (Test-Path -LiteralPath $sourceDirectory -PathType Container)) {
        continue
    }

    foreach ($item in Get-ChildItem -LiteralPath $sourceDirectory -File -Recurse -Force) {
        $relativePath = $item.FullName.Substring($sourceDirectory.Length).TrimStart('\')
        $destinationFile = Join-Path $destination $relativePath
        $destinationDirectory = Split-Path -Parent $destinationFile
        New-Item -ItemType Directory -Path $destinationDirectory -Force | Out-Null
        Copy-Item -LiteralPath $item.FullName -Destination $destinationFile -Force
        $copiedAny = $true
    }
}

if (-not $copiedAny) {
    throw "No assets found under Assets\Common or Assets\$Platform\$Configuration."
}

Write-Host "Staged assets for $Platform $Configuration in $destination"
