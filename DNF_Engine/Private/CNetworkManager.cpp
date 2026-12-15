/* Net_Header.h (WinSock2.h) has to come before any engine header that pulls in windows.h */
#include <memory>
#include <string>
#include <vector>
#include <queue>
#include <map>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <thread>
#include "Net_Header.h"
#include "Packet.h"

#include "CNetworkManager.h"

CNetworkManager::CNetworkManager()
{
}

CNetworkManager::~CNetworkManager()
{
}

HRESULT CNetworkManager::Connect(const char* szIP, uint16_t iPort)
{
	if (!m_isWSAInit)
	{
		if (!Net::Net_Init()) return E_FAIL;
		m_isWSAInit = true;
	}

	m_isConnected = false;
	m_vecPeers.clear();

	Net::CClient::Init_Data tData{};
	tData.szEnterServerIP = szIP;
	tData.iEnterServerPortNum = iPort;

	m_pClient = Net::CClient::Create(tData);
	if (m_pClient == nullptr) return E_FAIL;

	m_pClient->Resigster_CallBackNetEvent(Net::NET_EVENT_TYPE::Receive_Packet, [this](const Net::Event& tEvent)
	{
		const uint16_t usType = tEvent.Get_PacketType();

		if (usType == static_cast<uint16_t>(Proto::PKT::Var_Set) && tEvent.Get_BodyLen() == sizeof(Proto::Var_Set))
		{
			Proto::Var_Set	tPacket{};
			Net::VarValue	Value{};
			memcpy(&tPacket, tEvent.Get_Body(), sizeof(tPacket));
			tPacket.szKey[sizeof(tPacket.szKey) - 1] = '\0';
			if (tPacket.szKey[0] != '#' || !Proto::To_VarValue(tPacket, Value)) return;

			/* "#ownerKey/name" : first value from an unknown owner = a new peer */
			const uint64_t iOwner = strtoull(tPacket.szKey + 1, nullptr, 10);
			if (iOwner != 0 && std::find(m_vecPeers.begin(), m_vecPeers.end(), iOwner) == m_vecPeers.end())
				m_vecPeers.push_back(iOwner);

			/* isSync = false : a value we received is never sent back */
			m_Store.Register(tPacket.szKey, Value, false).Value = Value;
		}
		else if (usType == static_cast<uint16_t>(Proto::PKT::Leave) && tEvent.Get_BodyLen() == sizeof(Proto::Leave))
		{
			Proto::Leave tPacket{};
			memcpy(&tPacket, tEvent.Get_Body(), sizeof(tPacket));

			m_vecPeers.erase(std::remove(m_vecPeers.begin(), m_vecPeers.end(), tPacket.iClientKey), m_vecPeers.end());
			m_Store.Erase_Prefix(Proto::Owner_Prefix(tPacket.iClientKey));
		}
		else
		{
			/* game packets (Room_Events ...) : whoever registered for this type reads the body */
			auto iter = m_umapPacketHandlers.find(usType);
			if (iter != m_umapPacketHandlers.end() && iter->second)
				iter->second(reinterpret_cast<const uint8_t*>(tEvent.Get_Body()), tEvent.Get_BodyLen());
		}
	});

	m_pClient->Resigster_CallBackNetEvent(Net::NET_EVENT_TYPE::Disconnect, [this](const Net::Event&)
	{
		m_isConnected = false;
		m_vecPeers.clear();
	});

	/* send every sync var once, not only the ones that change after this point */
	m_Store.Mark_AllDirty();
	m_isConnected = true;

	return S_OK;
}

void CNetworkManager::Pre_Update()
{
	if (m_pClient) m_pClient->Pre_Update();
}

void CNetworkManager::Late_Update()
{
	/* while offline the dirty flags are kept, so the values go out once we connect */
	if (!m_isConnected || m_pClient == nullptr) return;

	m_Store.Consume_Dirty([this](const std::string& strKey, const Net::VarValue& Value)
	{
		m_pClient->Send_Packet(static_cast<uint16_t>(Proto::PKT::Var_Set), Proto::Make_VarSet(strKey, Value));
	});

	m_pClient->Late_Update();
}

void CNetworkManager::Set_PacketHandler(uint16_t usType, PACKET_HANDLER Handler)
{
	if (Handler)
		m_umapPacketHandlers[usType] = std::move(Handler);
	else
		m_umapPacketHandlers.erase(usType);
}

uint64_t CNetworkManager::Get_MyKey() const
{
	return m_pClient ? m_pClient->Get_ClientKey() : 0;
}

CNetworkManager* CNetworkManager::Create()
{
	return new CNetworkManager();
}

void CNetworkManager::Free()
{
	__super::Free();

	m_pClient.reset();

	if (m_isWSAInit)
		Net::Net_Release();
}
