// Host test of ble_panel.c + ble_splash.c (SES V300, not badge154). Build and run: see build_panel_test.sh.
// A model of the GPIO registers and of the panel (decodes the SPI bytes, answers chip ID / OTP reads, keeps BUSY low after some
// commands) runs the real state machine in simulated time. It checks: command sequence, BUSY respected, the longest blocking call
// of panel_poll(), the gating while "connected", the received image against the picture (splash generator), and the pins at the end.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "em_device.h"
#include "rail.h"
#include "panel_model.h"

// ---- the firmware under test (included as C++; it is plain C)
#include "../../firmware/inc/ble_diag.h"
volatile ble_diag_t g_diag;
static bool g_connected;
static uint32_t g_free_us;
static int16_t g_chip_dc = -32768;                // simulated chip temperature (tenths of a degree), -32768 = not ready
int16_t sys_temp_dc(void) { return g_chip_dc; }
bool ll_connected(void) { return g_connected; }
uint32_t ll_free_us(void) { return g_connected ? g_free_us : 1000000u; }
// flash model for the slot source
static uint8_t flash_mem[0x80000];
static int flash_deny_pct;         // percent of reads that fail ("flash busy")
static bool flash_dead;
bool fl_read_page(uint32_t a, uint8_t *b, uint32_t n)
{
  if (flash_dead || (int)(rand() % 100) < flash_deny_pct) return false;
  memcpy(b, flash_mem + a, n);
  return true;
}
uint32_t up_crc32(uint32_t crc, const uint8_t *p, uint32_t n)
{
  static const uint32_t t[16] = { 0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
                                  0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
  crc = ~crc;
  while (n--) { crc ^= *p++; crc = (crc >> 4) ^ t[crc & 15u]; crc = (crc >> 4) ^ t[crc & 15u]; }
  return ~crc;
}
#include "../../firmware/src/ble_splash.c"
#include "../../firmware/src/ble_panel.c"

// ---- run
enum { K_SPLASH, K_SLOT, K_SLOT_BADCRC, K_FILL_WHITE, K_SLOT_DEAD, K_SLOT_ROT };
static uint32_t frame_crc;
static char last_log[64];
static void (*fault)(void);                     // changes the model before the run
static int run_once(const char *name, bool connected, uint32_t free_pattern, int kind, uint32_t want_err = 0)
{
  model_reset();
  if (fault) fault();
  g_connected = connected; g_free_us = 0;
  snprintf(last_log, sizeof last_log, "panel_cmds_%s.log", name);
  logf = fopen(last_log, "w");
  memset((void *)&g_diag, 0, sizeof g_diag);
  flash_dead = (kind == K_SLOT_DEAD);
  panel_set_rotate(kind == K_SLOT_ROT);
  bool started = false;
  switch (kind) {
    case K_SPLASH: started = panel_show_splash(); break;
    case K_SLOT: case K_SLOT_DEAD: case K_SLOT_ROT: started = panel_show_slot(3, frame_crc); break;
    case K_SLOT_BADCRC: started = panel_show_slot(3, frame_crc ^ 1u); break;
    case K_FILL_WHITE: started = panel_show_fill(1); break;
  }
  if (!started) { printf("[%s] panel_show failed to start\n", name); return 1; }
  uint64_t t0 = now_us(), maxblock = 0, polls = 0;
  while (!panel_done() && now_us() - t0 < 250000000ull) {
    extra_us += 20;                             // the rest of the main loop
    if (connected) g_free_us = ((polls * 7) % 10 < free_pattern) ? 9000 : 1500;   // radio-free time varies
    uint64_t a = now_us();
    panel_poll();
    uint64_t d = now_us() - a;
    if (connected && g_free_us < STEP_FREE_US && d > 100) VIOL("a step of %lu us ran with only %u us radio-free time", (unsigned long)d, g_free_us);
    if (d > maxblock) maxblock = d;
    polls++;
  }
  flush_cmd(); fclose(logf);
  printf("[%s] finished=%d error=%u (expect %u) chip=%04X lines=%u refresh=%u ms total %.1f s | longest call %lu us | image bytes %u | HV commands %d | violations %d\n",
         name, panel_done(), g_diag.pn_err, want_err, g_diag.pn_chip, g_diag.pn_line, g_diag.pn_refresh_ms, (now_us() - t0) / 1e6, (unsigned long)maxblock, nimg, hv_cmds, violations);
  int bad = violations + !panel_done() + (g_diag.pn_err != want_err) + (maxblock >= STEP_FREE_US);
  bad += pin(2, 6) != 1 || pin(2, 4) || pin(2, 2) || pin(2, 3) || pin(2, 1) || pin(2, 0);      // supply off, all lines low
  bad += panel_status() != (want_err ? PST_DONE_ERR : PST_DONE_OK);
  if (want_err) return bad + (want_err != E_REFRESH && want_err != E_DCDC_ON && hv_cmds != 0);
  bad += nimg != FRAME || memcmp(otp, OTP_REAL, 48) != 0 || hv_cmds != 2;
  const uint8_t *slot = flash_mem + FL_SLOT_BASE(3);
  if (kind == K_SLOT || kind == K_SLOT_BADCRC) {
    int diff = memcmp(img, slot, FRAME) != 0;
    printf("      slot frame equals flash content: %s | crc mismatch counter %u (expect %d)\n", diff ? "NO" : "yes", g_diag.pn_crc_bad, kind == K_SLOT_BADCRC);
    bad += diff + (g_diag.pn_crc_bad != (kind == K_SLOT_BADCRC ? 1u : 0u));
  }
  if (kind == K_SLOT_ROT) {                     // turned by 180 degrees: pixel n of the frame is pixel (last - n) of the slot
    int diff = 0, total = PANEL_LINES * PANEL_PIX;
    for (int n = 0; n < total; n++) {
      int m = total - 1 - n;
      if (((img[n / 4] >> (6 - 2 * (n % 4))) & 3) != ((slot[m / 4] >> (6 - 2 * (m % 4))) & 3)) diff++;
    }
    printf("      slot turned by 180 degrees: wrong pixels %d (expect 0)\n", diff);
    bad += diff + (g_diag.pn_crc_bad != 0);
  }
  if (kind == K_FILL_WHITE) { int n = 0; for (int i = 0; i < FRAME; i++) n += img[i] != 0x55; bad += n; }
  if (kind == K_SPLASH) {                       // landscape, flex cable on the right: line = x, pixel = 151 - y
    int diff = 0, used[4] = { 0, 0, 0, 0 };
    for (int x = 0; x < 296; x++) for (int y = 0; y < 152; y++) {
      int p = 151 - y; uint32_t c = (img[x * 38 + p / 4] >> (6 - 2 * (p % 4))) & 3u;
      diff += c != pixel_code(x, y); used[c]++;
    }
    printf("      splash: wrong pixels %d (expect 0) | black %d white %d yellow %d red %d\n", diff, used[0], used[1], used[2], used[3]);
    bad += diff + !used[0] + !used[1];
  }
  return bad;
}

static int check_log(const char *want)
{
  char got[2048]; FILE *f = fopen(last_log, "r"); size_t n = fread(got, 1, sizeof got - 1, f); fclose(f); got[n] = 0;
  if (strcmp(got, want) == 0) { printf("      command sequence as in Epd266Y.cpp: yes\n"); return 0; }
  printf("      command sequence DIFFERS, got:\n%s", got);
  return 1;
}

int main(void)
{
  init_regs();
  srand(7);
  memset(flash_mem, 0xFF, sizeof flash_mem);
  for (int i = 0; i < FRAME; i++) flash_mem[FL_SLOT_BASE(3) + i] = (uint8_t)(rand() >> 7);
  frame_crc = up_crc32(0, flash_mem + FL_SLOT_BASE(3), FRAME);
  int bad = 0;
  if (!BOARD_PANEL_HV) {                        // whatever is asked for: chip ID and OTP are read, nothing else is sent
    int kinds[] = { K_SPLASH, K_SLOT, K_FILL_WHITE };
    for (int k : kinds) { bad += run_once("no_hv", k == K_SLOT, 4, k, E_HV_OFF); bad += memcmp(otp, OTP_REAL, 48) != 0; bad += check_log("70\nA4 15 00 01\nA1\n"); }
    fault = [] { m_otp[0] = 0xFF; }; bad += run_once("no_hv_bad_otp", false, 0, K_FILL_WHITE, E_OTP_MARK);
    printf("%s\n", bad ? "FAILED" : "ALL OK");
    return bad != 0;
  }
  if (PANEL_LINES * PANEL_LINE_BYTES != FRAME || PANEL_FRAME_BYTES != FRAME || PANEL_PIX != 4 * PANEL_LINE_BYTES || FL_SLOT_REC < FRAME || FL_SLOT_REC % 256 || FL_SLOT_REC + 256 > FL_SLOT_SIZE) { printf("FAIL: sizes\n"); bad++; }
  bad += run_once("splash_adv", false, 0, K_SPLASH);
  bad += run_once("splash_conn", true, 4, K_SPLASH);
  bad += run_once("slot_adv", false, 0, K_SLOT);
  flash_deny_pct = 40;
  bad += run_once("slot_conn_flaky_flash", true, 4, K_SLOT);
  flash_deny_pct = 0;
  bad += run_once("slot_badcrc", false, 0, K_SLOT_BADCRC);
  bad += run_once("slot_rot", false, 0, K_SLOT_ROT);
  bad += run_once("fill_white", false, 0, K_FILL_WHITE);
  bad += check_log("70\nA4 15 00 01\nA1\nE0 02\nE6 19\nA5\n01 07\n00 2F 29\n03 10 54 44\n06 0F 00 3F 0A 25 15 1A\n50 37\n60 02 02\n"
                   "61 00 98 01 28\nE7 1C\nE3 22\n4D 78\nB4 D0\nB5 02\nE9 01\n30 08\n10 [11248 bytes]\n04\n12 00\n02 00\n");
  // faults: the update ends with the right error, the panel supply goes off, no high voltage unless the panel was recognised
  bad += run_once("slot_flash_dead", false, 0, K_SLOT_DEAD, E_FLASH);
  fault = [] { panel_dead = true; };                          bad += run_once("no_panel_busy_floats_low", false, 0, K_FILL_WHITE, E_RESET);
  fault = [] { panel_dead = true; m_float = 1; };             bad += run_once("no_panel_busy_floats_high", false, 0, K_FILL_WHITE, E_CHIP);
  fault = [] { m_id[0] = 0x0D; m_id[1] = 0x04; };             bad += run_once("other_chip", false, 0, K_FILL_WHITE, E_CHIP);
  fault = [] { m_otp[0] = 0xFF; };                            bad += run_once("otp_marker", false, 0, K_FILL_WHITE, E_OTP_MARK);
  fault = [] { m_otp[20] = 0x68; m_otp[21] = 0; m_otp[22] = 0xD4; }; bad += run_once("otp_other_size", false, 0, K_FILL_WHITE, E_OTP_RES);
  fault = [] { m_stuck_cmd = 0xA4; };                         bad += run_once("stuck_a4", false, 0, K_FILL_WHITE, E_OTP_ADDR);
  fault = [] { m_stuck_cmd = 0xA5; };                         bad += run_once("stuck_a5", false, 0, K_FILL_WHITE, E_A5);
  fault = [] { m_stuck_cmd = 0x04; };                         bad += run_once("stuck_dcdc", false, 0, K_FILL_WHITE, E_DCDC_ON);
  fault = [] { m_stuck_cmd = 0x12; };                         bad += run_once("stuck_refresh", false, 0, K_FILL_WHITE, E_REFRESH);
  fault = 0;
  {   // temperature handed to the panel: the set value, or the chip sensor in auto mode (rounded, 0..50, the set value when not ready)
    struct { int16_t dc; bool au; int8_t set; int8_t want; } tc[] = { { 234, false, 21, 21 }, { 234, true, 21, 23 }, { 236, true, 21, 24 }, { -35, true, 21, 0 },
                                                                    { -32768, true, 18, 18 }, { 900, true, 21, 50 }, { 234, false, -20, 0 }, { 234, false, 60, 50 } };
    for (unsigned i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
      g_chip_dc = tc[i].dc; panel_set_auto_temp(tc[i].au); panel_set_temp(tc[i].set);
      bad += run_once("temp_case", false, 0, K_FILL_WHITE);
      if (panel_temp_used() != tc[i].want) { printf("FAIL temp case %u: used %d, wanted %d\n", i, panel_temp_used(), tc[i].want); bad++; }
    }
  }
  printf("%s\n", bad ? "FAILED" : "ALL OK");
  return bad != 0;
}
