#ifndef MUSIC_HLSLI
#define MUSIC_HLSLI

#include "Frame.hlsli"

// The spectra of the last steps, one line for each. Low tones are on the left.
Texture2D<float> SoundHistory : register(t1);

// How strong a tone was, from 0 for the lowest to 1 for the highest, so many seconds ago.
float SoundAt(float tone, float secondsAgo)
{
    float2 size;
    SoundHistory.GetDimensions(size.x, size.y);
    const float2 place = float2(0.5 + saturate(tone) * (size.x - 1), Step - 0.5 + StepShare - min(secondsAgo * 60, size.y - 2));
    // Lines wrap around, tones do not.
    return SoundHistory.SampleLevel(Tiled, place / size, 0);
}

#endif
