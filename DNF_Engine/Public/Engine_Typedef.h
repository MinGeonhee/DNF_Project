#pragma once

//#include "Engine_Define.h"

namespace Engine
{

	//char -> 문자형을 다룰때만 쓰고 데이터 다룰 때는 int8을 사용한다
	using CHAR = char;

	using int8 = signed char;
	using uint8 = unsigned char;


	using int16 = signed   short;
	using uint16 = unsigned short;

	using int32 = signed   int;
	using uint32 = unsigned int;

	using int64 = signed long;
	using uint64 = unsigned long;

	//ENUM관련?
	using P_ENUM = void*;

	//ID3D11 
	using	Device = ID3D11Device;
	using	DeviceContext = ID3D11DeviceContext;
	using	ShaderResourceView = ID3D11ShaderResourceView;
	using	DepthStencilView = ID3D11DepthStencilView;
	using	Buffer = ID3D11Buffer;
	using	VertexBuffer = ID3D11Buffer;
	using	IndexBuffer = ID3D11Buffer;
	using	ConstantBuffer = ID3D11Buffer;
	using	VertexShader = ID3D11VertexShader;
	using	PixelShader = ID3D11PixelShader;
	using	ShaderCode = ID3DBlob;

	using	Effect = ID3DX11Effect;
	using	EffectConstantBuffer = ID3DX11EffectConstantBuffer;
	using	EffectVariable = ID3DX11EffectVariable;
	using	EffectGroup = ID3DX11EffectGroup;
	using	EffectTechnique = ID3DX11EffectTechnique;
	using	EffectPass = ID3DX11EffectPass;

	using	InputLayout = ID3D11InputLayout;

	using	RasterizerState = ID3D11RasterizerState;
	using	SamplerState = ID3D11SamplerState;
	using	BlendState = ID3D11BlendState;
	using	DepthstencilState = ID3D11DepthStencilState;

	using RTV = ID3D11RenderTargetView;


	using ShaderResourceView = ID3D11ShaderResourceView;

	// 저장 전용
	using Float2 = DirectX::XMFLOAT2;
	using Float3 = DirectX::XMFLOAT3;
	using Float4 = DirectX::XMFLOAT4;
	using Float4x4 = DirectX::XMFLOAT4X4;

	// 계산 전용
	/* 1 ~ 3 f  /  4 G   /  5 6 H / 7+ C */
	using Vector4 = DirectX::XMVECTOR;
	using fVector4_1 = DirectX::FXMVECTOR;
	using fVector4_2 = DirectX::FXMVECTOR;
	using fVector4_3 = DirectX::FXMVECTOR;
	using GVector4_4 = DirectX::GXMVECTOR;
	using HVector4_5 = DirectX::HXMVECTOR;
	using HVector4_6 = DirectX::HXMVECTOR;
	using CVector4_7 = DirectX::CXMVECTOR;

	using Quaternion = DirectX::XMVECTOR;

	using Color = Float4;

	/* 단순 계산용 Matrix , 함수 인자 전용 XMatrix 1 , CMatrix 2+ */
	using Matrix = DirectX::XMMATRIX;
	using XMatrix_1 = DirectX::FXMMATRIX;
	using CMatrix_2 = DirectX::CXMMATRIX;

	/* SIMD 연산 -> 64 비트 환경에서 사용가능한 연산용으로 사용할 vector 이다. */
	/* CPU -> 직렬연산에 특화 / 복잡한 연산   , GPU -> 병렬 연산에 특화 / 코어의 개수가 많ㅇ기대문에 간단한 연산에 특화  */


	/* 자료구조 */
}
