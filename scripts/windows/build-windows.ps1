[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",

    [string]$SourceDir = (Join-Path $PSScriptRoot "..\.."),

    [string]$BuildDir = "",

    [string]$Generator = "Visual Studio 17 2022",

    [ValidateSet("x64", "Win32", "ARM64")]
    [string]$Architecture = "x64",

    [string]$QtRoot = $env:QT_ROOT,

    [string]$Qt6Dir = $env:Qt6_DIR,

    [string]$PclDir = $env:PCL_DIR,

    [string]$Eigen3Dir = $env:EIGEN3_DIR,

    [string]$PdalDir = $env:PDAL_DIR,

    [switch]$DisableGui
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

function Add-CMakeCacheArgument {
    param(
        [Parameter(Mandatory = $true)]
        [System.Collections.Generic.List[string]]$Arguments,
        [Parameter(Mandatory = $true)]
        [string]$Name,
        [string]$Value
    )

    if (-not [string]::IsNullOrWhiteSpace($Value)) {
        $Arguments.Add("-D$Name=$Value")
    }
}

$SourceDir = Resolve-RequiredDirectory -PathValue $SourceDir -ArgumentName "SourceDir"

if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    $BuildDir = Join-Path $SourceDir ("build-win-" + $Config.ToLowerInvariant())
}

if (-not (Test-Path -Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
}
$BuildDir = Resolve-RequiredDirectory -PathValue $BuildDir -ArgumentName "BuildDir"

if ([string]::IsNullOrWhiteSpace($Qt6Dir) -and -not [string]::IsNullOrWhiteSpace($QtRoot)) {
    $qtCandidate = Join-Path $QtRoot "lib\cmake\Qt6"
    if (Test-Path -Path $qtCandidate) {
        $Qt6Dir = $qtCandidate
    }
}

$Qt6Dir = Resolve-RequiredDirectory -PathValue $Qt6Dir -ArgumentName "Qt6Dir"
$PclDir = Resolve-RequiredDirectory -PathValue $PclDir -ArgumentName "PCL_DIR"
$Eigen3Dir = Resolve-RequiredDirectory -PathValue $Eigen3Dir -ArgumentName "Eigen3_DIR"
$PdalDir = Resolve-OptionalDirectory -PathValue $PdalDir

$configureArgs = [System.Collections.Generic.List[string]]::new()
$configureArgs.AddRange(@(
    "-S", $SourceDir,
    "-B", $BuildDir,
    "-G", $Generator,
    "-A", $Architecture,
    "-DCMAKE_BUILD_TYPE=$Config"
))

if ($DisableGui.IsPresent) {
    $configureArgs.Add("-DTREE_METRICS_BUILD_GUI=OFF")
}
else {
    $configureArgs.Add("-DTREE_METRICS_BUILD_GUI=ON")
}

Add-CMakeCacheArgument -Arguments $configureArgs -Name "Qt6_DIR" -Value $Qt6Dir
Add-CMakeCacheArgument -Arguments $configureArgs -Name "PCL_DIR" -Value $PclDir
Add-CMakeCacheArgument -Arguments $configureArgs -Name "Eigen3_DIR" -Value $Eigen3Dir
Add-CMakeCacheArgument -Arguments $configureArgs -Name "PDAL_DIR" -Value $PdalDir

Write-Host "Configuring Windows build..."
Write-Host ("  SourceDir : {0}" -f $SourceDir)
Write-Host ("  BuildDir  : {0}" -f $BuildDir)
Write-Host ("  Config    : {0}" -f $Config)
Write-Host ("  Generator : {0}" -f $Generator)
Write-Host ("  Platform  : {0}" -f $Architecture)

& cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    throw "CMake configure failed."
}

$buildArgs = @(
    "--build", $BuildDir,
    "--config", $Config,
    "--parallel"
)

Write-Host "Building Windows targets..."
& cmake @buildArgs
if ($LASTEXITCODE -ne 0) {
    throw "CMake build failed."
}

Write-Host "Windows build finished."
Write-Host ("  GUI output guess : {0}" -f (Join-Path $BuildDir (Join-Path $Config "tree_metrics_gui.exe")))
Write-Host ("  CLI output guess : {0}" -f (Join-Path $BuildDir (Join-Path $Config "tree_metrics_demo.exe")))
