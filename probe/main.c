// Start-up of the probe. It is loaded into RAM over SWD and runs there: nothing is written to the flash.
#include "em_device.h"
#include "probe.h"

#define R ((volatile probe_result_t *)PROBE_ADDR)
extern uint32_t __bss_start__, __bss_end__, __stack_top;

static uint32_t cyc_last, cyc_rest, us_now;
uint32_t probe_us(void)                          // SysTick counts down 24 bits at 20 MHz (0.8 s); called far more often than that
{
  uint32_t v = SysTick->VAL, d = (cyc_last - v) & 0xFFFFFFu;
  cyc_last = v;
  cyc_rest += d;
  us_now += cyc_rest / 20u;
  cyc_rest %= 20u;
  return us_now;
}

__attribute__((used, noreturn)) static void run(void)
{
  for (uint32_t *p = &__bss_start__; p < &__bss_end__; p++) *p = 0;
  for (uint32_t i = 0; i < sizeof(probe_result_t) / 4u; i++) ((volatile uint32_t *)PROBE_ADDR)[i] = 0;
  R->version = PROBE_VER;
  R->part = DEVINFO->PART;
  R->msize = DEVINFO->MSIZE;
  R->magic = PROBE_MAGIC;
  CMU->SYSCLKCTRL = (CMU->SYSCLKCTRL & ~_CMU_SYSCLKCTRL_CLKSEL_MASK) | CMU_SYSCLKCTRL_CLKSEL_FSRCO;    // 20 MHz, the reset default
  SysTick->LOAD = 0xFFFFFFu;
  SysTick->VAL = 0;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
  probe_run(R);
  for (;;) R->heartbeat++;
}

__attribute__((naked, noreturn, section(".entry"))) void entry(void)
{
  __asm volatile("cpsid i\n ldr r0, =__stack_top\n msr msp, r0\n b %0\n" : : "i"(run));
}
