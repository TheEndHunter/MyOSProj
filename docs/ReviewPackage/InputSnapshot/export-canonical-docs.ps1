# Export exact pinned repository documentation; does not modify your working tree.
param([string]$RepoRoot = (Get-Location).Path, [string]$OutputPath = (Join-Path (Get-Location).Path 'MyOSProj-Canonical-Docs-deedcfe9.zip'))
$ErrorActionPreference = 'Stop'
$Commit = 'deedcfe96bd7508e6f178dcd3c72f38d84635527'
$OutputPath = [System.IO.Path]::GetFullPath($OutputPath)
if (Test-Path -LiteralPath $OutputPath) { throw "Output already exists: $OutputPath" }
& git -C $RepoRoot cat-file -e "${Commit}^{commit}"
if ($LASTEXITCODE -ne 0) { throw "Pinned commit not found locally. Fetch your repository first, then rerun." }
& git -C $RepoRoot archive --format=zip --output=$OutputPath $Commit docs
if ($LASTEXITCODE -ne 0) { throw 'git archive failed' }
Write-Host "Exported exact docs at $Commit to $OutputPath"
