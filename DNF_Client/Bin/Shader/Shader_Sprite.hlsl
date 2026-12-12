#include "../../../Shader/Default.hlsl"

/* 2D sprite quad : world (pixel units) -> g_matViewProj (camera). Alpha blend, no cull (X flip)            */
/* Depth buffer decides front / back. Transparent pixels are discarded so they do not write depth.     */

/* Area inside the sheet (u0, v0, u1, v1). Default = whole texture */
cbuffer g_SpriteBuffer
{
    float4 g_vUVRect = { 0.f, 0.f, 1.f, 1.f };
};

struct VS_IN
{
    float3 vPosition : POSITION;
    float2 vTexcoord : TEXCOORD0;
};

struct VS_OUT
{
    float4 vPosition : SV_Position;
    float2 vTexcoord : TEXCOORD0;
};

VS_OUT VS_MAIN(VS_IN In)
{
    VS_OUT Out;

    vector vPosition = mul(vector(In.vPosition, 1.f), g_matWorld);
    Out.vPosition = mul(vPosition, g_matViewProj);
    Out.vTexcoord = lerp(g_vUVRect.xy, g_vUVRect.zw, In.vTexcoord);

    return Out;
}

float4 PS_MAIN(VS_OUT In) : SV_Target
{
    float4 Color = g_Texture.Sample(ClampSampler, In.vTexcoord);

    if (Color.a < 0.01f)
        discard;

    return Color;
}

technique11 DefaultTechnique
{
    pass Default
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_Default, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_MAIN()));
    }
}
