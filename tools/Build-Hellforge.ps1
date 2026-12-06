param([switch]$LauncherOnly, [switch]$RecompileShaders, [switch]$CheckOnly, [switch]$ForceRebuild,
    [switch]$TestsOff, [ValidateRange(1, 64)][int]$ParallelJobs = 8)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Build-Common.ps1')
$root = Split-Path $PSScriptRoot -Parent
$transcribing = $false
$log = $null
$errorLog = Join-Path $root 'build-errors.txt'
$buildFailed = $false
$failureMessage = $null
try {
    if ($LauncherOnly -and $ForceRebuild) { throw 'A full native rebuild cannot use -LauncherOnly. Use Build-Hellforge.bat -LauncherOnly to repackage an existing engine.' }
    if ($LauncherOnly -and $RecompileShaders) { throw 'Use -RecompileShaders without -LauncherOnly so the regenerated shaders are compiled into the engine.' }
    $logDirectory = Join-Path $root 'build\one-click'
    New-Item -ItemType Directory -Force -Path $logDirectory | Out-Null
    $log = Join-Path $logDirectory ('build-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss-fff') + '-UTC.log')
    Start-Transcript -LiteralPath $log | Out-Null
    $transcribing = $true
    $compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
    if (!(Test-Path -LiteralPath $compiler)) { throw 'Windows .NET Framework C# compiler was not found.' }
    if (!$LauncherOnly) {
        $cmake = Find-HellforgeCMake
        Write-Host "CMake: $cmake"
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (!(Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio C++ Build Tools are required. See BUILDING.md.' }
        $install = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (!$install) { throw 'Visual Studio C++ tools are missing. See BUILDING.md.' }
        if (!(Test-Path -LiteralPath (Join-Path $install 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'))) {
            throw 'The existing release build requires Visual Studio CMake support. Add it in the Visual Studio Installer.'
        }
    } elseif (!(Test-Path -LiteralPath (Join-Path $root 'build\Release\doom.exe'))) {
        throw 'No existing engine found. Run Build-Hellforge.bat without -LauncherOnly first.'
    }
    foreach ($resource in @('DiggingMaterials.wad','hero.png','graphics.cfg','mods\FluidWeapons.pk3','mods\FluidWeapons-SFX.pk3','mods\FluidMonsters.pk3')) {
        if (!(Test-Path -LiteralPath (Join-Path $root "launcher\$resource"))) { throw "Missing local build resource: launcher\$resource" }
    }
    if ($RecompileShaders) {
        $shaderArguments = @('-NoProfile','-ExecutionPolicy','Bypass','-File',(Join-Path $PSScriptRoot 'Recompile-Shaders.ps1'))
        if ($CheckOnly) { $shaderArguments += '-CheckOnly' }
        & powershell.exe @shaderArguments
        if ($LASTEXITCODE) { throw 'Shader step failed. Engine and launcher build skipped.' }
    }
    if ($ForceRebuild) { Write-Host 'Mode: forced full native rebuild (--clean-first), then launcher. Source timestamps do not skip compilation.' }
    if ($CheckOnly) { Write-Host 'PASS: build prerequisites found. No cleaning or compilation performed.' }
    else {
        Write-Host 'Building HELLFORGE. Close the game and launcher before compiling.'
        $arguments = @{}
        if ($LauncherOnly) { $arguments.LauncherOnly = $true }
        if ($ForceRebuild) { $arguments.ForceRebuild = $true }
        if ($TestsOff) { $arguments.TestsOff = $true }
        $arguments.ParallelJobs = $ParallelJobs
        & (Join-Path $root 'launcher\build.ps1') @arguments
        if ($LASTEXITCODE) { throw "Build failed (exit $LASTEXITCODE)." }
        Write-Host 'SUCCESS: dist\DOOM-Hellforge.exe'
        Write-Host 'Engine: build\Release\doom.exe; matching symbols: build\Release\doom.pdb'
    }
    Write-Host "Log: $log"
} catch {
    $buildFailed = $true
    $failureMessage = $_.Exception.Message
    Write-Host "ERROR: $failureMessage" -ForegroundColor Red
    if ($log) { Write-Host "Log: $log" }
} finally {
    if ($transcribing) { Stop-Transcript | Out-Null }
}

# Summarize the completed transcript after it has been flushed and closed.
# Preserve diagnostic continuation lines, but suppress duplicate error lines.
try {
    $errors = New-Object 'System.Collections.Generic.List[string]'
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    $inDiagnostic = $false
    if ($buildFailed -and $log -and (Test-Path -LiteralPath $log)) {
        foreach ($line in [System.IO.File]::ReadLines($log)) {
            if ($line -match '^\s*(?:\d+>\s*)?0\s+error\(s\)\s*$') {
                $inDiagnostic = $false
            } elseif ($line -match '(?i)\b(?:fatal\s+)?error\b|\bCMake Error\b|\bFAILED:') {
                $key = $line.Trim()
                $inDiagnostic = $seen.Add($key)
                if ($inDiagnostic) { $errors.Add($line) }
            } elseif ($inDiagnostic -and $line -match '^\s+\S' -and
                      $line -notmatch '^\s*(?:\d+>\s*)?(?:warning\b|\*{3,})') {
                $errors.Add($line)
            } else {
                $inDiagnostic = $false
            }
        }
    }
    if ($buildFailed -and $failureMessage -and $seen.Add("ERROR: $failureMessage")) {
        $errors.Add("ERROR: $failureMessage")
    }
    if ($errors.Count -eq 0) {
        if ($buildFailed) { $errors.Add('Build failed without a captured diagnostic. See the full log.') }
        elseif ($CheckOnly) { $errors.Add('Prerequisite check completed; no build was run.') }
        else { $errors.Add('No errors. Build completed successfully.') }
    }
    if ($log) { $errors.Add(''); $errors.Add("Full log: $log") }
    [System.IO.File]::WriteAllLines($errorLog, $errors, [System.Text.UTF8Encoding]::new($false))
    Write-Host "Error summary: $errorLog"
} catch {
    Write-Host "ERROR: Could not write error summary: $($_.Exception.Message)" -ForegroundColor Red
    $buildFailed = $true
}
if ($buildFailed) { exit 1 }
