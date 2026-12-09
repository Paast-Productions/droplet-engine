import "Modules/PushConstants.md.slang"; // Push Constants
import "Modules/View.md.slang";

struct FSInput 
{
    float4 pos : SV_Position;
    float4 wPos;
    float4 fragNormal;
    float2 fragTexCoord;
};

layout(set = 2, binding = 0) Sampler2D textureArr[];

float Hash31(float3 p)
{
    p = frac(p * 0.1031);
    p += dot(p, p.xyz + 33.33);
    return frac((p.x + p.y) * p.z);
}

// Takes a position in 3D space and takes eight corners where the sampleposition
// exist and interpolate a value between them

float ValueNoise(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);

    float3 u = f * f * (3.0 - 2.0 * f);

    float n000 = Hash31(i + float3(0,0,0));
    float n100 = Hash31(i + float3(1,0,0));
    float n010 = Hash31(i + float3(0,1,0));
    float n110 = Hash31(i + float3(1,1,0));

    float n001 = Hash31(i + float3(0,0,1));
    float n101 = Hash31(i + float3(1,0,1));
    float n011 = Hash31(i + float3(0,1,1));
    float n111 = Hash31(i + float3(1,1,1));

    float x00 = lerp(n000, n100, u.x);
    float x10 = lerp(n010, n110, u.x);
    float x01 = lerp(n001, n101, u.x);
    float x11 = lerp(n011, n111, u.x);

    float y0 = lerp(x00, x10, u.y);
    float y1 = lerp(x01, x11, u.y);

    return lerp(y0, y1, u.z);
}

// Runs the Noise three times to get more "levels" of detail
// This results in more detailing in some areas

float FractalNoise(float3 p)
{
    float noise = 0.0;
    float amplitude = 0.5;
    float frequency = 1.0;
    float totalAmplitude = 0.0;

    for (int i = 0; i < 3; i++)
    {
        float sample = ValueNoise(p * frequency);

        noise += sample * amplitude;
        totalAmplitude += amplitude;

        frequency *= 2.0;
        
        amplitude *= 0.5;
    }

    return noise / totalAmplitude;
}


[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET
{
    
    float3 pos = vertIn.wPos.xyz;
    
    // move input pos with time to create a moving cloud
    float3 animatedPos = pos * 0.12 + float3(camera.time * 0.1, camera.time * 0.01, camera.time * 0.05);
    float3 normal = normalize(vertIn.fragNormal.xyz);
    float3 viewDir = normalize(camera.position.xyz - vertIn.wPos.xyz);

    // Create a warp value that distort the position to create more of a depth feel
    // instead of solely relying on texture based density
    float3 warp = float3(
        FractalNoise(animatedPos + float3(1.7, 0.0, 0.0)),
        FractalNoise(animatedPos + float3(0.0, 4.2, 0.0)),
        FractalNoise(animatedPos + float3(0.0, 0.0, 7.3))
    );

    float warpStrength = 1.5;

    // Create the noise to base our density on
    float macroNoise = FractalNoise(animatedPos + (warp - 0.5) * warpStrength);
    float detailNoise = FractalNoise(animatedPos * 2.0 + float3(3.1, 1.7, 5.2));

    // Calculate density of the fog
    // soft transition between the two values in smoothstep function,
    // lower the first threshold will return 0 and above the second threshold
    // returns 1, meaning that higher first value will lead to more gaps and lower second value
    // leads to more of the cloud fully filled
    float macroDensity = smoothstep(0.35, 0.45, macroNoise);
    float detailDensity = smoothstep(0.15, 0.80, detailNoise);
    float density = macroDensity * lerp(0.75, 1.0, detailDensity);
    
    // Create a stronger fog at the center by doing "diffuse" calculations
    // with normal and view vector
    float edgeFade = pow(abs(dot(normal, viewDir)), 3.0);

    float edgeBreakup = FractalNoise(animatedPos * 1.5 + float3(5.7, 1.3, 8.1));
    edgeBreakup = smoothstep(0.25, 0.75, edgeBreakup);
    
    float alpha = density * 0.28 * edgeFade * edgeBreakup;

    // interpolate between two colors to create more variations and more
    // cloud like feeling
    float3 fogColorA = float3(0.45, 0.04, 0.40);
    float3 fogColorB = float3(0.58, 0.10, 0.48);
    float3 fogColor = lerp(fogColorA, fogColorB, density);
    
    // The color is barely visible, multiply with this value to make it brighter
    float brightness = 4.0;

    fogColor *= brightness;

    return float4(fogColor, alpha);
    
}
