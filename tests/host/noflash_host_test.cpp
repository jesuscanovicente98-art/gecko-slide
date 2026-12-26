// The real slide / upload / flash / NFC / access / control code together, with ble_board.h as shipped (no flash, no NFC): nothing may hang
// waiting for the missing chips, no pin may be touched, and OTA must still be possible, but only for somebody who powered the tag up.
#include <stdio.h>
#include <string.h>
#include "em_device.h"
#include "rail.h"
#include "ble_board.h"
#include "ble_slide.h"
#include "ble_up.h"
#include "ble_flash.h"
#include "ble_nfc.h"
#include "ble_acc.h"
#include "ble_ctl.h"
#include "ble_panel.h"
#include "ble_sys.h"
#include "ble_ota.h"
#include "ble_diag.h"
#include "ble_ll.h"
#include "ble_att.h"
#if BOARD_HAS_FLASH || BOARD_HAS_NFC || BOARD_PANEL_HV
#error "this test is for the shipped settings of ble_board.h"
#endif

volatile ble_diag_t g_diag;
uint32_t SystemCoreClock = 38400000u;
static int pin_writes;
uint32_t sim_rd(uint32_t) { return 0; }
void sim_wr(uint32_t, uint32_t) { pin_writes++; }
GpioT g_gpio; CmuT g_cmu;
extern uint16_t batt_host_mv;
static uint32_t now_us;
uint32_t RAIL_GetTime(void) { return now_us; }
RAIL_Status_t RAIL_SetTxPowerDbm(RAIL_Handle_t, RAIL_TxPower_t) { return 0; }
RAIL_TxPower_t RAIL_GetTxPowerDbm(RAIL_Handle_t) { return 60; }
uint16_t RAIL_GetRadioEntropy(RAIL_Handle_t, uint8_t *b, uint16_t n) { memset(b, 0x5A, n); return n; }
RAIL_Handle_t sl_rail_util_get_handle(int) { return 0; }
bool ll_connected(void) { return true; }
uint32_t ll_free_us(void) { return 100000; }
uint8_t ll_outbox_free(void) { return 16; }
static uint8_t nq[4096][20]; static int nt;
bool att_notify(const uint8_t *d, uint8_t len) { memcpy(nq[nt % 4096], d, len); nt++; return true; }
static int fills;
bool panel_busy(void) { return false; }
bool panel_show_slot(uint8_t, uint32_t) { return false; }
bool panel_show_fill(uint8_t) { fills++; return true; }
bool panel_show_splash(void) { return true; }
void panel_set_temp(int8_t) {} void panel_set_auto_temp(bool) {} void panel_set_rotate(bool) {}
panel_status_t panel_status(void) { return PST_DONE_ERR; } uint8_t panel_error(void) { return 13; }
panel_src_t panel_source(void) { return PSRC_SPLASH; } uint8_t panel_shown(void) { return 0; }
uint32_t panel_count(void) { return 1; } bool panel_flash_busy(void) { return false; } int8_t panel_temp_used(void) { return 25; }
int16_t sys_temp_dc(void) { return 250; } void sys_reboot(void) {} uint32_t sys_reset_cause(void) { return 0; }
void sys_eui64(uint8_t o[8]) { memset(o, 1, 8); } uint32_t sys_part(void) { return 0; } uint32_t sys_mem_kb(void) { return 0; }
static uint32_t ota_bytes; static int ota_commits;
bool ota_erase_meta(void) { return true; } bool ota_erase_page(uint32_t) { return true; }
bool ota_write_page(uint32_t, const uint8_t *) { ota_bytes += 256; return true; } bool ota_commit(uint32_t, uint32_t) { ota_commits++; return true; }

static int fails;
#define CHECK(c, t) do { bool k_ = (c); printf("%-4s %s\n", k_ ? "ok" : "FAIL", t); if (!k_) fails++; } while (0)
static void run_ms(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { now_us += 1000; slide_poll(); ctl_poll(); up_poll(); } }
static bool write(const uint8_t *v, uint8_t n) { return ctl_gate(v, n) || ctl_write(v, n) || up_write(v, n); }
static const uint8_t *answer(uint8_t op) { for (int i = nt - 1; i >= 0; i--) if (nq[i][0] == op) return nq[i]; return 0; }

