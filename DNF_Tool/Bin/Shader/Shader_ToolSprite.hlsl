#include "../../../Shader/Default.hlsl"

/* 툴 전용 2D 스프라이트 셰이더 (ANIM_TOOL.md 2절)
   엔진 Shader_Sprite와 같은 규약(g_matWorld -> g_matCanvas, g_Texture)에 시트 안 영역(UV 사각형)을 더했다.
   엔진 셰이더가 UV 사각형을 지원하면 이 파일은 지운다.
   - 깊이 없이 그린 순서대로 겹친다 (툴 미리보기라 순서는 렌더러를 부르는 쪽이 정한다)
   - 점 샘플링: 확대해도 픽셀이 흐려지지 않게 (ClampSampler = POINT + clamp) */

cbuffer g_SpriteBuffer
{
    float4 g_vUVRect = { 0.f, 0.f, 1.f, 1.f };   /* 시트 안 영역 (u0, v0, u1, v1). 좌우 반전은 u0 > u1로 넘긴다 */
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
    Out.vPosition = mul(vPosition, g_matCanvas);
    /* 사각형 버퍼의 0~1 UV를 시트 안 영역으로 옮긴다 */
    Out.vTexcoord = lerp(g_vUVRect.xy, g_vUVRect.zw, In.vTexcoord);

    return Out;
}

/* 스프라이트: 텍스처 x g_Color (g_Color.a = 투명도) */
float4 PS_SPRITE(VS_OUT In) : SV_Target
{
    float4 Color = g_Texture.Sample(ClampSampler, In.vTexcoord) * g_Color;

    if (Color.a < 0.01f)
        discard;

    return Color;
}

/* 단색: 캔버스 테두리·피벗 표시 같은 보조선 */
float4 PS_COLOR(VS_OUT In) : SV_Target
{
    return g_Color;
}

technique11 DefaultTechnique
{
    pass Sprite
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_NONE, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_SPRITE()));
    }

    pass Color
    {
        SetRasterizerState(RS_NONCULL);
        SetDepthStencilState(DSS_NONE, 0);
        SetBlendState(BS_AlphaBlend, float4(0.f, 0.f, 0.f, 0.f), 0xffffffff);

        SetVertexShader(CompileShader(vs_5_0, VS_MAIN()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_COLOR()));
    }
}
