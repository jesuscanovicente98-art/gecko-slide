#!/usr/bin/env python3
"""Shows what the panel probe found:  python3 decode.py result.bin"""
import struct, sys

FMT = '<7I3I3I4s4s52s52s'
d = open(sys.argv[1], 'rb').read()
if len(d) < struct.calcsize(FMT): sys.exit('file too short')
(magic, ver, state, flags, part, msize, _beat, a0, a1, a2, b0, b1, b2, id3, id2, o1, o2) = struct.unpack_from(FMT, d)
if magic != 0x36363250 or ver != 1: sys.exit('no probe result here (magic 0x%08x): the program did not run' % magic)
if state != 2: print('WARNING: the probe had not finished (state %d)' % state)
print('PART 0x%08x | flash %d KiB | RAM %d KiB' % (part, msize & 0xFFFF, msize >> 16 & 0x7FF))
def busy(name, first, last, edges):
    if first == 0xFFFFFFFF: s = 'never low'
    else: s = 'low from %.1f to %.1f ms, %d edges' % (first / 1e3, last / 1e3, edges)
    ok = first != 0xFFFFFFFF and edges >= 1 and 20e3 < last < 150e3
    print('%s after reset: %s%s' % (name, s, '  <- looks like BUSY' if ok else ''))
busy('PA7', a0, a1, a2); busy('PA8', b0, b1, b2)
print('chip ID: %s | byte by byte: %s   (expected 83 02 01 | 83 02)' % (id3[:3].hex(' '), id2[:2].hex(' ')))
for i in range(0, 48, 16): print('OTP %02d: %s' % (i, o1[1 + i:17 + i].hex(' ')))
if o1[1:49] != o2[1:49]:
    print('second OTP read DIFFERS:')
    for i in range(0, 48, 16): print('OTP %02d: %s' % (i, o2[1 + i:17 + i].hex(' ')))
for bit, t in ((1, 'chip ID'), (2, 'OTP marker A5'), (4, 'resolution 152 x 296'), (8, 'two equal OTP reads')):
    print('%-22s %s' % (t, 'ok' if flags & bit else 'WRONG'))
print('RESULT:', 'this is the expected panel' if flags == 15 and state == 2 else 'do NOT switch the high voltage on')
