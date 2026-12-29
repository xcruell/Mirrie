# Restores the NuGet packages and builds Mirrie for x64.
# Usage: powershell -ExecutionPolicy Bypass -File build.ps1 [-Configuration Release]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\Slipway.ps1"

foreach ($name in 'Mirrie.App', 'Mirrie.Render') {
    Invoke-MSBuild -Project "$PSScriptRoot\src\$name\$name.vcxproj" -Configuration $Configuration
}
Write-Host "Build succeeded ($Configuration)." -ForegroundColor Green
