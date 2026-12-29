# Makes the short sounds with which the tests check the decoders. Only needed to change them. Needs ffmpeg.
# Usage: powershell -ExecutionPolicy Bypass -File scripts\MakeTestSounds.ps1
$ErrorActionPreference = 'Stop'
$folder = Join-Path (Split-Path $PSScriptRoot) 'tests\Mirrie.Audio.Tests\Sounds'

# Two seconds, on the left 441 and on the right 662 vibrations a second.
$tones = 'aevalsrc=0.5*sin(2*PI*441*t)|0.4*sin(2*PI*662*t):s=44100:d=2'
$halves = @{ first = 'atrim=end_sample=44100'; second = 'atrim=start_sample=44100,asetpts=PTS-STARTPTS' }

function New-Sound([string]$Name, [string[]]$Options) {
    & ffmpeg -hide_banner -loglevel error -y -bitexact @Options (Join-Path $folder $Name)
    if ($LASTEXITCODE -ne 0) { throw "ffmpeg could not make $Name" }
}

foreach ($half in $halves.Keys) {
    $source = @('-f', 'lavfi', '-i', "$tones,$($halves[$half])")
    New-Sound "$half.mp3" ($source + @('-c:a', 'libmp3lame', '-b:a', '192k'))
    New-Sound "$half.ogg" ($source + @('-c:a', 'libvorbis', '-q:a', '5', '-metadata', 'title=Tones', '-metadata', 'artist=Mirrie'))
    New-Sound "$half.flac" ($source + @('-c:a', 'flac'))
}
# Without the first piece that tells how long the file is.
New-Sound 'plain.mp3' @('-f', 'lavfi', '-i', $tones, '-c:a', 'libmp3lame', '-b:a', '128k', '-write_xing', '0')
# Only the speaker in front in the middle can be heard.
New-Sound 'surround.flac' @('-f', 'lavfi', '-i', 'aevalsrc=0|0|0.5*sin(2*PI*441*t)|0|0|0:s=48000:d=1:c=5.1', '-c:a', 'flac')
