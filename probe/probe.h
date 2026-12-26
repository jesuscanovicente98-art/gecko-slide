// Result of the read-only panel probe, at a fixed RAM address so that it can be read over SWD (probe/decode.py knows this layout).
#ifndef PROBE_H
#define PROBE_H
#include <stdint.h>

#define PROBE_ADDR   0x20007000u
#define PROBE_MAGIC  0x36363250u      // "P266"
#define PROBE_VER    1u
#define PROBE_NONE   0xFFFFFFFFu

enum { PR_RUNNING = 1, PR_DONE = 2 };
// flags
#define PF_ID_OK     1u               // 83 02 (or 03 02) in both ways of reading
#define PF_OTP_A5    2u               // first OTP byte is A5
#define PF_OTP_RES   4u               // resolution in the OTP is 152 x 296
#define PF_OTP_SAME  8u               // two OTP reads gave the same bytes
#define PF_ALL       15u

typedef struct {                      // one BUSY candidate, watched for 300 ms after RST goes high; times in us
  uint32_t first_low;                 // PROBE_NONE = was never low
  uint32_t last_low;
  uint32_t edges;
} probe_busy_t;

typedef struct {
  uint32_t magic, version, state, flags;
  uint32_t part, msize;               // DEVINFO PART and MSIZE (flash KiB in bits 0..15, RAM KiB from bit 16)
  uint32_t heartbeat;                 // counts up for ever once finished: the core is alive
  probe_busy_t pa7, pa8;
  uint8_t id3[4];                     // command 70, three bytes in one CS pulse (4th unused)
  uint8_t id2[4];                     // command 70, two bytes with a CS pulse each (3rd, 4th unused)
  uint8_t otp[2][52];                 // two reads: [0] dummy byte, [1..48] OTP, rest unused
} probe_result_t;

void probe_run(volatile probe_result_t *r);
#endif
