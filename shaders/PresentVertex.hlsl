// One triangle that covers the whole target.
float4 main(uint number : SV_VertexID) : SV_Position
{
    return float4(number == 1 ? 3 : -1, number == 2 ? -3 : 1, 0, 1);
}
