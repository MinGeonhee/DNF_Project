#pragma once
#include "CVIBuffer_Particle.h"

NS_BEGIN(Engine)

class ENGINE_DLL CVIBuffer_Particle_Point final : public CVIBuffer_Particle
{
public:
	typedef struct Proto_Desc : public CVIBuffer_Particle::PROTO_DESC
	{

	}PROTO_DESC;
private:
	explicit CVIBuffer_Particle_Point(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CVIBuffer_Particle_Point(const CVIBuffer_Particle_Point& Proto);
	virtual ~CVIBuffer_Particle_Point() {}
private:
	HRESULT			Proto_Initialize(const PROTO_DESC* pInitialDesc);
	virtual HRESULT	Clone_Initialize(void* pArg);
public:
	virtual HRESULT	Bind_Resource()override;
	virtual HRESULT Draw()override;
public:
	static	CVIBuffer_Particle_Point* Create(const PROTO_DESC* pInitialDesc,ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual CComponent*				  Clone(void* pArg) override;
	virtual void					  Free()override;

	// CVIBuffer_Particle을(를) 통해 상속됨
	const D3D11_INPUT_ELEMENT_DESC* GetInputElementDesc() override;
	uint32 GetInputElementDescSize() override;
};

NS_END

