# Draws a whole song without a window and puts an overview into build\preview\<Style>.png: pictures from all over the
# song, some that follow directly, and the music as a curve.
# Usage: powershell -ExecutionPolicy Bypass -File render.ps1 -Style Wormhole -Song test.wav -Seed 7
param(
    [string]$Style = 'Wormhole',
    [Parameter(Mandatory)]
    [string]$Song,
    [uint64]$Seed = 1,
    [ValidateRange(0, 1)]
    [double]$Trip = 0.5,
    # Lines of the pictures before they are made smaller for the overview.
    [ValidateRange(180, 2160)]
    [int]$Height = 720,
    [ValidateRange(2, 8)]
    [int]$Columns = 3,
    # A second style that works on the picture as well.
    [string]$Companion = '',
    # Goes over to other styles, as often as possible.
    [switch]$Changes,
    # An image that appears in the picture and gives it its colors.
    [string]$Cover = '',
    # With the flash protection.
    [switch]$Guarded
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\Slipway.ps1"

$file = (Resolve-Path -LiteralPath $Song).Path
Invoke-MSBuild -Project "$PSScriptRoot\src\Mirrie.Render\Mirrie.Render.vcxproj" -Configuration 'Release'
$name = $Style
if ($Companion) { $name += "+$Companion" }
if ($Changes) { $name += '-changes' }
if ($Cover) { $Cover = (Resolve-Path -LiteralPath $Cover).Path; $name += '-cover' }
$output = "$PSScriptRoot\build\preview\$name.png"
New-Item -ItemType Directory -Force (Split-Path $output) | Out-Null
$shareText = $Trip.ToString([Globalization.CultureInfo]::InvariantCulture)
& "$PSScriptRoot\build\Release\Mirrie.Render\Mirrie.Render.exe" -style $Style -song $file -output $output `
    -seed $Seed -trip $shareText -height $Height -columns $Columns -guarded ([int]$Guarded.IsPresent) `
    -changes ([int]$Changes.IsPresent) -companion $Companion -cover $Cover
if ($LASTEXITCODE -ne 0) { throw "Drawing failed (exit code $LASTEXITCODE)." }
