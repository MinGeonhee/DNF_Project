#pragma once
#include "CBase.h"
#include "NetVar.h"

namespace Net
{
	class CClient;
}

NS_BEGIN(Engine)

/* Owns the one CVarStore and the server connection.                              */
/*  - Pre_Update  : apply values received from the server ("#ownerKey/name")       */
/*  - Late_Update : collect sync + dirty vars and send them to the server          */
/* Only CGameManager touches this class. The client goes through CGameManager::Net_ */
class CNetworkManager final : public CBase
{
private:
	explicit CNetworkManager();
	virtual ~CNetworkManager();

public:
	HRESULT					Connect(const char* szIP, uint16_t iPort);
	void					Pre_Update();
	void					Late_Update();

public:
	Net::CVarStore&			Get_Store()				{ return m_Store; }
	bool					Is_Connected() const	{ return m_isConnected; }
	uint64_t				Get_MyKey() const;
	const vector<uint64_t>&	Get_Peers() const		{ return m_vecPeers; }

	/* One handler per packet type, called from Pre_Update with the body only.            */
	/* Var_Set and Leave are handled here and never reach a handler. Empty handler = remove */
	using PACKET_HANDLER = std::function<void(const uint8_t* pBody, size_t iBodyLen)>;
	void					Set_PacketHandler(uint16_t usType, PACKET_HANDLER Handler);

private:
	std::unique_ptr<Net::CClient>	m_pClient;
	Net::CVarStore					m_Store;
	vector<uint64_t>				m_vecPeers;		/* other clients currently connected */
	unordered_map<uint16_t, PACKET_HANDLER>	m_umapPacketHandlers;
	bool							m_isConnected{ false };
	bool							m_isWSAInit{ false };

public:
	static CNetworkManager*	Create();
	virtual void			Free() override;
};

NS_END
