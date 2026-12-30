param(
    [string]$Output = "",
    [string]$Ref = "HEAD"
)

$ErrorActionPreference = "Stop"

$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if ([string]::IsNullOrWhiteSpace($Output)) {
    $Output = Join-Path $repo "TR-256-source.zip"
}

$juceSource = Join-Path $repo "third_party\JUCE"
if (-not (Test-Path (Join-Path $juceSource "CMakeLists.txt"))) {
    throw "third_party/JUCE is missing. Clone JUCE 9.0.7 into third_party/JUCE before creating a source release."
}

$outputPath = [System.IO.Path]::GetFullPath($Output)
$temp = Join-Path ([System.IO.Path]::GetTempPath()) ("tr256-source-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $temp | Out-Null

try {
    $trackedZip = Join-Path $temp "tracked.zip"
    git -C $repo archive --format=zip --output $trackedZip $Ref

    $tree = Join-Path $temp "tree"
    Expand-Archive -LiteralPath $trackedZip -DestinationPath $tree

    $thirdParty = Join-Path $tree "third_party"
    New-Item -ItemType Directory -Force -Path $thirdParty | Out-Null
    $juceDest = Join-Path $thirdParty "JUCE"
    $null = robocopy $juceSource $juceDest /E /XD ".git" /NFL /NDL /NJH /NJS /NP
    if ($LASTEXITCODE -ge 8) {
        throw "Failed to copy third_party/JUCE (robocopy exit code $LASTEXITCODE)."
    }
    $global:LASTEXITCODE = 0

    $outputDirectory = Split-Path -Parent $outputPath
    if (-not [string]::IsNullOrWhiteSpace($outputDirectory)) {
        New-Item -ItemType Directory -Force -Path $outputDirectory | Out-Null
    }
    if (Test-Path $outputPath) {
        Remove-Item -LiteralPath $outputPath -Force
    }

    Compress-Archive -Path (Join-Path $tree "*") -DestinationPath $outputPath
    Write-Host "Source archive written to $outputPath"
}
finally {
    Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
}
