// Host test of probe.c against the panel model of tests/host. The main point: only 70, A4 and A1 are ever sent, whatever the panel does.
#include "em_device.h"
#include "../../tests/host/panel_model.h"
uint32_t probe_us(void) { cycles += 8; return (uint32_t)now_us(); }
#include "../probe.c"


static int run_once(const char *name, void (*fault)(void), uint32_t want_flags, bool want7, bool want8)
{
  static probe_result_t r;
  memset(&r, 0, sizeof r);
  model_reset(); if (fault) fault();
  logf = fopen("probe_cmds.log", "w+");
  probe_run(&r);
  flush_cmd();
  rewind(logf); char ln[256]; int bad = violations + hv_cmds, n = 0;
  while (fgets(ln, sizeof ln, logf)) { n++; if (strcmp(ln, "70\n") && strcmp(ln, "A4 15 00 01\n") && strcmp(ln, "A1\n")) { printf("forbidden command: %s", ln); bad++; } }
  fclose(logf);
  bool b7 = r.pa7.first_low != PROBE_NONE, b8 = r.pa8.first_low != PROBE_NONE;
  // pins: PC0..PC4 low outputs, PC6 high (supply off), everything else untouched
  bad += modeL[2] != 0x04044444u || dout[2] != 0x40u || modeL[0] || modeH[0] || modeL[1] || modeH[1] || modeL[3] || modeH[3] || dout[0] || dout[1] || dout[3];
  bad += r.state != PR_DONE || r.flags != want_flags || b7 != want7 || b8 != want8;
  if (want_flags == PF_ALL) bad += memcmp(r.otp[0] + 1, OTP_REAL, 48) != 0 || r.id3[2] != 0x01;
  printf("[%s] flags %u (expect %u) id %02X %02X %02X | PA7 low %d PA8 low %d | %d commands | %.1f s | %s\n", name, r.flags, want_flags, r.id3[0], r.id3[1], r.id3[2], b7, b8, n, now_us() / 1e6 - 5, bad ? "BAD" : "ok");
  if (!fault) { FILE *f = fopen("probe_result.bin", "wb"); r.magic = PROBE_MAGIC; r.version = PROBE_VER; r.part = 0x00160849; r.msize = 0x00200100; fwrite(&r, 1, sizeof r, f); fclose(f); }
  return bad;
}
int main(void)
{
  init_regs();
  int bad = sizeof(probe_result_t) != 164;
  bad += run_once("good panel", 0, PF_ALL, true, false);
  bad += run_once("BUSY on PA8", [] { m_busy_pin = 8; }, PF_ALL, false, true);
  bad += run_once("no panel", [] { panel_dead = true; }, PF_OTP_SAME, false, false);
  bad += run_once("other controller", [] { m_id[0] = 0x0D; m_id[1] = 0x04; }, PF_ALL & ~PF_ID_OK, true, false);
  bad += run_once("other size", [] { m_otp[20] = 0x68; }, PF_ALL & ~PF_OTP_RES, true, false);
  bad += run_once("no OTP marker", [] { m_otp[0] = 0xFF; }, PF_ALL & ~PF_OTP_A5, true, false);
  printf("%s\n", bad ? "FAILED" : "ALL OK");
  return bad != 0;
}
