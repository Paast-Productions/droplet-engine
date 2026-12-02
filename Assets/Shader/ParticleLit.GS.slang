import "Modules/PushConstants.md.slang"; // Push Constants

struct ViewProjection
{
    float4x4 view;
    float4x4 proj;
};

[[vk::binding(0, 0)]] ConstantBuffer<ViewProjection> viewProjection;

struct GSInput
{
    [[vk::location(0)]] float3 center : CENTER;
    [[vk::location(1)]] float4 color : COLOR;
    [[vk::location(2)]] float2 size : SIZE;
    [[vk::location(3)]] float rotation : ROTATION;
    [[vk::location(4)]] float2 billboardOffset : BILLBOARDOFFSET;
    [[vk::location(5)]] float4 uvRect : TEXCOORD1;
};

struct GSOutput
{
    float4 position : SV_Position;
    [[vk::location(0)]] float2 uv : TEXCOORD0;
    [[vk::location(1)]] float4 color : COLOR;
    [[vk::location(2)]] float3 worldPos : TEXCOORD2;
    [[vk::location(3)]] float3 normal : TEXCOORD3;
};

// the particle's share of the dome normal: 0 is flat, 1 is fully rounded
static const float ROUNDNESS = 0.75;

[shader("geometry")]
[maxvertexcount(4)]
void main(point GSInput input[1], inout TriangleStream<GSOutput> stream)
{
    const GSInput particle = input[0];

    const float3 centerView = mul(viewProjection.view, float4(particle.center, 1.0)).xyz;
    const float2 halfSize = particle.size * 0.5;
    const float s = sin(particle.rotation);
    const float c = cos(particle.rotation);

    // a row vector times the view matrix gives the camera's world axes (rows of the view's rotation)
    const float3 camRight = mul(float4(1.0, 0.0, 0.0, 0.0), viewProjection.view).xyz;
    const float3 camUp = mul(float4(0.0, 1.0, 0.0, 0.0), viewProjection.view).xyz;

    // each particle faces the viewer: its normal points from the particle to the camera, in world space
    const float3 facing = normalize(pc.cameraPos.xyz - particle.center);
    // a basis for this particle's facing, so the rounded normal stays perpendicular to it
    const float3 rightP = normalize(cross(camUp, facing));
    const float3 upP = cross(facing, rightP);

    // a strip in the order (-,-), (+,-), (-,+), (+,+)
    for (int i = 0; i < 4; i++)
    {
        const float2 corner = float2((i & 1) != 0 ? 1.0 : -1.0, (i & 2) != 0 ? 1.0 : -1.0);

        // scale by width and height first so the rotation turns the rectangle rather than stretching it
        const float2 offset = corner * halfSize;
        const float2 rotated = float2(c * offset.x - s * offset.y, s * offset.x + c * offset.y);

        // the billboard offset is in the camera plane, so it does not turn with the rotation
        const float2 shifted = rotated + particle.billboardOffset;
        GSOutput vertex;
        vertex.position = mul(viewProjection.proj, float4(centerView + float3(shifted, 0.0), 1.0));

        // image top (v = 0) is the quad's top; the particle's tile rect selects the part of the image shown
        const float2 unitUV = float2(corner.x * 0.5 + 0.5, 0.5 - corner.y * 0.5);
        vertex.uv = lerp(particle.uvRect.xy, particle.uvRect.zw, unitUV);
        vertex.color = particle.color;
        vertex.worldPos = particle.center + camRight * shifted.x + camUp * shifted.y;
        // the corners lie on the dome's rim, so their share of the dome is the in-plane direction, turned by the particle's rotation like the quad
        const float2 rotatedCorner = float2(c * corner.x - s * corner.y, s * corner.x + c * corner.y);
        const float3 cornerDome = normalize(rightP * rotatedCorner.x + upP * rotatedCorner.y);
        vertex.normal = normalize(lerp(facing, cornerDome, ROUNDNESS));
        stream.Append(vertex);
    }
    
    stream.RestartStrip();
}