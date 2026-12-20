#include "../../../Shader/Default.hlsl"

/* Boss room effects (Client::CPiuArena). One quad (CVIBuffer_Rect) draws either a sprite frame or a computed disc.  */
/*  - Sprite    : sprite.json frame (hazard warning image) times a color. Color alpha fades it out                   */
/*  - Disc      : a disc filling the quad (squash Y in the world matrix = floor ellipse). Soft edge, bright rim     */
/*  - *Add      : additive (glows : burst, orb glow, diamond glow, "_d" effect images)                             */
/*  - *Solid    : writes depth (boss body, orb body) so standing things sort with characters                       */
/* Floor layers and glows test depth but do not write it : hidden by characters in front, never hide each other.   */
/* Keep this file ASCII without BOM : fxc rejects the UTF-8 BOM (X3000 Illegal character).                         */

cbuffer g_FxBuffer
{
    float4 g_vFxUVRect = { 0.f, 0.f, 1.f, 1.f };   /* Sprite : area in the sheet (u0, v0, u1, v1) */
    float4 g_vFxColor = { 1.f, 1.f, 1.f, 1.f };    /* multiplied color. a = opacity */
    float4 g_vFxShape = { 0.f, 0.05f, 0.f, 1.f };  /* Disc : x = inner radius (0 = full disc, 0~1), y = edge softness, z = rim brightness, w = center density */
};

sampler LinearClampSampler = sampler_state
{
    Filter = MIN_MAG_MIP_LINEAR;
    AddressU = clamp;
    AddressV = clamp;
};

DepthStencilState DSS_TestOnly
{
    DepthEnable = true;
    DepthWriteMask = zero;
    DepthFunc = LESS_EQUAL;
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
    Out.vTexcoord = In.vTexcoord;

    return Out;
}

float4 PS_SPRITE(VS_OUT In) : SV_Target
{
    float2 vUV = lerp(g_vFxUVRect.xy, g_vFxUVRect.zw, In.vTexcoord);
    float4 Color = g_Texture.Sample(LinearClampSampler, vUV) * g_vFxColor;

    if (Color.a < 0.01f)
        discard;

    return Color;
}

/* additive (One, One) for "_d" / "add" images : black background adds nothing. Output premultiplied by color alpha */
float4 PS_SPRITE_ADD(VS_OUT In) : SV_Target
{
    float2 vUV = lerp(g_vFxUVRect.xy, g_vFxUVRect.zw, In.vTexcoord);
    float4 Color = g_Texture.Sample(LinearClampSampler, vUV) * g_vFxColor;
    return float4(Color.rgb * Color.a, 0.f);
}

/* quad center = 0, quad edges = radius 1 */
float4 Disc_Color(float2 vTexcoord)
{
    float  fR      = length(vTexcoord * 2.f - 1.f);
    float  fSoft   = max(g_vFxShape.y, 0.0001f);

    float  fOuter  = 1.f - smoothstep(1.f - fSoft, 1.f, fR);
    float  fInner  = g_vFxShape.x > 0.f ? smoothstep(g_vFxShape.x - fSoft, g_vFxShape.x, fR) : 1.f;
    float  fMask   = fOuter * fInner;

    /* center is w times lighter and gets denser outward, plus a bright rim (like the original warning circle) */
    float  fBody   = lerp(g_vFxShape.w, 1.f, fR);
    float  fRim    = g_vFxShape.z * smoothstep(1.f - fSoft * 4.f, 1.f - fSoft, fR) * fOuter;

    float4 Color   = g_vFxColor;
    Color.rgb      = saturate(Color.rgb + fRim);
    Color.a        = Color.a * fMask * saturate(fBody + fRim);
    return Color;
}

float4 PS_DISC(VS_OUT In) : SV_Target
{
    float4 Color = Disc_Color(In.vTexcoord);
    if (Color.a < 0.004f)
        discard;
    return Color;
}

/* additive (One, One) : output is premultiplied by alpha */
float4 PS_DISC_ADD(VS_OUT In) : SV_Target
{
    float4 Color = Disc_Color(In.vTexcoord);
    if (Color.a < 0.004f)
        discard;
    return float4(Color.rgb * Color.a, 0.f);
}

technique11 DefaultTechnique
{
    pass Sprite
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_TestOnly, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_SPRITE()));
    }

    pass SpriteAdd
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_TestOnly, 0);
        SetBlendState(BS_AddBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_SPRITE_ADD()));
    }

    /* standing sprite (boss body) : writes depth so it sorts with characters */
    pass SpriteSolid
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_Default, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_SPRITE()));
    }

    pass Disc
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_TestOnly, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_DISC()));
    }

    pass DiscAdd
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_TestOnly, 0);
        SetBlendState(BS_AddBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_DISC_ADD()));
    }

    /* standing object (orb body) : writes depth so it sorts with characters */
    pass DiscSolid
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_Default, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_DISC()));
    }
}
