#include "../../../Shader/Default.hlsl"

/* 보스방 연출 (CPiuArena). 사각형(CVIBuffer_Rect) 하나에 그림 또는 계산한 원을 그림                       */
/*  - Sprite    : sprite.json 프레임 (장판 바탕 warning 그림). 색을 곱해 투명도를 조절 (사라질 때 흐려짐) */
/*  - Disc      : 사각형 안에 꽉 차는 원 (월드 행렬로 세로를 누르면 바닥 타원). 가장자리 부드럽게, 테두리 밝게 */
/*  - *Add      : 더하기 섞기 (빛나는 것 : 터짐, 구슬 빛, 마름모 빛)                                      */
/* 바닥에 깔리는 것과 빛은 깊이를 쓰지 않음 : 앞의 캐릭터에는 가려지고, 바닥끼리는 서로 가리지 않음         */

cbuffer g_FxBuffer
{
    float4 g_vFxUVRect = { 0.f, 0.f, 1.f, 1.f };   /* Sprite : 시트 안 영역 (u0, v0, u1, v1) */
    float4 g_vFxColor = { 1.f, 1.f, 1.f, 1.f };    /* 곱할 색. a = 투명도 */
    float4 g_vFxShape = { 0.f, 0.05f, 0.f, 1.f };  /* Disc : x = 안쪽 반지름 (0 = 꽉 찬 원, 0~1), y = 가장자리 번짐 폭, z = 테두리 밝기, w = 가운데 진하기 */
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

/* 사각형 가운데가 0, 네 변이 반지름 1 */
float4 Disc_Color(float2 vTexcoord)
{
    float  fR      = length(vTexcoord * 2.f - 1.f);
    float  fSoft   = max(g_vFxShape.y, 0.0001f);

    float  fOuter  = 1.f - smoothstep(1.f - fSoft, 1.f, fR);
    float  fInner  = g_vFxShape.x > 0.f ? smoothstep(g_vFxShape.x - fSoft, g_vFxShape.x, fR) : 1.f;
    float  fMask   = fOuter * fInner;

    /* 가운데는 w만큼 연하고 바깥으로 갈수록 진해짐 + 테두리 근처를 밝게 (원작 경고 원처럼 가장자리가 또렷함) */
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

/* 더하기 섞기 (One, One) : 투명도를 미리 곱해 내보냄 */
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

    /* 서 있는 물체(구슬 몸통) : 깊이를 써서 캐릭터와 앞뒤를 가림 */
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
