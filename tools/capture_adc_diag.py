#!/usr/bin/env python3
"""Capture + analyse the radio-free ADC diagnostic (env:ttgo-lora32-v21-adcdiag).

Each cycle the firmware prints four strategies:
  A_base    - production timing (16 reads, 5 ms spacing)
  B_slow    - 50 ms inter-sample spacing
  C_discard - discard a stale sample-and-hold read before each real read
  D_settle  - 250 ms initial settle + 3 dummy reads, then 16 reads

If the 0,0,high,high pattern survives here (radio NEVER initialised), RF is ruled
out. If B/C/D clean it up, it's a settling / S&H artifact. If nothing helps and
zeros stay ~40%, it points at wiring / the sensor module.
"""
import serial, time, re, statistics, sys

PORT = '/dev/cu.usbserial-59680286311'
DURATION_S = 45

s = serial.Serial(PORT, 115200, timeout=1)
s.dtr = False
time.sleep(0.1)
s.dtr = True
time.sleep(4)  # let the board reset + boot

burst_re = re.compile(r'\[diag_(\w+)\]\s+(.*)')
fast_re = re.compile(r'\[fast\]\s+(.*)')
strategies = {}  # tag -> list of bursts (each a list of ints)
examples = {}
fast_rows = []   # list of dict(stat -> int)

end = time.time() + DURATION_S
while time.time() < end:
    data = s.read(8192)
    if not data:
        continue
    for line in data.decode('utf-8', errors='replace').splitlines():
        line = line.strip()
        m = burst_re.match(line)
        if m:
            tag = m.group(1)
            try:
                vals = [int(x) for x in m.group(2).split()]
            except ValueError:
                continue
            if len(vals) < 8:
                continue
            strategies.setdefault(tag, []).append(vals)
            examples.setdefault(tag, vals)
            continue
        m = fast_re.match(line)
        if m:
            row = {}
            for kv in m.group(1).split():
                if '=' in kv:
                    k, v = kv.split('=', 1)
                    try:
                        row[k] = int(v)
                    except ValueError:
                        pass
            if row:
                fast_rows.append(row)
s.close()

if not strategies:
    print('No diagnostic data captured. Is the adcdiag firmware flashed?')
    sys.exit(0)

order = ['A_base', 'B_slow', 'C_discard', 'D_settle']
tags = [t for t in order if t in strategies] + \
       [t for t in strategies if t not in order]

print(f'\n=== ADC DIAG (radio never initialised) ===')
print(f'{"strategy":<10} {"bursts":>6} {"zeros%":>7} {"meanSpread":>11} '
      f'{"meanValid":>10} {"validStd":>9}')
for tag in tags:
    bursts = strategies[tag]
    n = sum(len(b) for b in bursts)
    zeros = sum(1 for b in bursts for v in b if v == 0)
    spreads = [max(b) - min(b) for b in bursts]
    valids = [v for b in bursts for v in b if v > 500]
    valid_std = statistics.pstdev(valids) if len(valids) > 1 else 0.0
    mean_valid = statistics.mean(valids) if valids else 0.0
    print(f'{tag:<10} {len(bursts):>6} {100*zeros/n:>6.1f}% '
          f'{statistics.mean(spreads):>11.0f} {mean_valid:>10.0f} '
          f'{valid_std:>9.0f}')

print('\nExample burst per strategy:')
for tag in tags:
    print(f'  {tag:<10} {examples[tag]}')

# Fast oversample: which statistic is most stable cycle-to-cycle?
if len(fast_rows) > 1:
    print(f'\n=== FAST oversample stability ({len(fast_rows)} cycles) ===')
    if 'us' in fast_rows[0] and 'n' in fast_rows[0]:
        n = fast_rows[0]['n']
        us = statistics.mean(r['us'] for r in fast_rows if 'us' in r)
        print(f'{n} samples in ~{us:.0f} us  ->  ~{1e6*n/us:.0f} Hz sample rate')
    print(f'{"stat":<9} {"mean":>7} {"std":>7} {"cv%":>6}')
    for stat in ['min', 'p10', 'med', 'mean', 'p90', 'p99', 'max', 'plateau']:
        vals = [r[stat] for r in fast_rows if stat in r]
        if len(vals) < 2:
            continue
        mu = statistics.mean(vals)
        sd = statistics.pstdev(vals)
        cv = 100 * sd / mu if mu else 0
        print(f'{stat:<9} {mu:>7.0f} {sd:>7.0f} {cv:>6.1f}')
    print('  (lowest cv% = most stable statistic to base clarity on)')

# Verdict heuristics
def zpct(tag):
    bursts = strategies.get(tag, [])
    n = sum(len(b) for b in bursts) or 1
    return 100 * sum(1 for b in bursts for v in b if v == 0) / n

base_z = zpct('A_base')
best_tag = min(tags, key=zpct)
best_z = zpct(best_tag)

print('\nVerdict:')
print(f'  Zeros with radio OFF, baseline timing: {base_z:.0f}%')
if base_z < 5:
    print('  -> Pattern GONE without the radio: RF was the cause after all.')
elif best_z < base_z - 15:
    print(f'  -> "{best_tag}" cuts zeros to {best_z:.0f}%: a SETTLING / S&H issue,'
          ' not RF. Fixable in firmware (slower/discard reads).')
else:
    print('  -> Zeros persist across all timings with the radio off:'
          ' points at WIRING / the sensor module, not RF or timing.')
