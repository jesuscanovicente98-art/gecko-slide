// just enough of RAIL for the advertising loop of app.c
#ifndef RAIL_H
#define RAIL_H
#include <stdint.h>
#include <stdbool.h>
typedef void *RAIL_Handle_t; typedef uint8_t RAIL_Status_t; typedef uint64_t RAIL_Events_t; typedef const void *RAIL_RxPacketHandle_t;
enum { RAIL_STATUS_NO_ERROR, RAIL_STATUS_INVALID_PARAMETER };
typedef enum { RAIL_PACKET_TIME_AT_PACKET_END, RAIL_PACKET_TIME_AT_PACKET_END_USED_TOTAL, RAIL_PACKET_TIME_AT_SYNC_END, RAIL_PACKET_TIME_AT_SYNC_END_USED_TOTAL, RAIL_PACKET_TIME_AT_PREAMBLE_START } RAIL_PacketTimePosition_t;
#define EV(n) (1ull << (n))
#define RAIL_EVENT_CAL_NEEDED EV(0)
#define RAIL_EVENT_TX_PACKET_SENT EV(1)
#define RAIL_EVENT_TX_ABORTED EV(2)
#define RAIL_EVENT_TX_BLOCKED EV(3)
#define RAIL_EVENT_TX_UNDERFLOW EV(4)
#define RAIL_EVENT_RX_FIFO_OVERFLOW EV(5)
#define RAIL_EVENT_RX_FRAME_ERROR EV(6)
#define RAIL_EVENT_RX_PACKET_ABORTED EV(7)
#define RAIL_EVENT_RX_PACKET_RECEIVED EV(8)
typedef struct { int packetStatus; uint16_t packetBytes; } RAIL_RxPacketInfo_t;
typedef struct { struct { RAIL_PacketTimePosition_t timePosition; uint16_t totalPacketBytes; uint32_t packetTime; } timeReceived; int8_t rssi; } RAIL_RxPacketDetails_t;
#define RAIL_RX_PACKET_HANDLE_OLDEST_COMPLETE 0
#define RAIL_RX_PACKET_HANDLE_INVALID 0
#define RAIL_RX_PACKET_READY_SUCCESS 1
enum { RAIL_RF_STATE_IDLE, RAIL_RF_STATE_RX, RAIL_RF_STATE_TX };
typedef struct { int success, error; } RAIL_StateTransitions_t;
typedef struct { uint32_t idleToRx, txToRx, idleToTx, rxToTx, rxSearchTimeout, txToRxSearchTimeout, txToTx; } RAIL_StateTiming_t;
#define RAIL_TRANSITION_TIME_KEEP 0xFFFFFFFFu
#define RAIL_IDLE_ABORT 1
#define RAIL_CAL_ALL_PENDING 0
#define RAIL_TX_OPTIONS_DEFAULT 0
typedef struct { uint8_t major, minor, rev; } RAIL_Version_t;
uint32_t RAIL_GetTime(void);
RAIL_RxPacketHandle_t RAIL_GetRxPacketInfo(RAIL_Handle_t, int, RAIL_RxPacketInfo_t *);
void RAIL_CopyRxPacket(uint8_t *, RAIL_RxPacketInfo_t *);
RAIL_Status_t RAIL_GetRxPacketDetails(RAIL_Handle_t, RAIL_RxPacketHandle_t, RAIL_RxPacketDetails_t *);
void RAIL_ReleaseRxPacket(RAIL_Handle_t, RAIL_RxPacketHandle_t);
void RAIL_Idle(RAIL_Handle_t, int, bool);
RAIL_Status_t RAIL_Calibrate(RAIL_Handle_t, void *, int);
uint16_t RAIL_WriteTxFifo(RAIL_Handle_t, const uint8_t *, uint16_t, bool);
RAIL_Status_t RAIL_StartTx(RAIL_Handle_t, uint16_t, int, void *);
RAIL_Status_t RAIL_SetRxTransitions(RAIL_Handle_t, const RAIL_StateTransitions_t *);
RAIL_Status_t RAIL_SetTxTransitions(RAIL_Handle_t, const RAIL_StateTransitions_t *);
RAIL_Status_t RAIL_SetStateTiming(RAIL_Handle_t, RAIL_StateTiming_t *);
void RAIL_GetVersion(RAIL_Version_t *, bool);
#endif
