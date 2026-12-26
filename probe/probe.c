// Read-only probe of the e-paper panel of a VUSION 2.6 BWRY (GU140) tag: chip ID (70) and OTP (A4, A1). Nothing else is ever sent, so
// the panel's DC/DC stays off. Only PC0..PC4 and PC6 are driven; PA7 and PA8 are read with a pull-up. Flash (PA0, PA4..PA6, PB0), NFC
// (PC5, PD2, PD3), LEDs (PB1..PB4, PC7) and the SWD pins are left alone.
// The timing does not depend on BUSY, because its pin is not known for sure on this board: both candidates are recorded instead.
#include "em_device.h"
#include "probe.h"

#define PA 0
#define PC 2
enum { SDA = 0, SCLK = 1, CS = 2, DC = 3, RST = 4, ONOFF = 6 };
enum { M_OFF = 0, M_PULL = 2, M_OUT = 4 };

extern uint32_t probe_us(void);                  // free running microseconds
static void wait_us(uint32_t us) { uint32_t t = probe_us(); while ((uint32_t)(probe_us() - t) < us) { } }

static void hi(int port, int pin) { GPIO->P_SET[port].DOUT = 1u << pin; }
static void lo(int port, int pin) { GPIO->P_CLR[port].DOUT = 1u << pin; }
static uint32_t in(int port, int pin) { return (GPIO->P[port].DIN >> pin) & 1u; }
static void mode(int port, int pin, uint32_t m)
{
  uint32_t sh = (uint32_t)(pin & 7) * 4u;
  if (pin < 8) GPIO->P[port].MODEL = (GPIO->P[port].MODEL & ~(0xFu << sh)) | (m << sh);
  else GPIO->P[port].MODEH = (GPIO->P[port].MODEH & ~(0xFu << sh)) | (m << sh);
}

#define HALF 5u                                  // SPI half period, us
static void select(void) { lo(PC, CS); wait_us(HALF); }
static void deselect(void) { wait_us(HALF); hi(PC, CS); wait_us(HALF); }      // the clock is low here

static void wr(uint32_t b)
{
  for (int k = 7; k >= 0; k--) {
    if ((b >> k) & 1u) hi(PC, SDA); else lo(PC, SDA);
    wait_us(HALF);
    hi(PC, SCLK);
    wait_us(HALF);
    lo(PC, SCLK);
  }
}
static uint8_t rd(void)
{
  uint32_t v = 0;
  for (int k = 0; k < 8; k++) {
    wait_us(HALF);
    hi(PC, SCLK);
    wait_us(HALF);
    v = (v << 1) | in(PC, SDA);
    lo(PC, SCLK);
  }
  return (uint8_t)v;
}
static void command(uint32_t c) { lo(PC, DC); select(); wr(c); deselect(); hi(PC, DC); }
static void data(uint32_t b) { select(); wr(b); deselect(); }
static uint8_t read1(void) { select(); uint8_t v = rd(); deselect(); return v; }
static void sda_in(void) { hi(PC, SDA); mode(PC, SDA, M_PULL); wait_us(HALF); }
static void sda_out(void) { lo(PC, SDA); mode(PC, SDA, M_OUT); }

static void reset_panel(void)
{
  hi(PC, RST); wait_us(10000);
  lo(PC, RST); wait_us(20000);
  hi(PC, RST);
}

static void look(volatile probe_busy_t *b, uint32_t level, uint32_t *last, uint32_t t)
{
  if (!level) { if (b->first_low == PROBE_NONE) b->first_low = t; b->last_low = t; }
  if (level != *last) { b->edges++; *last = level; }
}
static void watch_busy(volatile probe_result_t *r)
{
  uint32_t t0 = probe_us(), l7 = in(PA, 7), l8 = in(PA, 8), t;
  r->pa7.first_low = r->pa7.last_low = r->pa8.first_low = r->pa8.last_low = PROBE_NONE;
  while ((t = probe_us() - t0) < 300000u) { look(&r->pa7, in(PA, 7), &l7, t); look(&r->pa8, in(PA, 8), &l8, t); }
}

static void read_otp(volatile probe_result_t *r, int n)
{
  reset_panel();
  wait_us(300000);
  command(0x70);                                 // the OTP read wants the ID read first
  wait_us(8000);
  sda_in();
  r->id2[0] = read1(); r->id2[1] = read1();
  sda_out();
  command(0xA4);
  data(0x15); data(0x00); data(0x01);
  wait_us(100000);
  command(0xA1);
  sda_in();
  for (int i = 0; i < 49; i++) r->otp[n][i] = read1();
  sda_out();
}

static int id_ok(uint32_t a, uint32_t b) { return (a == 0x83u || a == 0x03u) && b == 0x02u; }

void probe_run(volatile probe_result_t *r)
{
  r->state = PR_RUNNING;
  CMU->CLKEN0 |= CMU_CLKEN0_GPIO;

  // supply off, all lines low, then on (PC6 low = on)
  hi(PC, ONOFF);
  for (int p = SDA; p <= RST; p++) lo(PC, p);
  mode(PC, ONOFF, M_OUT);
  for (int p = SDA; p <= RST; p++) mode(PC, p, M_OUT);
  wait_us(200000);
  lo(PC, ONOFF);
  wait_us(20000);
  hi(PC, DC); hi(PC, CS);
  hi(PA, 7); hi(PA, 8);
  mode(PA, 7, M_PULL); mode(PA, 8, M_PULL);

  reset_panel();
  watch_busy(r);

  lo(PC, DC); select(); wr(0x70); hi(PC, DC);    // chip ID in one CS pulse
  sda_in();
  for (int i = 0; i < 3; i++) r->id3[i] = rd();
  deselect();
  sda_out();

  read_otp(r, 0);
  read_otp(r, 1);

  // everything low, supply off, inputs released
  mode(PA, 7, M_OFF); mode(PA, 8, M_OFF);
  lo(PA, 7); lo(PA, 8);
  for (int p = SDA; p <= RST; p++) lo(PC, p);
  wait_us(1000);
  hi(PC, ONOFF);

  static const uint8_t res[4] = { 0x00, 0x98, 0x01, 0x28 };
  uint32_t f = PF_OTP_RES | PF_OTP_SAME;
  if (id_ok(r->id3[0], r->id3[1]) && id_ok(r->id2[0], r->id2[1])) f |= PF_ID_OK;
  if (r->otp[0][1] == 0xA5u) f |= PF_OTP_A5;
  for (int i = 0; i < 4; i++) if (r->otp[0][20 + i] != res[i]) f &= ~PF_OTP_RES;
  for (int i = 1; i < 49; i++) if (r->otp[0][i] != r->otp[1][i]) f &= ~PF_OTP_SAME;
  r->flags = f;
  r->state = PR_DONE;
}
