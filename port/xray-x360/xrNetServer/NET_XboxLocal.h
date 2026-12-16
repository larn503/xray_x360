#pragma once

// Local single-player transport metadata. Xbox does not instantiate DirectPlay.
// These flags are consumed only by the engine's packet sender on this platform.
#ifdef _XBOX
enum XrNetLocalSendFlag {
    DPNSEND_GUARANTEED    = 0x0001,
    DPNSEND_NOCOMPLETE    = 0x0002,
    DPNSEND_NONSEQUENTIAL = 0x0004,
    DPNSEND_PRIORITY_HIGH = 0x0008
};

struct XrNetConnectionInfo {
    u32 dwRoundTripLatencyMS;
    u32 dwThroughputBPS;
    u32 dwPacketsDropped;
    u32 dwPacketsRetried;
    u32 dwMessagesReceived;
    u32 dwMessagesTransmittedHighPriority;
    u32 dwMessagesTransmittedNormalPriority;
    u32 dwMessagesTransmittedLowPriority;
};
#else
typedef DPN_CONNECTION_INFO XrNetConnectionInfo;
#endif
