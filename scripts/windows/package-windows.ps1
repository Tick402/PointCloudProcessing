[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",

    [string]$SourceDir = (Join-Path $PSScriptRoot "..\.."),

    [string]$BuildDir = "",

    [string]$DistDir = "",

    [string]$ZipPath = "",

    [string]$QtRoot = $env:QT_ROOT,

    [string]$WindeployQtPath = $env:WINDEPLOYQT_EXE,

    [string]$PclBinDir = $env:PCL_BIN_DIR,

    [string]$PdalBinDir = $env:PDAL_BIN_DIR,

    [switch]$IncludeCli,

    [switch]$SkipArchive
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

function Resolve-RequiredDirectory {
    param(
        [Parameter(Mandatory = $true)]
        [string]$PathValue,
        [Parameter(Mandatory = $true)]
        [string]$ArgumentName
    )

    if ([string]::IsNullOrWhiteSpace($PathValue)) {
        throw "Missing required directory for $ArgumentName."
    }

    $resolved = Resolve-Path -Path $PathValue -ErrorAction SilentlyContinue
    if (-not $resolved) {
        throw "Directory for $ArgumentName does not exist: $PathValue"
    }

    return $resolved.Path
}

function Resolve-OptionalDirectory {
    param([string]$PathValue)

    if ([string]::IsNullOrWhiteSpace($PathValue)) {
        return $null
    }

    $resolved = Resolve-Path -Path $PathValue -ErrorAction SilentlyContinue
    if (-not $resolved) {
        throw "Directory does not exist: $PathValue"
    }

    return $resolved.Path
}

function Find-BuildArtifact {
    param(
        [Parameter(Mandatory = $true)]
        [string]$BaseDir,
        [Parameter(Mandatory = $true)]
        [string]$ConfigName,
        [Parameter(Mandatory = $true)]
        [string]$FileName
    )

    $candidates = @(
        (Join-Path $BaseDir (Join-Path $ConfigName $FileName)),
        (Join-Path $BaseDir $FileName)
    )

    foreach ($candidate in $candidates) {
        if (Test-Path -Path $candidate) {
            return (Resolve-Path -Path $candidate).Path
        }
    }

    throw "Build artifact not found: $FileName"
}

function Copy-DllDirectory {
    param(
        [string]$SourcePath,
        [string]$TargetPath,
        [string]$Label
    )

    if ([string]::IsNullOrWhiteSpace($SourcePath)) {
        return
    }

    $resolvedSource = Resolve-OptionalDirectory -PathValue $SourcePath
    if (-not $resolvedSource) {
        return
    }

    Write-Host ("Copying {0} DLLs from {1}" -f $Label, $resolvedSource)
    Get-ChildItem -Path $resolvedSource -Filter *.dll -File | ForEach-Object {
        Copy-Item -Path $_.FullName -Destination $TargetPath -Force
    }
}

function Resolve-WindeployQt {
    param(
        [string]$ExplicitPath,
        [string]$QtRootPath
    )

    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath)) {
        $resolved = Resolve-Path -Path $ExplicitPath -ErrorAction SilentlyContinue
        if ($resolved) {
            return $resolved.Path
        }
        throw "WINDEPLOYQT_EXE does not exist: $ExplicitPath"
    }

    if (-not [string]::IsNullOrWhiteSpace($QtRootPath)) {
        $candidate = Join-Path $QtRootPath "bin\windeployqt.exe"
        if (Test-Path -Path $candidate) {
            return (Resolve-Path -Path $candidate).Path
        }
    }

    $command = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }

    throw "windeployqt.exe was not found. Set QT_ROOT or WINDEPLOYQT_EXE."
}

$SourceDir = Resolve-RequiredDirectory -PathValue $SourceDir -ArgumentName "SourceDir"

if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    $BuildDir = Join-Path $SourceDir ("build-win-" + $Config.ToLowerInvariant())
}
$BuildDir = Resolve-RequiredDirectory -PathValue $BuildDir -ArgumentName "BuildDir"

if ([string]::IsNullOrWhiteSpace($DistDir)) {
    $DistDir = Join-Path $SourceDir (Join-Path "dist-win" $Config)
}

if ([string]::IsNullOrWhiteSpace($ZipPath)) {
    $ZipPath = Join-Path $SourceDir (Join-Path "dist-win" ("tree-metrics-gui-win-" + $Config.ToLowerInvariant() + ".zip"))
}

$guiExe = Find-BuildArtifact -BaseDir $BuildDir -ConfigName $Config -FileName "tree_metrics_gui.exe"
$cliExe = $null
if ($IncludeCli.IsPresent) {
    $cliExe = Find-BuildArtifact -BaseDir $BuildDir -ConfigName $Config -FileName "tree_metrics_demo.exe"
}

$windeployqt = Resolve-WindeployQt -ExplicitPath $WindeployQtPath -QtRootPath $QtRoot

if (Test-Path -Path $DistDir) {
    Remove-Item -Path $DistDir -Recurse -Force
}
New-Item -ItemType Directory -Path $DistDir | Out-Null

Write-Host ("Staging GUI executable: {0}" -f $guiExe)
Copy-Item -Path $guiExe -Destination $DistDir -Force

if ($cliExe) {
    Write-Host ("Staging CLI executable: {0}" -f $cliExe)
    Copy-Item -Path $cliExe -Destination $DistDir -Force
}

Copy-Item -Path (Join-Path $SourceDir "README.md") -Destination $DistDir -Force
Copy-Item -Path (Join-Path $SourceDir "GETTING_STARTED_CN.md") -Destination $DistDir -Force
if (Test-Path -Path (Join-Path $SourceDir "WINDOWS_BUILD_CN.md")) {
    Copy-Item -Path (Join-Path $SourceDir "WINDOWS_BUILD_CN.md") -Destination $DistDir -Force
}

$deployArgs = @(
    "--no-translations",
    "--compiler-runtime"
)

if ($Config -eq "Debug") {
    $deployArgs += "--debug"
}
else {
    $deployArgs += "--release"
}

$stagedGuiExe = Join-Path $DistDir "tree_metrics_gui.exe"
Write-Host ("Running windeployqt: {0}" -f $windeployqt)
& $windeployqt @deployArgs $stagedGuiExe
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed."
}

Copy-DllDirectory -SourcePath $PclBinDir -TargetPath $DistDir -Label "PCL"
Copy-DllDirectory -SourcePath $PdalBinDir -TargetPath $DistDir -Label "PDAL"

if (-not $SkipArchive.IsPresent) {
    $zipDirectory = Split-Path -Path $ZipPath -Parent
    if (-not (Test-Path -Path $zipDirectory)) {
        New-Item -ItemType Directory -Path $zipDirectory | Out-Null
    }

    if (Test-Path -Path $ZipPath) {
        Remove-Item -Path $ZipPath -Force
    }

    Compress-Archive -Path (Join-Path $DistDir "*") -DestinationPath $ZipPath
    Write-Host ("Created archive: {0}" -f $ZipPath)
}

Write-Host "Windows package staging finished."
Write-Host ("  DistDir : {0}" -f $DistDir)
