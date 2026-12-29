# Builds Mirrie from scratch and puts everything it needs into one folder, a zip file and a single program.
# Usage: powershell -ExecutionPolicy Bypass -File package.ps1
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\Slipway.ps1"
. "$slipway\scripts\ProgramPackage.ps1"

New-ProgramPackage -Repository $PSScriptRoot -Name 'Mirrie'
