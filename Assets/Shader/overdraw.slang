[shader("vertex")]
float4 vMain(float3 position : POSITION) : SV_Position
{
    return float4(position, 1.0);
}

[shader("fragment")]
float4 fMain() : SV_Target
{
    // The channels saturate at roughly 10, 50, and 200 overlapping fragments.
    return float4(0.02, 0.005, 0.1, 0.0);
}
