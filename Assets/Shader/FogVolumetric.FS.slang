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
// exist and interpolate a value between thems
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


// Checks how the ray hits the sphere. By calculating orthogonal projection
// the position of the two intersection points can be calculated with pythagoras
float2 RaySphereIntersection(
    float3 rayOrigin,
    float3 rayDir,
    float3 sphereCenter,
    float radius)
{
    float3 oc = rayOrigin - sphereCenter;
    
    float b = dot(oc, rayDir);
    float c = dot(oc, oc) - radius * radius;

    float h = b * b - c;

    if (h < 0.0)
    {
        return float2(-1.0, -1.0);
    }
    h = sqrt(h);

    return float2(-b - h, -b + h);
}

[shader("fragment")]
float4 main(FSInput vertIn) : SV_TARGET
{
    // Hardcoded position and radius for now since we don't want to
    // add extra technical debt on adding this position dynamically
    // through pushconstants
    // -14.168 -192.878 -208.775
    float3 sphereCenter = float3(-14.899, -183.459, -206.901);
    float sphereRadius = 80;

    float3 rayOrigin = camera.position.xyz;
    float3 rayDir = normalize(vertIn.wPos.xyz - rayOrigin);

    float2 hit = RaySphereIntersection(
        rayOrigin,
        rayDir,
        sphereCenter,
        sphereRadius
    );

    float tEntry = max(hit.x, 0.0);
    float tExit = hit.y;

    if (tExit <= tEntry)
    {
        discard;
    }

    int steps = 32;
    float stepSize = (tExit - tEntry) / steps;
    float transmittance = 1.0;

    float noiseScale = 0.25;
    float fogDensity = 0.50;

    // Since this is a pixel shader, check from every pixel
    // how much fog each ray hits and calculate the new transmittance from each hit
    // If no fog is ever hit, the transmittance will be 1 and therefore alpha = 0 resulting in
    // full transparency.
    for (int i = 0; i < steps; i++)
    {
        float t = tEntry + (i + 0.5) * stepSize;

        float3 samplePos = rayOrigin + rayDir * t;

        float3 animatedPos = samplePos  * noiseScale + float3(camera.time * 0.05, 0.0, camera.time * 0.04);
        
        float noise = FractalNoise(animatedPos);

        float density = smoothstep(0.3, 0.7, noise);
        density *= 0.5;

        float normalizedDistance = length(samplePos - sphereCenter) / sphereRadius;

        // reduce the density when located close to the edge
        float edgeFade = 1.0 - smoothstep(0.3, 1.0, normalizedDistance);
        density *= edgeFade * fogDensity;

        // Beer-Laberts law, further steps will affect less so that fog is more based on the noise
        // instead of samples.
        transmittance *= exp(-density * stepSize);

        if(transmittance < 0.01)
        {
            break;
        }
    }

    float alpha = 1.0 - transmittance;

    float3 fogColor = float3(0.5, 0.1, 0.4);

    return float4(fogColor, alpha);
}