int main(void)
{
  uint8_t eui[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
  batt_host_mv = 3000;
  slide_init();
  acc_init(eui, slide_secret());
  ctl_reset(); up_reset();
  run_ms(3000);
  CHECK(!slide_scanning() && !slide_flash_busy() && !fl_busy() && up_idle(), "nothing waits for the missing flash");
  CHECK(slide_cfg()->interval_min == 60 && slide_cfg()->temp_c == 25, "default settings");
  bool empty = true; for (int s = 1; s <= 10; s++) empty = empty && !slide_slot((uint8_t)s)->show;
  CHECK(empty && slide_next() == SLR_BAD_SLOT, "no slides");
  slide_cfg_t c = *slide_cfg(); c.interval_min = 5; c.flags = 1; slide_set_cfg(&c); run_ms(100);
  CHECK(slide_cfg()->interval_min == 5 && slide_deep_ok(), "settings work until the restart and do not block deep sleep");

  nt = 0; { uint8_t v[] = { 0x31 }; write(v, 1); } run_ms(500);
  CHECK(answer(0xB1) && answer(0xB1)[1] == 10, "slot list is answered");
  nt = 0; { uint8_t v[] = { 0x38, 1 }; write(v, 2); } run_ms(50);
  CHECK(fills == 1 && answer(0xB3) && answer(0xB3)[2] == SLR_OK, "plain colour reaches the panel code");
  nt = 0; { uint8_t v[] = { 0x10, 1, 0xF0, 0x2B, 0, 0, 1 }; write(v, 7); } run_ms(50);
  CHECK(answer(0x90) && answer(0x90)[1] == 1 && up_idle(), "slide upload is refused at once");
  nt = 0; { uint8_t v[] = { 0x24, 1 }; write(v, 2); } run_ms(50);
  CHECK(answer(0xA4) && answer(0xA4)[2] == 9 && up_idle(), "slot check is refused at once");
  nt = 0; { uint8_t v[] = { 0x3F, 0x10 }; write(v, 2); } run_ms(200);
  CHECK(answer(0xB3) && answer(0xB3)[2] == SLR_BAD_SLOT && nfc_state()->state == 0, "NFC command is refused");

  uint8_t ota[] = { 0x10, 2, 0, 2, 0, 0 };                       // OTA of 512 bytes
  nt = 0; write(ota, 6); run_ms(50);
  CHECK(answer(0xB3) && answer(0xB3)[1] == 0x10 && answer(0xB3)[2] == SLR_LOCKED && !answer(0x90), "OTA is locked without a power-up");
  nt = 0; { uint8_t v[] = { 0x25, 0xA5 }; acc_danger_arm_for(slide_uptime_s(), 180); write(v, 2); } run_ms(50);
  CHECK(answer(0xA5) && answer(0xA5)[1] == 1 && up_idle(), "erase-all is refused");
  nt = 0; write(ota, 6); run_ms(100);
  CHECK(answer(0x90) && answer(0x90)[1] == 0 && answer(0x90)[2] == 2, "OTA starts inside the power-up window");
  for (uint8_t i = 0; i < 32; i++) { uint8_t v[19] = { 0x11, i, 0 }; write(v, 19); }
  for (uint8_t p = 0; p < 2; p++) { uint8_t v[] = { 0x12, p, 0 }; write(v, 3); run_ms(10); }
  { uint8_t v[] = { 0x13 }; write(v, 1); } run_ms(10);
  CHECK(ota_bytes == 512 && ota_commits == 1 && answer(0x94) && answer(0x94)[1] == 0, "OTA runs to the end");
  run_ms(181000); nt = 0; write(ota, 6); run_ms(50);
  CHECK(answer(0xB3) && answer(0xB3)[2] == SLR_LOCKED, "locked again after 180 s");
  nfc_deep_prep(true); nfc_deep_prep(false); fl_init();
  CHECK(pin_writes == 0, "no pin of the flash or the NFC chip was touched");
  printf(fails ? "FAILED (%d)\n" : "ALL OK\n", fails);
  return fails != 0;
}
