#include "stdafx.h"

#ifdef _XBOX

#include "NET_Client.h"
#include "NET_Server.h"

XRNETSERVER_API Flags32 psNET_Flags = {0};
XRNETSERVER_API int psNET_ClientUpdate = 30;
XRNETSERVER_API int psNET_ClientPending = 2;
XRNETSERVER_API char psNET_Name[32] = "Player";
XRNETSERVER_API BOOL psNET_direct_connect = FALSE;

struct INetQueue::Entry {
    u32 size, received;
};

struct INetQueue::Page {
    u32 used, read, leased;
    u8 bytes[sizeof(Entry) + NET_PacketSizeLimit];
};

INetQueue::INetQueue() : current(xr_new<NET_Packet>())
{
    R_ASSERT2(current, "Xbox local receive scratch allocation failed");
    unused.reserve(1);
}

INetQueue::~INetQueue()
{
    cs.Enter();
    for (u32 i=0; i!=ready.size(); ++i)
        xr_delete(ready[i]);
    for (u32 i=0; i!=unused.size(); ++i)
        xr_delete(unused[i]);
    xr_delete(current);
    cs.Leave();
}

void INetQueue::Append(const void* data, u32 size, u32 received)
{
    const u32 needed = sizeof(Entry) + size;
    cs.Enter();
    Page* tail = ready.empty() ? NULL : ready.back();
    if (!tail || sizeof(tail->bytes) - tail->used < needed) {
        if (unused.empty()) {
            tail = xr_new<Page>();
            R_ASSERT2(tail, "Xbox local receive page allocation failed");
        } else {
            tail = unused.back();
            unused.pop_back();
        }
        tail->used = tail->read = tail->leased = 0;
        ready.push_back(tail);
    }
    // Local records may start at unaligned addresses on PowerPC.
    const Entry entry = {size,received};
    CopyMemory(tail->bytes + tail->used,&entry,sizeof(entry));
    CopyMemory(tail->bytes + tail->used + sizeof(entry),data,size);
    tail->used += needed;
    cs.Leave();
}

NET_Packet* INetQueue::Retreive()
{
    cs.Enter();
    if (ready.empty()) {
        cs.Leave();
        return NULL;
    }
    Page* head = ready.front();
    if (!head->leased) {
        Entry entry;
        CopyMemory(&entry,head->bytes + head->read,sizeof(entry));
        current->construct(head->bytes + head->read + sizeof(entry),entry.size);
        current->timeReceive = entry.received;
        u16 type;
        current->r_begin(type);
        head->leased = sizeof(entry) + entry.size;
    }
    cs.Leave();
    return current;
}

void INetQueue::Release()
{
    cs.Enter();
    VERIFY(!ready.empty());
    Page* head = ready.front();
    VERIFY(head->leased);
    head->read += head->leased;
    head->leased = 0;
    if (head->read == head->used) {
        ready.pop_front();
        if (unused.empty())
            unused.push_back(head);
        else
            xr_delete(head);
    }
    cs.Leave();
}

IPureClient::IPureClient(CTimer* timer)
    : net_Statistic(timer)
{
    device_timer = timer;
    net_Connected = EnmConnectionWait;
    net_Syncronised = FALSE;
    net_Disconnected = TRUE;
    net_Time_LastUpdate = 0;
    net_TimeDelta = 0;
    net_TimeDelta_Calculated = 0;
    net_TimeDelta_User = 0;
}

IPureClient::~IPureClient()
{
    psNET_direct_connect = FALSE;
}

BOOL IPureClient::Connect(LPCSTR options)
{
    R_ASSERT(options);
    if (!psNET_direct_connect) {
        Msg("! Xbox local client: remote transport unavailable");
        net_Connected = EnmConnectionFails;
        net_Disconnected = TRUE;
        return FALSE;
    }
    net_Disconnected = FALSE;
    net_Connected = EnmConnectionCompleted;
    net_Syncronised = TRUE;
    net_TimeDelta = 0;
    return TRUE;
}

void IPureClient::Disconnect()
{
    net_csEnumeration.Enter();
    net_Hosts.clear();
    net_csEnumeration.Leave();
    net_Connected = EnmConnectionWait;
    net_Syncronised = FALSE;
    net_Disconnected = TRUE;
}

HRESULT IPureClient::net_Handler(u32, PVOID)
{
    return E_NOTIMPL;
}

void IPureClient::_Recieve(const void* data, u32 size, u32)
{
    OnMessage(const_cast<void*>(data), size);
}

void IPureClient::OnMessage(void* data, u32 size)
{
    if (!data || size < sizeof(u16) || size > NET_PacketSizeLimit) {
        Msg("! Xbox local client: invalid packet size %u", size);
        return;
    }
    net_Queue.Append(data, size, timeServer_Async());
}

void IPureClient::_SendTo_LL(const void* data, u32 size, u32 flags, u32 timeout)
{
    SendTo_LL(const_cast<void*>(data), size, flags, timeout);
}

void IPureClient::SendTo_LL(void*, u32, u32, u32)
{
    R_ASSERT2(FALSE, "Xbox local client must send through CLevel::Send");
}

void IPureClient::Send(NET_Packet& packet, u32 flags, u32 timeout)
{
    MultipacketSender::SendPacket(packet.B.data, packet.B.count, flags, timeout);
}

void IPureClient::Flush_Send_Buffer()
{
    MultipacketSender::FlushSendBuffer(0);
}

BOOL IPureClient::net_HasBandwidth()
{
    if (net_Disconnected || !psNET_direct_connect || !psNET_ClientUpdate)
        return FALSE;
    const u32 now = TimeGlobal(device_timer);
    const u32 interval = psNET_Flags.test(NETFLAG_MINIMIZEUPDATES) ? 1000 : 1000 / psNET_ClientUpdate;
    if (now - net_Time_LastUpdate <= interval)
        return FALSE;
    net_Time_LastUpdate = now;
    return TRUE;
}

void IPureClient::ClearStatistic()
{
    net_Statistic.Clear();
}

void IPureClient::UpdateStatistic()
{
    XrNetConnectionInfo info;
    ZeroMemory(&info, sizeof(info));
    net_Statistic.Update(info);
}

void IPureClient::timeServer_Correct(u32 server_time, u32 client_time)
{
    net_TimeDelta = server_time - client_time;
    net_TimeDelta_Calculated = net_TimeDelta;
}

void IPureClient::Sync_Thread()
{
    net_Syncronised = TRUE;
}

void IPureClient::Sync_Average()
{
    net_TimeDelta_Calculated = net_TimeDelta;
}

void IPureClient::net_Syncronize()
{
    net_Syncronised = TRUE;
}

BOOL IPureClient::net_IsSyncronised()
{
    return net_Syncronised;
}

bool IPureClient::GetServerAddress(ip_address& address, DWORD* port)
{
    if (port) *port = 0;
    address.m_data.a1 = 127;
    address.m_data.a2 = 0;
    address.m_data.a3 = 0;
    address.m_data.a4 = 1;
    return psNET_direct_connect != FALSE;
}

#endif // _XBOX
