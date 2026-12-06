@echo off
setlocal EnableDelayedExpansion

REM ============================================================
REM  Paths
REM ============================================================
set "SRC=F:\Programming\C\HellForge-Doom-main\duct-tape-doom-main"
set "OUTDIR=F:\Programming\C\HellForge-Doom-main\temp-implement"
set "ZIPNAME=HellForge-Doom.zip"
set "ZIP=%OUTDIR%\%ZIPNAME%"
set "STAGE=%TEMP%\hfdoom_stage_%RANDOM%"

if not exist "%OUTDIR%" mkdir "%OUTDIR%"
if exist "%ZIP%" del /f /q "%ZIP%"
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%"

echo Staging files...

REM ============================================================
REM  1) Include ONLY: weapons, monsters, linuxdoom-1.10
REM ============================================================
for %%D in (weapons monsters linuxdoom-1.10) do (
    if exist "%SRC%\%%D" (
        xcopy "%SRC%\%%D" "%STAGE%\%%D\" /E /I /H /Y /Q >nul
    ) else (
        echo [WARN] Missing folder: %SRC%\%%D
    )
)

REM ============================================================
REM  2) platform\ -> everything EXCEPT assets\ folder and
REM     gpu_shaders.h / *.zip files (case-insensitive)
REM ============================================================
if exist "%SRC%\platform" (
    robocopy "%SRC%\platform" "%STAGE%\platform" /E /COPY:DAT /R:1 /W:1 ^
        /XD "%SRC%\platform\assets" ^
        /XF "%SRC%\platform\gpu_shaders.h" "*.zip" >nul
    if errorlevel 8 (
        echo [ERROR] robocopy failed copying platform
        goto :cleanup_fail
    )
) else (
    echo [WARN] Missing folder: %SRC%\platform
)

REM ============================================================
REM  Create STORE-ONLY zip via .NET (no compression)
REM ============================================================
echo Creating store-only zip...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference='Stop';" ^
  "Add-Type -AssemblyName System.IO.Compression;" ^
  "Add-Type -AssemblyName System.IO.Compression.FileSystem;" ^
  "$stage='%STAGE%'; $zip='%ZIP%';" ^
  "if (Test-Path $zip) { Remove-Item $zip -Force };" ^
  "$fs=[System.IO.File]::Open($zip,[System.IO.FileMode]::CreateNew);" ^
  "$archive=New-Object System.IO.Compression.ZipArchive($fs,[System.IO.Compression.ZipArchiveMode]::Create,$false);" ^
  "$base=(Resolve-Path $stage).Path.TrimEnd('\');" ^
  "Get-ChildItem -LiteralPath $stage -Recurse -File | ForEach-Object {" ^
  "  $full=$_.FullName; $rel=$full.Substring($base.Length+1).Replace('\','/');" ^
  "  $entry=$archive.CreateEntry($rel,[System.IO.Compression.CompressionLevel]::NoCompression);" ^
  "  $es=$entry.Open(); $src=[System.IO.File]::OpenRead($full);" ^
  "  $src.CopyTo($es); $src.Dispose(); $es.Dispose() };" ^
  "$archive.Dispose(); $fs.Dispose();"

if errorlevel 1 (
    echo [ERROR] Zip creation failed.
    goto :cleanup_fail
)

echo.
echo Done: %ZIP%
rmdir /s /q "%STAGE%"
exit /b 0

:cleanup_fail
if exist "%STAGE%" rmdir /s /q "%STAGE%"
exit /b 1