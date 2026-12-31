// V300 4.2": front LED, see ble_led.h.
#include "ble_led.h"
#include "em_device.h"
#include "rail.h"

#define PWM_TOP (38400000u / 5000u - 1u)

static uint8_t cur, lit;
static bool blinking;
static uint32_t t_end, t_blink;

static void mode(int port, int pin, uint32_t m) { GPIO->P[port].MODEL = (GPIO->P[port].MODEL & ~(0xFu << (pin * 4))) | (m << (pin * 4)); }

static void pump(bool on)
{
  if (on) {
    CMU->CLKEN0 |= CMU_CLKEN0_TIMER0 | CMU_CLKEN0_GPIO;
    TIMER0->CFG = 0;
    TIMER0->CC[0].CFG = TIMER_CC_CFG_MODE_PWM;
    TIMER0->EN = TIMER_EN_EN;
    TIMER0->TOP = PWM_TOP;
    TIMER0->CC[0].OC = PWM_TOP / 2u;
    TIMER0->CC[0].CTRL = TIMER_CC_CTRL_CMOA_CLEAR | TIMER_CC_CTRL_COFOA_SET;
    GPIO->P_CLR[2].DOUT = 1u << 7;
    mode(2, 7, 4);
    GPIO->TIMERROUTE[0].CC0ROUTE = (2u << _GPIO_TIMER_CC0ROUTE_PORT_SHIFT) | (7u << _GPIO_TIMER_CC0ROUTE_PIN_SHIFT);
    GPIO->TIMERROUTE[0].ROUTEEN = GPIO_TIMER_ROUTEEN_CC0PEN;
    TIMER0->CNT = 0;
    TIMER0->CMD = TIMER_CMD_START;
  } else {
    TIMER0->CMD = TIMER_CMD_STOP;
    for (uint32_t i = 0; i < 100000u && (TIMER0->STATUS & (TIMER_STATUS_RUNNING | TIMER_STATUS_SYNCBUSY)); i++) { }   // EN = 0 before that is a bus fault
    GPIO->TIMERROUTE[0].ROUTEEN = 0;
    TIMER0->EN = 0;
    CMU->CLKEN0 &= ~CMU_CLKEN0_TIMER0;
    mode(2, 7, 0);
  }
}

static void light(uint8_t mask)
{
  if (mask == lit) return;
  for (int k = 0; k < 4; k++) {
    if ((mask >> k) & 1u) { GPIO->P_SET[1].DOUT = 1u << (k + 1); mode(1, k + 1, 4); }
    else { GPIO->P_CLR[1].DOUT = 1u << (k + 1); mode(1, k + 1, 0); }
  }
  if (mask && !lit) pump(true);
  if (!mask && lit) pump(false);
  lit = mask;
}

void led_show(uint8_t mask, uint8_t secs, bool blink)
{
  if (secs > 60u) secs = 60u;
  cur = secs ? (uint8_t)(mask & 0x0Fu) : 0u;
  blinking = blink;
  t_blink = RAIL_GetTime();
  t_end = t_blink + (uint32_t)secs * 1000000u;
  light(cur);
}

void led_poll(void)
{
  if (!cur) return;
  uint32_t now = RAIL_GetTime();
  if ((int32_t)(now - t_end) >= 0) { cur = 0; light(0); return; }
  if (blinking) light((((uint32_t)(now - t_blink) / 300000u) & 1u) ? 0u : cur);
}

bool led_busy(void) { return cur != 0; }
