#include "stdafx.h"

#ifdef _XBOX

#include "NET_Server.h"

XRNETSERVER_API int psNET_ServerUpdate = 30;
XRNETSERVER_API int psNET_ServerPending = 2;
XRNETSERVER_API ClientID BroadcastCID(0xffffffff);

void ip_address::set(LPCSTR text)
{
    u32 parts[4];
    if (text && sscanf(text, "%u.%u.%u.%u", &parts[0], &parts[1], &parts[2], &parts[3]) == 4) {
        m_data.a1 = u8(parts[0] & 0xff);
        m_data.a2 = u8(parts[1] & 0xff);
        m_data.a3 = u8(parts[2] & 0xff);
        m_data.a4 = u8(parts[3] & 0xff);
    } else {
        m_data.data = 0;
        Msg("! Xbox local server: invalid address");
    }
}

xr_string ip_address::to_string() const
{
    string128 text;
    sprintf_s(text, sizeof(text), "%u.%u.%u.%u", m_data.a1, m_data.a2, m_data.a3, m_data.a4);
    return text;
}

IClient::IClient(CTimer* timer) : stats(timer), server(NULL)
{
    dwTime_LastUpdate = 0;
    ZeroMemory(&flags, sizeof(flags));
    flags.bVerified = TRUE;
    m_dwPort = 0;
    process_id = 0;
}

IClient::~IClient() {}

void IClient::_SendTo_LL(const void* data, u32 size, u32 flags, u32 timeout)
{
    R_ASSERT(server);
    server->SendTo_LL(ID, const_cast<void*>(data), size, flags, timeout);
}

void IClientStatistic::Update(XrNetConnectionInfo& info)
{
    const u32 now = TimeGlobal(device_timer);
    if (now - dwBaseTime >= 999) {
        dwBaseTime = now;
        mps_recive = info.dwMessagesReceived - mps_receive_base;
        mps_receive_base = info.dwMessagesReceived;
        const u32 sent = info.dwMessagesTransmittedHighPriority +
            info.dwMessagesTransmittedNormalPriority + info.dwMessagesTransmittedLowPriority;
        mps_send = sent - mps_send_base;
        mps_send_base = sent;
        dwBytesPerSec = (dwBytesPerSec * 9 + dwBytesSended) / 10;
        dwBytesSended = 0;
    }
    ci_last = info;
}

IPureServer::IPureServer(CTimer* timer, BOOL dedicated) : m_bDedicated(dedicated)
{
    device_timer = timer;
    stats.clear();
    stats.dwSendTime = TimeGlobal(timer);
    SV_Client = NULL;
    psNET_Port = 5445;
}

IPureServer::~IPureServer()
{
    for (u32 i = 0; i != BannedAddresses.size(); ++i)
        xr_delete(BannedAddresses[i]);
    BannedAddresses.clear();
    SV_Client = NULL;
    psNET_direct_connect = FALSE;
}

IPureServer::EConnect IPureServer::Connect(LPCSTR options)
{
    psNET_direct_connect = FALSE;
    if (!options || !strstr(options, "/single") || strstr(Core.Params, "-no_direct_connect")) {
        Msg("! Xbox local server: only direct single-player sessions are supported");
        return ErrConnect;
    }
    connect_options = options;
    psNET_direct_connect = TRUE;
    psNET_Port = 5445;
    return ErrNoError;
}

void IPureServer::Disconnect()
{
    SV_Client = NULL;
    psNET_direct_connect = FALSE;
}

HRESULT IPureServer::net_Handler(u32, PVOID)
{
    return E_NOTIMPL;
}

IClient* IPureServer::ID_to_client(ClientID id, bool scan_all)
{
    if (!id.value()) return NULL;
    csPlayers.Enter();
    IClient* found = NULL;
    for (u32 i = 0; i != net_Players.size(); ++i)
        if (net_Players[i]->ID == id) { found = net_Players[i]; break; }
    if (!found && scan_all)
        for (u32 i = 0; i != net_Players_disconnected.size(); ++i)
            if (net_Players_disconnected[i]->ID == id) { found = net_Players_disconnected[i]; break; }
    csPlayers.Leave();
    return found;
}

