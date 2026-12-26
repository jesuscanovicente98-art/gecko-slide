// Host tests: simulated time, GPIO registers and a model of the E2266QS0F9 panel (decodes the bit-banged SPI, answers chip ID and OTP
// reads, moves BUSY). Included once by panel_host_test.cpp and by probe/test/probe_host_test.cpp.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "em_device.h"

// ---- simulated time and registers
static uint64_t cycles;                       // CPU cycles at 38.4 MHz
static uint64_t extra_us;                     // time spent "elsewhere" (the rest of the main loop)
static const uint32_t CPU_MHZ = 38;
uint32_t SystemCoreClock = 38400000u;
uint32_t RAIL_GetTime(void) { return (uint32_t)(cycles / CPU_MHZ + extra_us); }
static uint64_t now_us(void) { return cycles / CPU_MHZ + extra_us; }

static uint32_t sim_cyc(void) { cycles += 2; return (uint32_t)cycles; }
[[maybe_unused]] static uint32_t dummy_demcr, dummy_dwtctrl;
#define DEMCR dummy_demcr
#define DWT_CTRL dummy_dwtctrl
#define DWT_CYCCNT (sim_cyc())

GpioT g_gpio; CmuT g_cmu;
static uint32_t clken, modeL[4], modeH[4], dout[4];

// ---- panel model (E2266QS0F9)
// OTP block read from a real panel (doc/panel-2.66-zoll-bwry.md of DocBigs-Lab/ses-imagotag-bwr-epaper)
static const uint8_t OTP_REAL[48] = {
  0xA5,0x18,0xBB,0x07,0x01,0x53,0x50,0x51,0x32,0x46,0x39,0x04,0x00,0x00,0x00,0x00,
  0x07,0x2F,0x29,0x00,0x98,0x01,0x28,0x0F,0x00,0x3F,0x0A,0x25,0x15,0x1A,0x10,0x54,
  0x44,0x1C,0x00,0x00,0x00,0x00,0x00,0x37,0x02,0x02,0x22,0x78,0xD0,0x02,0x0F,0x00 };
