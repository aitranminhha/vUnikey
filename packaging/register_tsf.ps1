<#
.SYNOPSIS
    Dang ky vUnikeyTSF64.dll & vUnikeyTSF32.dll tren Windows 10/11 (chay voi quyen Administrator).
    - Copy ca 2 DLL vao C:\Program Files\vUnikey\
    - Cap quyen Read & Execute (RX) cho nhom ALL APPLICATION PACKAGES (*S-1-15-2-1)
      de cac ung dung UWP / Sandbox / Edge / Win11 Notepad load duoc TSF DLL.
    - Chay regsvr32 cho ca 64-bit va 32-bit (SysWOW64).
#>
#Requires -RunAsAdministrator
$ErrorActionPreference = "Stop"

$InstallDir = "C:\Program Files\vUnikey"
$ScriptDir  = Split-Path -Parent $MyInvocation.MyCommand.Path

if (-not (Test-Path $InstallDir)) {
    New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
}

$Dll64Src = Join-Path $ScriptDir "vUnikeyTSF64.dll"
$Dll32Src = Join-Path $ScriptDir "vUnikeyTSF32.dll"

if (-not (Test-Path $Dll64Src) -or -not (Test-Path $Dll32Src)) {
    throw "Khong tim thay vUnikeyTSF64.dll hoac vUnikeyTSF32.dll cung thu muc voi script nay."
}

Copy-Item $Dll64Src (Join-Path $InstallDir "vUnikeyTSF64.dll") -Force
Copy-Item $Dll32Src (Join-Path $InstallDir "vUnikeyTSF32.dll") -Force

# Cap quyen RX cho ALL APPLICATION PACKAGES (*S-1-15-2-1)
Write-Host "Cap quyen RX cho ALL APPLICATION PACKAGES..." -ForegroundColor Cyan
icacls $InstallDir /grant "*S-1-15-2-1:(OI)(CI)RX" /T /C | Out-Null

# Dang ky 64-bit TSF DLL
Write-Host "Dang ky vUnikeyTSF64.dll..." -ForegroundColor Cyan
& "$env:SystemRoot\System32\regsvr32.exe" /s (Join-Path $InstallDir "vUnikeyTSF64.dll")
if ($LASTEXITCODE -ne 0) {
    throw "regsvr32 64-bit that bai (exit code $LASTEXITCODE)."
}

# Dang ky 32-bit TSF DLL (cho ung dung 32-bit tren WOW64)
if (Test-Path "$env:SystemRoot\SysWOW64\regsvr32.exe") {
    Write-Host "Dang ky vUnikeyTSF32.dll..." -ForegroundColor Cyan
    & "$env:SystemRoot\SysWOW64\regsvr32.exe" /s (Join-Path $InstallDir "vUnikeyTSF32.dll")
    if ($LASTEXITCODE -ne 0) {
        throw "regsvr32 32-bit that bai (exit code $LASTEXITCODE)."
    }
}

Write-Host "HOAN TAT! Da dang ky vUnikey (TSF) trong Settings -> Time & language -> Vietnamese." -ForegroundColor Green
Write-Host "Luu y: Dang xuat/dang nhap lai (hoac mo lai app) de tat ca ung dung nhan TSF moi." -ForegroundColor Yellow
