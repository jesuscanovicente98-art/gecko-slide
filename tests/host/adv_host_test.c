// Host test of the advertising loop in firmware/src/app.c (fw 2.1): a small radio model (transmit, listen, automatic answer after a good
// packet) and a peer that sends SCAN_REQ / CONNECT_IND / foreign packets 150 us after an ADV_IND. Checks the SCAN_RSP and its timing, that
// nothing else is ever answered, the once-a-second advertising outside the access window and the sleep allowed in between.
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/app.c"
#include "../../firmware/src/ble_acc.c"
static uint32_t now_us; static int radio, rx_ok, tx_ok; static uint32_t rxtotx;           // 0 idle 1 rx 2 tx
static uint8_t fifo[64], air[64], rxp[64]; static int fifo_n, air_n, rx_n; static uint32_t tx_end, auto_tx, rx_at; static int have_rx;
static int peer, n_adv, n_rsp, n_other, conn, started; static uint32_t t_adv_end, t_last_adv, gap_min = ~0u, gap_max, rsp_gap; static uint8_t last_rsp[64]; static int last_rsp_n;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); return 1; } } while (0)
static void tx_go(void) { radio = 2; memcpy(air, fifo, sizeof air); air_n = fifo_n; tx_end = now_us + 40 + (uint32_t)(air_n + 3) * 8 + 8; auto_tx = 0; }
static void step(void)
{
  now_us++;
  if (auto_tx && now_us == auto_tx) { rsp_gap = now_us - rx_at; tx_go(); }
  if (radio == 2 && now_us == tx_end) {
    if ((air[0] & 15) == 0) { n_adv++; if (t_last_adv && now_us - t_last_adv > 5000) { uint32_t g = now_us - t_last_adv; if (g < gap_min) gap_min = g; if (g > gap_max) gap_max = g; } t_last_adv = now_us; t_adv_end = now_us; }
    else if ((air[0] & 15) == 4) { n_rsp++; memcpy(last_rsp, air, sizeof air); last_rsp_n = air_n; } else n_other++;
    radio = tx_ok; fifo_n = 0; sl_rail_util_on_event(h, RAIL_EVENT_TX_PACKET_SENT);
  }
  if (radio == 1 && peer && t_adv_end) {
    int len = peer == 2 ? 36 : 14; uint32_t arrive = t_adv_end + 150 + 40 + (uint32_t)(len + 3) * 8;
    if (now_us == arrive) {
      memset(rxp, 0x5A, sizeof rxp); rxp[0] = (uint8_t)(peer == 2 ? 0xC5 : 0xC3); rxp[1] = (uint8_t)(len - 2); memcpy(rxp + 8, acc_addr(), 6);
      if (peer == 3) rxp[8] ^= 1;                                       // SCAN_REQ for another device
      if (peer == 4) { rxp[0] = 0x42; }                                 // somebody's ADV_NONCONN_IND
      rx_n = len; have_rx = 1; rx_at = now_us;
      if (rx_ok == RAIL_RF_STATE_TX) auto_tx = now_us + rxtotx;
      now_us += 12; sl_rail_util_on_event(h, RAIL_EVENT_RX_PACKET_RECEIVED);
    }
  }
}
uint32_t RAIL_GetTime(void) { step(); return now_us; }
RAIL_RxPacketHandle_t RAIL_GetRxPacketInfo(RAIL_Handle_t a, int b, RAIL_RxPacketInfo_t *i) { (void)a; (void)b; if (!have_rx) return 0; i->packetStatus = 1; i->packetBytes = (uint16_t)rx_n; return rxp; }
void RAIL_CopyRxPacket(uint8_t *d, RAIL_RxPacketInfo_t *i) { memcpy(d, rxp, i->packetBytes); }
RAIL_Status_t RAIL_GetRxPacketDetails(RAIL_Handle_t a, RAIL_RxPacketHandle_t b, RAIL_RxPacketDetails_t *d) { (void)a; (void)b; d->timeReceived.packetTime = rx_at; d->rssi = -50; return 0; }
void RAIL_ReleaseRxPacket(RAIL_Handle_t a, RAIL_RxPacketHandle_t b) { (void)a; (void)b; have_rx = 0; }
void RAIL_Idle(RAIL_Handle_t a, int b, bool w) { (void)a; (void)b; (void)w; radio = 0; auto_tx = 0; }
RAIL_Status_t RAIL_Calibrate(RAIL_Handle_t a, void *b, int c) { (void)a; (void)b; (void)c; return 0; }
uint16_t RAIL_WriteTxFifo(RAIL_Handle_t a, const uint8_t *d, uint16_t n, bool r) { (void)a; (void)r; memcpy(fifo, d, n); fifo_n = n; return n; }
RAIL_Status_t RAIL_StartTx(RAIL_Handle_t a, uint16_t c, int o, void *s) { (void)a; (void)c; (void)o; (void)s; t_adv_end = 0; tx_go(); return 0; }
RAIL_Status_t RAIL_SetRxTransitions(RAIL_Handle_t a, const RAIL_StateTransitions_t *t) { (void)a; rx_ok = t->success; return 0; }
RAIL_Status_t RAIL_SetTxTransitions(RAIL_Handle_t a, const RAIL_StateTransitions_t *t) { (void)a; tx_ok = t->success; return 0; }
RAIL_Status_t RAIL_SetStateTiming(RAIL_Handle_t a, RAIL_StateTiming_t *t) { (void)a; rxtotx = t->rxToTx; return 0; }
void RAIL_GetVersion(RAIL_Version_t *v, bool b) { (void)b; memset(v, 0, sizeof *v); }
void ll_init(RAIL_Handle_t a) { (void)a; } bool ll_connected(void) { return conn; } void ll_poll(void) {} void ll_on_event(RAIL_Handle_t a, RAIL_Events_t e) { (void)a; (void)e; }
bool ll_start(const uint8_t *ci, uint32_t t) { (void)ci; (void)t; started++; conn = 1; radio = 0; rx_ok = RAIL_RF_STATE_TX; tx_ok = RAIL_RF_STATE_IDLE; rxtotx = 77; return true; }
void sys_init(void) {} void sys_eui64(uint8_t o[8]) { memset(o, 7, 8); } void sys_watchdog_start(void) {} void sys_feed(void) {}
static uint8_t sec[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }; const uint8_t *slide_secret(void) { return sec; }
void slide_init(void) {} void slide_poll(void) {} uint32_t slide_uptime_s(void) { return now_us / 1000000u; } bool slide_flash_busy(void) { return false; } bool slide_scanning(void) { return false; } bool slide_deep_ok(void) { return true; }
void ctl_poll(void) {} void ota_poll(uint32_t s) { (void)s; } void panel_start(void) {} void panel_poll(void) {} bool panel_busy(void) { return false; } bool up_idle(void) { return true; } bool nfc_deep_ok(void) { return true; }
static bool led; void led_poll(void) {} bool led_busy(void) { return led; }
static void run(uint32_t us) { uint32_t t = now_us; while (now_us - t < us) { app_process_action(); step(); } }
int main(void)
{
  app_init();
  CHECK(acc_danger_ok(100) && !acc_danger_ok(ACC_BOOT_S), "updates after power-up");
  run(3000000); CHECK(n_adv > 75 && n_adv < 100 && !n_rsp && !n_other, "quiet room: adv %d rsp %d other %d", n_adv, n_rsp, n_other);
  int a = n_adv; peer = 1; run(3000000); CHECK(n_rsp >= n_adv - a - 1 && n_rsp > 70 && !n_other, "every request is answered: adv %d rsp %d other %d", n_adv - a, n_rsp, n_other);
  CHECK(rsp_gap == 150, "gap %u", rsp_gap); CHECK(last_rsp_n == 26 && last_rsp[0] == 0x44 && last_rsp[1] == 24 && !memcmp(last_rsp + 2, acc_addr(), 6) && last_rsp[8] == 17 && last_rsp[9] == 7 && last_rsp[25] == 0x53, "answer");
  int r = n_rsp; peer = 3; run(1000000); CHECK(n_rsp <= r + 1 && !n_other, "request for another device"); r = n_rsp; peer = 4; run(1000000); CHECK(n_rsp == r && !n_other, "foreign advertiser");
  peer = 2; run(200000); CHECK(started == 1 && n_rsp == r && !n_other, "connect: %d", started);
  peer = 0; conn = 0; run(200000); peer = 1; r = n_rsp; run(500000); CHECK(n_rsp > r + 10 && rsp_gap == 150, "answers again after a connection, gap %u", rsp_gap);
  peer = 0; now_us = 400000000u; t_last_adv = 0; run(2500000); gap_min = ~0u; gap_max = 0; a = n_adv; CHECK(app_deep_ok(), "deep sleep allowed between two events"); led = true; CHECK(!app_deep_ok(), "not while the LED is on"); led = false;
  run(10000000); CHECK(n_adv - a >= 27 && n_adv - a <= 33 && gap_min > 990000 && gap_max < 1020000, "once a second: %d gaps %u..%u", n_adv - a, gap_min, gap_max);
  uint32_t slept = 0; a = n_adv;                                           // as main.c does it: sleep, then the time is put forward
  for (int i = 0; i < 200000 && slept < 60000000u; i++) { app_process_action(); if (app_deep_ok()) { uint32_t ms = app_deep_ms(); now_us += ms * 1000u; slept += ms * 1000u; } else step(); }
  CHECK(n_adv - a > 150 && gap_max < 1020000, "advertises while sleeping: %d, gap %u", n_adv - a, gap_max);
  peer = 1; r = n_rsp; run(3000000); CHECK(n_rsp >= r + 6, "answers outside the window"); peer = 2; run(2500000); CHECK(started == 2, "can be connected outside the window");
  printf("ALL OK\n"); return 0;
}