void IPureServer::_Recieve(const void* data, u32 size, u32 sender)
{
    if (!data || size < sizeof(u16) || size > NET_PacketSizeLimit) {
        Msg("! Xbox local server: invalid packet size %u", size);
        return;
    }
    NET_Packet packet;
    packet.construct(data, size);
    ClientID id;
    id.set(sender);
    csMessage.Enter();
    const u32 result = OnMessage(packet, id);
    csMessage.Leave();
    if (result) SendBroadcast(id, packet, result);
}

void IPureServer::SendTo_LL(ClientID, void*, u32, u32, u32)
{
    R_ASSERT2(FALSE, "Xbox local server requires xrServer::SendTo_LL");
}

void IPureServer::SendTo_Buf(ClientID id, void* data, u32 size, u32 flags, u32 timeout)
{
    IClient* client = ID_to_client(id);
    if (client) client->MultipacketSender::SendPacket(data, size, flags, timeout);
}

void IPureServer::Flush_Clients_Buffers()
{
    csPlayers.Enter();
    for (u32 i = 0; i != net_Players.size(); ++i)
        net_Players[i]->MultipacketSender::FlushSendBuffer(0);
    csPlayers.Leave();
}

void IPureServer::SendTo(ClientID id, NET_Packet& packet, u32 flags, u32 timeout)
{
    SendTo_LL(id, packet.B.data, packet.B.count, flags, timeout);
}

void IPureServer::SendBroadcast_LL(ClientID exclude, void* data, u32 size, u32 flags)
{
    csPlayers.Enter();
    for (u32 i = 0; i != net_Players.size(); ++i) {
        IClient* client = net_Players[i];
        if (client->ID != exclude && client->flags.bConnected)
            SendTo_LL(client->ID, data, size, flags, 0);
    }
    csPlayers.Leave();
}

void IPureServer::SendBroadcast(ClientID exclude, NET_Packet& packet, u32 flags)
{
    SendBroadcast_LL(exclude, packet.B.data, packet.B.count, flags);
}

u32 IPureServer::OnMessage(NET_Packet&, ClientID) { return 0; }
void IPureServer::OnCL_Connected(IClient* client) { Msg("* Player '%s' connected.", client->name.c_str()); }
void IPureServer::OnCL_Disconnected(IClient* client) { Msg("* Player '%s' disconnected.", client->name.c_str()); }

BOOL IPureServer::HasBandwidth(IClient* client)
{
    if (!client || !psNET_direct_connect) return FALSE;
    UpdateClientStatistic(client);
    client->dwTime_LastUpdate = TimeGlobal(device_timer);
    return TRUE;
}

void IPureServer::UpdateClientStatistic(IClient* client)
{
    if (!client) return;
    XrNetConnectionInfo info;
    ZeroMemory(&info, sizeof(info));
    client->stats.Update(info);
}

void IPureServer::ClearStatistic()
{
    stats.clear();
    for (u32 i = 0; i != net_Players.size(); ++i)
        net_Players[i]->stats.Clear();
}

bool IPureServer::DisconnectClient(IClient*) { return false; }
bool IPureServer::DisconnectClient(IClient*, string512&) { return false; }
bool IPureServer::DisconnectAddress(const ip_address&) { return false; }

bool IPureServer::GetClientAddress(ClientID id, ip_address& address, DWORD* port)
{
    if (!psNET_direct_connect || id.value() != 1) return false;
    address.set("127.0.0.1");
    if (port) *port = 0;
    return true;
}

IBannedClient* IPureServer::GetBannedClient(const ip_address&) { return NULL; }
void IPureServer::BanClient(IClient*, u32) {}
void IPureServer::BanAddress(const ip_address&, u32) {}
void IPureServer::UnBanAddress(const ip_address&) {}
void IPureServer::Print_Banned_Addreses() {}
void IPureServer::BannedList_Save() {}
void IPureServer::BannedList_Load() {}
void IPureServer::UpdateBannedList() {}
LPCSTR IPureServer::GetBannedListName() { return ""; }

#endif // _XBOX
