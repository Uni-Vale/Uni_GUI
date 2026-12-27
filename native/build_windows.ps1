#Requires -Version 5.1
<#
.SYNOPSIS
    Запускает build_windows.py; все параметры передаются ему как есть.
.EXAMPLE
    .\build_windows.ps1 --qt-dir C:\Qt\6.8.2\msvc2022_64 --tests
#>
$ErrorActionPreference = "Stop"
$python = Get-Command py, python, python3 -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $python) { Write-Error "Python 3.8+ not found. Install it from python.org." }
& $python.Source (Join-Path $PSScriptRoot "build_windows.py") @args
exit $LASTEXITCODE