#define FRAME 11248
static uint8_t m_otp[48]; static uint8_t m_id[3]; static bool panel_dead;   // dead: no panel connected
static int m_busy_pin = 7; static int m_float;   // m_float: what a floating input without pull reads
static uint32_t m_stuck_cmd;                  // BUSY never comes back after this command (0 = off)
static uint64_t low_from_us, low_until_us, pending_busy_us;
static int prev_rst, prev_sclk, prev_cs, nbits, rd_rises, cs_rd, have_cmd, ndata, violations, hv_on, hv_cmds;
static uint32_t shift, last_cmd, nimg, id_seen, otp_armed;
static uint8_t datab[64];
static uint8_t img[FRAME + 128];
static FILE *logf;
#define VIOL(...) do { violations++; printf("VIOLATION: " __VA_ARGS__); printf("\n"); } while (0)
static int pin(int port, int n) { return (dout[port] >> n) & 1; }
static int mode_of(int port, int n) { uint32_t w = n < 8 ? modeL[port] : modeH[port]; return (w >> ((n & 7) * 4)) & 0xF; }
static int powered(void) { return !panel_dead && mode_of(2, 6) == 4 && pin(2, 6) == 0; }
static int ready_now(void) { uint64_t t = now_us(); return powered() && pin(2, 4) && !(t >= low_from_us && t < low_until_us); }
static void busy_for(uint64_t delay, uint64_t us) { low_from_us = now_us() + delay; low_until_us = low_from_us + us; }
static void model_reset(void)
{
  memset(modeL, 0, sizeof modeL); memset(modeH, 0, sizeof modeH); memset(dout, 0, sizeof dout);
  memcpy(m_otp, OTP_REAL, 48); m_id[0] = 0x83; m_id[1] = 0x02; m_id[2] = 0x01; panel_dead = false; m_busy_pin = 7; m_float = 0; m_stuck_cmd = 0;
  cycles = 0; extra_us = 5000000; low_from_us = low_until_us = pending_busy_us = 0;
  prev_rst = prev_sclk = 0; prev_cs = 1; nbits = rd_rises = cs_rd = have_cmd = ndata = violations = hv_on = hv_cmds = 0;
  shift = last_cmd = nimg = id_seen = otp_armed = 0; memset(img, 0xEE, sizeof img);
}
static void flush_cmd(void)
{
  if (!have_cmd) return;
  if (last_cmd == 0x10) fprintf(logf, "10 [%u bytes]\n", nimg);
  else { fprintf(logf, "%02X", last_cmd); for (int i = 0; i < ndata; i++) fprintf(logf, " %02X", datab[i]); fprintf(logf, "\n"); }
  have_cmd = 0; ndata = 0;
}
static void after_command(uint32_t c)          // the command is complete: how long BUSY goes low (it reacts a little later than CS)
{
  uint64_t us = c == 0x04 ? 50000 : c == 0x12 ? 22400000 : c == 0x02 ? 1500000 : c == 0xA5 ? 5000 : c == 0xA4 ? 2000 : 0;
  if (us && c == m_stuck_cmd) us = 1ull << 50;
  pending_busy_us = us;
}
static void byte_done(int dc, uint32_t v)
{
  if (!ready_now() && !(v == 0x02 || last_cmd == 0x02)) VIOL("byte %02X clocked while BUSY is low (t=%.3f s)", v, now_us() / 1e6);   // 02 may have to stop a panel that hangs
  if (!dc) {
    flush_cmd();
    have_cmd = 1; last_cmd = v; ndata = 0; rd_rises = 0;
    if (v == 0x10) nimg = 0;
    if (v == 0x70) id_seen = 1;
    if (v == 0x04 || v == 0x12) {
      hv_cmds++;
      if (memcmp(m_otp, OTP_REAL, 48) != 0 || m_id[0] != 0x83) VIOL("high voltage command %02X on a wrong panel", v);
      if (nimg != FRAME) VIOL("high voltage command %02X without a complete image", v);
    }
    if (v == 0x04) hv_on = 1;
    if (v == 0x12 && !hv_on) VIOL("refresh without DC/DC");
    if (v == 0x04 || v == 0xA5) after_command(v);
  } else {
    if (last_cmd == 0x10) { if (nimg < sizeof img) img[nimg] = (uint8_t)v; nimg++; }
    else if (ndata < 64) datab[ndata++] = (uint8_t)v;
    if (last_cmd == 0x12 && ndata == 1) after_command(0x12);
    if (last_cmd == 0x02 && ndata == 1) { after_command(0x02); hv_on = 0; }
    if (last_cmd == 0xA4 && ndata == 3) { otp_armed = id_seen && datab[0] == 0x15 && datab[1] == 0 && datab[2] == 1; after_command(0xA4); }
  }
}
static void panel_update(void)
{
  int rst = pin(2, 4), sclk = pin(2, 1), cs = pin(2, 2), dc = pin(2, 3);
  if (!powered()) {
    if (hv_on && !panel_dead) { VIOL("panel supply cut with the DC/DC on"); hv_on = 0; }
    prev_rst = rst; prev_sclk = sclk; prev_cs = cs; return;
  }
  if (rst && !prev_rst) { busy_for(1000, 49000); id_seen = otp_armed = 0; }   // high for 1 ms, low, really ready after 50 ms
  prev_rst = rst;
  if (cs && !prev_cs) {
    if (sclk) VIOL("CS rises while the clock is high (the next read would be shifted)");
    if (nbits) VIOL("CS rises in the middle of a byte");
    nbits = 0; shift = 0; cs_rd = 0;
    if (pending_busy_us) { busy_for(20, pending_busy_us); pending_busy_us = 0; }
  }
  if (sclk && !prev_sclk && !cs) {
    if (mode_of(2, 0) == 4) { shift = (shift << 1) | (uint32_t)pin(2, 0); if (++nbits == 8) { byte_done(dc, shift & 0xFF); nbits = 0; shift = 0; } }
    else {
      if (!dc) VIOL("read with DC low");
      if (!ready_now()) VIOL("read while BUSY is low");
      rd_rises++;
      if (++cs_rd > 8 && last_cmd == 0xA1) VIOL("more than one OTP byte in a CS pulse");
    }
  }
  prev_sclk = sclk; prev_cs = cs;
}
static int sda_bit(void)                        // -1 = the panel does not drive the line
{
  if (!powered() || !have_cmd || rd_rises == 0) return -1;
  uint32_t n = (uint32_t)rd_rises - 1;
  if (last_cmd == 0x70) return n < 24 ? (m_id[n / 8] >> (7 - n % 8)) & 1 : 0;
  if (last_cmd == 0xA1 && otp_armed) { if (n < 8) return 0; uint32_t m = n - 8; return m < 48 * 8 ? (m_otp[m / 8] >> (7 - m % 8)) & 1 : 0; }
  return -1;
}
// register ids: bits 12..15 kind (0 P, 1 P_SET, 2 P_CLR, 3 CMU), 8..11 port, 0..3 reg (0 MODEL 1 MODEH 2 DOUT 3 DIN)
uint32_t sim_rd(uint32_t id)
{
  cycles += 4;
  uint32_t kind = id >> 12, port = (id >> 8) & 15, reg = id & 15;
  if (kind == 3) return clken;
  if (kind == 0) {
    if (reg == 0) return modeL[port];
    if (reg == 1) return modeH[port];
    if (reg == 2) return dout[port];
    if (reg == 3) {
      uint32_t v = 0;
      for (int i = 0; i < 16; i++) {
        int bit = 0;
        if (mode_of((int)port, i) == 4) bit = pin((int)port, i);
        else if (mode_of((int)port, i) == 1) bit = m_float;
        else if (mode_of((int)port, i) == 2) bit = pin((int)port, i);              // floating input: follows the pull
        if (mode_of((int)port, i) != 4) {
          if (port == 0 && i == m_busy_pin && !panel_dead) bit = ready_now();
          if (port == 2 && i == 0 && sda_bit() >= 0) bit = sda_bit();
        }
        v |= (uint32_t)bit << i;
      }
      return v;
    }
  }
  return 0;
}
void sim_wr(uint32_t id, uint32_t v)
{
  cycles += 4;
  uint32_t kind = id >> 12, port = (id >> 8) & 15, reg = id & 15;
  if (kind == 3) { clken = v; return; }
  if (kind == 0) { if (reg == 0) modeL[port] = v; if (reg == 1) modeH[port] = v; if (reg == 2) dout[port] = v; }
  if (kind == 1 && reg == 2) dout[port] |= v;
  if (kind == 2 && reg == 2) dout[port] &= ~v;
  panel_update();
}
static void init_regs(void)
{
  for (int p = 0; p < 4; p++) {
    PortRegs *t[3] = { &g_gpio.P[p], &g_gpio.P_SET[p], &g_gpio.P_CLR[p] };
    for (int k = 0; k < 3; k++) {
      t[k]->MODEL.id = (uint32_t)(k << 12 | p << 8 | 0); t[k]->MODEH.id = (uint32_t)(k << 12 | p << 8 | 1);
      t[k]->DOUT.id = (uint32_t)(k << 12 | p << 8 | 2); t[k]->DIN.id = (uint32_t)(k << 12 | p << 8 | 3);
    }
  }
  g_cmu.CLKEN0.id = 3u << 12;
}

