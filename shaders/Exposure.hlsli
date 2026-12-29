#ifndef EXPOSURE_HLSLI
#define EXPOSURE_HLSLI

// x is how bright the picture was over the last seconds, on average. 0 before the first one.
struct Brightness
{
    float usual;
};

// Dark pictures get brighter and bright ones darker, but only by half: a calm part should stay calmer.
float ExposureFor(Brightness brightness)
{
    return clamp(pow(0.17 / max(brightness.usual, 0.01), 0.5), 0.4, 2);
}

#endif
