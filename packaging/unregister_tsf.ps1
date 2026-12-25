<#
.SYNOPSIS
    Go dang ky vUnikeyTSF64.dll & vUnikeyTSF32.dll sach se tren Windows 10/11 (chay voi quyen Administrator).
#>
#Requires -RunAsAdministrator
$ErrorActionPreference = "Continue"

$InstallDir = "C:\Program Files\vUnikey"
$Dll64 = Join-Path $InstallDir "vUnikeyTSF64.dll"
$Dll32 = Join-Path $InstallDir "vUnikeyTSF32.dll"

if (Test-Path $Dll64) {
    Write-Host "Go dang ky vUnikeyTSF64.dll..." -ForegroundColor Cyan
    & "$env:SystemRoot\System32\regsvr32.exe" /u /s $Dll64
}

if ((Test-Path $Dll32) -and (Test-Path "$env:SystemRoot\SysWOW64\regsvr32.exe")) {
    Write-Host "Go dang ky vUnikeyTSF32.dll..." -ForegroundColor Cyan
    & "$env:SystemRoot\SysWOW64\regsvr32.exe" /u /s $Dll32
}

Write-Host "Da go dang ky vUnikeyTSF. Neu DLL dang bi app khoa, vui long khoi dong lai may truoc khi xoa thu muc." -ForegroundColor Green
