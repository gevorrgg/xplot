<#
.SYNOPSIS
    Installs every build dependency, builds XPlot and creates
    the Windows installer.

.DESCRIPTION
    Works on a clean Windows 10/11 machine. Missing tools are installed with
    winget (you may see a few administrator prompts):

      * Visual Studio 2022 Build Tools with the C++ workload (MSVC compiler)
      * CMake 3.28 or newer
      * NSIS, which builds the installer

    The C++ libraries (SFML, ImGui, muparser) are downloaded by CMake.
    The results are written to build\packages:

      XPlot-<version>-Windows.exe   installer: Program Files,
                                    Start menu and desktop
                                    shortcuts, uninstaller
      XPlot-<version>-Windows.zip   portable version

.EXAMPLE
    .\packaging\package.ps1
    Or double-click packaging\package.bat.
#>
[CmdletBinding()]
param(
    [string] $BuildDir = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build'),
    [ValidateSet('Release', 'RelWithDebInfo', 'Debug')]
    [string] $Config = 'Release'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$MinCMakeVersion = [version]'3.28.0'
$MinVisualStudio = '[17.6,)'   # MSVC 19.36: first with the C++23 features we use
$WingetAlreadyInstalled = -1978335189

function Write-Step([string] $Message) { Write-Host "==> $Message" -ForegroundColor Cyan }
function Stop-WithError([string] $Message) {
    Write-Host "error: $Message" -ForegroundColor Red
    exit 1
}

# Runs a native program and stops if it fails.
function Invoke-Native([string] $Program, [string[]] $Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { Stop-WithError "$([IO.Path]::GetFileName($Program)) failed (exit code $LASTEXITCODE)" }
}

# Picks up PATH changes made by installers during this session.
function Update-SessionPath {
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = "$machine;$user"
}

function Install-WithWinget([string] $Id, [string[]] $Extra = @()) {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
        Stop-WithError ("winget is not available. Install 'App Installer' from the Microsoft Store " +
                        "(https://aka.ms/getwinget), then run this script again.")
    }
    Write-Step "Installing $Id (this can take several minutes)"
    & winget install --id $Id --exact --accept-package-agreements --accept-source-agreements @Extra
    if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne $WingetAlreadyInstalled) {
        Stop-WithError "winget could not install $Id (exit code $LASTEXITCODE)"
    }
    Update-SessionPath
}

# ---------------------------------------------------------------------------
# Compiler: MSVC from Visual Studio 2022 (any edition) or its Build Tools
# ---------------------------------------------------------------------------
function Find-VisualStudio {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { return $null }
    $path = & $vswhere -latest -products * -version $MinVisualStudio `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($path) { return $path } else { return $null }
}

function Initialize-Compiler {
    $vs = Find-VisualStudio
    if (-not $vs) {
        Install-WithWinget 'Microsoft.VisualStudio.2022.BuildTools' @(
            '--override',
            ('--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools ' +
             '--add Microsoft.VisualStudio.Component.VC.Redist.14.Latest --includeRecommended'))
        $vs = Find-VisualStudio
        if (-not $vs) {
            Stop-WithError ("The C++ compiler is still missing. Open 'Visual Studio Installer', update it " +
                            "to 17.6 or newer and add the 'Desktop development with C++' workload.")
        }
    }
    Write-Step "Compiler: Visual Studio at $vs"
}

# ---------------------------------------------------------------------------
# CMake
# ---------------------------------------------------------------------------
function Get-CMakeVersion([string] $Program) {
    $line = (& $Program --version | Select-Object -First 1)
    if ($line -match '(\d+\.\d+\.\d+)') { return [version]$Matches[1] }
    return [version]'0.0.0'
}

function Find-CMake {
    $candidates = @()
    $command = Get-Command cmake -ErrorAction SilentlyContinue
    if ($command) { $candidates += $command.Source }
    $candidates += Join-Path $env:ProgramFiles 'CMake\bin\cmake.exe'
    foreach ($candidate in $candidates) {
        if ((Test-Path $candidate) -and ((Get-CMakeVersion $candidate) -ge $MinCMakeVersion)) {
            return $candidate
        }
    }
    return $null
}

function Initialize-CMake {
    $cmake = Find-CMake
    if (-not $cmake) {
        Install-WithWinget 'Kitware.CMake' @('--silent')
        $cmake = Find-CMake
        if (-not $cmake) {
            # An older CMake was installed before: upgrade it.
            & winget upgrade --id Kitware.CMake --exact --accept-package-agreements --accept-source-agreements
            Update-SessionPath
            $cmake = Find-CMake
        }
        if (-not $cmake) { Stop-WithError "CMake $MinCMakeVersion or newer could not be installed." }
    }
    Write-Step "CMake: $cmake ($(Get-CMakeVersion $cmake))"
    return $cmake
}

# ---------------------------------------------------------------------------
# NSIS (installer builder)
# ---------------------------------------------------------------------------
function Find-Makensis {
    $command = Get-Command makensis -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    foreach ($root in @(${env:ProgramFiles(x86)}, $env:ProgramFiles)) {
        $candidate = Join-Path $root 'NSIS\makensis.exe'
        if (Test-Path $candidate) { return $candidate }
    }
    return $null
}

function Initialize-Nsis {
    $makensis = Find-Makensis
    if (-not $makensis) {
        Install-WithWinget 'NSIS.NSIS' @('--silent')
        $makensis = Find-Makensis
        if (-not $makensis) { Stop-WithError 'NSIS could not be installed.' }
    }
    # CMake and CPack look for makensis on PATH.
    $env:Path = "$(Split-Path $makensis);$env:Path"
    Write-Step "NSIS: $makensis"
}

# ---------------------------------------------------------------------------
# Build and package
# ---------------------------------------------------------------------------
Initialize-Compiler
$cmake = Initialize-CMake
$cpack = Join-Path (Split-Path $cmake) 'cpack.exe'
Initialize-Nsis

$architecture = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'ARM64' } else { 'x64' }

Write-Step 'Configuring (the first run downloads SFML, ImGui and muparser)'
$projectRoot = Split-Path $PSScriptRoot -Parent
Invoke-Native $cmake @('-S', $projectRoot, '-B', $BuildDir, '-A', $architecture, '-DGC_BUILD_TESTS=OFF')

Write-Step 'Building (the first build takes a few minutes)'
Invoke-Native $cmake @('--build', $BuildDir, '--config', $Config, '--target', 'xplot', '--parallel')

Write-Step 'Creating the installer'
Push-Location $BuildDir
try { Invoke-Native $cpack @('-C', $Config) } finally { Pop-Location }

$packages = Join-Path $BuildDir 'packages'
Write-Step "Done. Packages in ${packages}:"
Get-ChildItem $packages -File | ForEach-Object { Write-Host "    $($_.Name)" }
