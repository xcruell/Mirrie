#ifndef RELIEF_HLSLI
#define RELIEF_HLSLI

// How a wet, uneven surface shines that is seen from straight above. normal.z points to the viewer.
float Gloss(float3 normal, float3 light, float sharpness)
{
    return pow(saturate(dot(reflect(float3(0, 0, -1), normal), normalize(light))), sharpness);
}

#endif
