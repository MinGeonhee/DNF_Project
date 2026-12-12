#pragma once
#include "CResource.h"


namespace Engine
{
	FD CInputLayout;
	FD CRasterizerState;
	FD CSamplerState;
	FD CBlendState;
	FD CTexture;
	FD CDepthStencilState;
	FD CResource;
}

NS_BEGIN(Engine)


class ENGINE_DLL CShader final : public CResource
{

protected:
	explicit CShader(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual ~CShader() {};

protected:
	HRESULT							Shader_Initialize(const wstring& strPath, const D3D11_INPUT_ELEMENT_DESC* tInputElement_Desc, uint32 iInputElementNum);
	virtual HRESULT					Copy_Initialize(void* pArg)override;
	HRESULT							Ready_EffectConstantBuffers();
	HRESULT							Ready_GlobalEffectVariable();
	HRESULT							LoadShaderFromFile(const wstring& strPath);
	
public	:
#pragma region Shader에 이름이나 인덱스넣고 만들어주는함수
	EffectConstantBuffer*				Get_EffectConstantBufferByIndex(uint32 iIndex)				{ return m_pEffectCom->GetConstantBufferByIndex(iIndex); }
	EffectConstantBuffer*				Get_EffectConstantBufferByName(const string& strName)	{ return m_pEffectCom->GetConstantBufferByName(strName.c_str()); }
	HRESULT								Make_ConstantBufferByIndex(uint32 iIndex, ConstantBuffer* pCB) {return m_pEffectCom->GetConstantBufferByIndex(iIndex)->GetConstantBuffer(&pCB);}
	HRESULT								Make_ConstantBufferByName(const string& strName, ConstantBuffer* pCB)	 {return 	m_pEffectCom->GetConstantBufferByName(strName.c_str())->GetConstantBuffer(&pCB); }
	EffectTechnique*					Get_TechniqueByIndex(uint32 iIndex)					{ return m_pEffectCom->GetTechniqueByIndex(iIndex); }
	EffectTechnique*					Get_TechniqueByName(CONST string& strName)			{ return m_pEffectCom->GetTechniqueByName(strName.c_str()); }
	
	EffectVariable*						Get_EffectVariableByIndex(uint32 iIndex)			{ return m_pEffectCom->GetVariableByIndex(iIndex); }
	EffectVariable*						Get_EffectVariableByName(CONST string& strName)		{ return m_pEffectCom->GetVariableByName(strName.c_str()); }
	
	EffectGroup*						Get_GroupByIndex(uint32 iIndex)						{ return m_pEffectCom->GetGroupByIndex(iIndex); }
	EffectGroup*						Get_GroupByName(CONST string& strName)				{ return m_pEffectCom->GetGroupByName(strName.c_str()); }

	D3DX11_PASS_DESC					Get_PassDesc(CONST string& strTechniqueKey, CONST string& strPassKey);
	vector<string>						Get_ALlPassName();
#pragma endregion

#pragma region Set / SetGPU
	HRESULT								Set_GPU_Texture(CONST string& strFindKey ,ShaderResourceView* pTexture);
	HRESULT								Set_GPU_Texture(ShaderResourceView* pShaderResourceView);
	HRESULT								Set_GPU_Textures( uint32 iCountTex , ShaderResourceView** ppStartSRV, uint32 iOffset = 0);

	/* Diffuse Mak Binding */
	HRESULT								Set_GPU_MixTextureArr(uint32 iCountTex, ShaderResourceView** ppStartTexture, uint32 iOffset = 0 );
	HRESULT								Set_GPU_MaskTexture(ShaderResourceView* pShaderResourceView);

	/* Materal Texture Binding */
	HRESULT								Set_GPU_MaterialTextures(ShaderResourceView** ppMaterialRSV);

	/* Camera Buffer Data */
	HRESULT								Set_GPU_CameraBuffer(CONST CAM_BUF_DATA& tCamBuffer , uint32 iByteOffset = 0);

	/* Light Buffer Data */
	HRESULT								Set_GPU_LightGroupBuffer(CONST LIGHT_GROUP_BUF* tLightBuffer, uint32 iByteOffset=0);

	/* UIAlpha */
	HRESULT								Set_GPU_UIAplha(float fAlpha);
	/* DT */
	HRESULT								Set_GPU_DT(float fDT);
	HRESULT								Set_GPU_Ratio(float fRatio);

	/* Color */
	HRESULT								Set_GPU_Color(const Color& vColor);


	HRESULT								Set_GPU_ConstantBuffer(CONST string& strFindKey, const void* pCB , uint32 iCBSize ,uint32 iByteOffset = 0 )
	{
		/* 셰이더에 없는 이름이면 널 접근 대신 실패를 돌려준다 */
		auto Find = m_umapEffectConstantBuffer.find(strFindKey);
		if (Find == m_umapEffectConstantBuffer.end()) return E_FAIL;

		return Find->second->SetRawValue(pCB,iByteOffset,iCBSize);
	}

	HRESULT								Set_GPU_Vector(CONST Float4& tVector , const string& strFindKey);
	HRESULT								Set_GPU_Vector(CONST float* fStartX, const string& strFindKey);

	/* 기본적인 bool , float , int 등등  Scalar Setting*/
	template<class Scalar>
	HRESULT								Set_GPU_Scalar(CONST string& strFindKey, Scalar _Scalar , uint32 iByteOffset = 0)
	{
		CONST auto& pFindScalar = Find_EffectValriable(EFFECT_VAL_TYPE::SCALAR, strFindKey);
		if (nullptr == pFindScalar) return E_FAIL;

		return pFindScalar->AsScalar()->SetRawValue(&_Scalar, iByteOffset , sizeof(Scalar));
	}
	template<>
	HRESULT								Set_GPU_Scalar<bool>(CONST string& strFindKey, bool _Scalar, uint32 iByteOffset)
	{
		CONST auto& pFindScalar = Find_EffectValriable(EFFECT_VAL_TYPE::SCALAR, strFindKey);

		return pFindScalar->AsScalar()->SetBool(_Scalar);
	}


	/* Matrix 관련 */
	HRESULT												Set_GPU_Transform(CONST Float4x4& matWorld);
	HRESULT												Set_GPU_Transform(CONST XMatrix_1& matWorld);
	HRESULT												Set_GPU_Canvas(CONST Float4x4& matCanvas);
	HRESULT												Set_GPU_Matrix(CONST string& strFindKey, CONST Float4x4& Matrix);
	HRESULT												Set_GPU_Matrices(CONST string& strFindKey, const Float4x4* pMatrix, uint32 iCountMatrix, uint32 iOffset = 0);


	HRESULT												Apply_Pass(CONST string& strPassKey , int32 iIndex = 0);

#pragma endregion
	HRESULT												Add_EffectConstantBuffer(const std::string& strKey);
	HRESULT												Add_EffectVariable(EFFECT_VAL_TYPE eValType ,const std::string& strKey);
	ID3DX11EffectVariable*								Get_EffectVariable(EFFECT_VAL_TYPE eValType, CONST std::string& strFindKey);

private:
	ID3DX11EffectVariable*								Find_EffectValriable(EFFECT_VAL_TYPE eValType, CONST std::string& strFindKey);

public:
	ComPtr<Effect>										GetEffect() { return m_pEffectCom; }
public:
	ID3DX11EffectTechnique*								m_pEffectTehnique;

	/* 상수버퍼 */
	ID3DX11EffectMatrixVariable*						m_pEffectMatrixVarialbeWorldMatrix;
	ID3DX11EffectMatrixVariable*						m_pEffectMatrixVarialbeCanvasMatrix;
	ID3DX11EffectConstantBuffer*						m_pEffectCBCameraDataBuffer;
	ID3DX11EffectConstantBuffer*						m_pEffectCBMouseDataBuffer;
	ID3DX11EffectVectorVariable*						m_pEffectVectorVariableCamPosition;
	

	ID3DX11EffectVectorVariable*						m_pEffectVectorVarialbeColor;

	/* 조명 상수 버퍼 */
	ID3DX11EffectConstantBuffer*						m_pEffectCBLightGroupBuffer;

	/* UI 알파 */
	ID3DX11EffectScalarVariable*						m_pEffectScalarUIAlpha;

	/* DT */
	ID3DX11EffectScalarVariable*						m_pEffectScalarDT;
	/* Ratio */
	ID3DX11EffectScalarVariable*						m_pEffectScalarRatio;

	/* 공용 Texture  */
	ID3DX11EffectShaderResourceVariable*				m_pEffectSRVVariableTexture;
	ID3DX11EffectShaderResourceVariable*				m_pEffectSRVVariableTextureArray;

	/* Terrain 전용일 거 같지만 일단 Diffuse 여러개와 마스크를 사용한 출력 전용으로 가능 */
	ID3DX11EffectShaderResourceVariable*				m_pEffectSRVVariableMixTextureArr;
	ID3DX11EffectShaderResourceVariable*				m_pEffectSRVVariableMaskTexture;							
	
	/* 메테리얼 전용 */
	ID3DX11EffectShaderResourceVariable*				m_pEffectSRVVariableMaterialTexture;
protected:
	unordered_map<string, ID3DX11EffectConstantBuffer*>	m_umapEffectConstantBuffer;
	unordered_map<string, ID3DX11EffectVariable*>		m_umapEffectVariable[Cast_Uint(EFFECT_VAL_TYPE::END)];
protected:
	unordered_map<string, ID3DX11EffectPass*>			m_umapEffectPass;
	unordered_map<string, CInputLayout*>				m_umapInputLayout;
protected:
	ComPtr<Effect>			m_pEffectCom;
	ComPtr<ShaderCode>		m_pErrorCodeCom;
protected:
	wstring					m_wstrFileName;
	wstring					m_strPath;
	uint32					m_iTotalPassNum;
public:
	/* Shader 파일 Path / 이 쉐이더 파일에서 사용할 정점정보를 가져오기  */
	/* Input Layout을 가져와서 세팅을 해줘야하는데..어떤 방식으로 쓸지가..*/
	static CShader* Create(const wstring& strPath, const D3D11_INPUT_ELEMENT_DESC* pInputElement_Desc , uint32 iInputElementNum, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	CResource* Copy_Resource(void* pArg) override;
	virtual void Free() override;

};

NS_END

