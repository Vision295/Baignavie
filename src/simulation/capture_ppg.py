"""!claude : capture the raw PPG streamed by src/real/testing/ppg_raw/ppg_raw.ino.

Saves a CSV with the same columns as the simulator (t_s, rouge, ir) and plots:
  1. raw red / IR (check: no saturation at 262143, DC ~ 50k-200k with a finger)
  2. band-pass 0.5-4 Hz (the pulse should look like a regular heartbeat)
  3. time between samples (check the real sample rate, holes = lost samples)

Run (PLOT_AC 0 in the sketch, Serial Monitor closed):
  uv run --with pyserial --with numpy --with scipy --with matplotlib \
      python src/simulation/capture_ppg.py --port /dev/ttyACM0 --seconds 30
"""

import argparse
import csv
import time

import matplotlib.pyplot as plt
import numpy as np
import serial
from scipy.signal import butter, sosfiltfilt

parser = argparse.ArgumentParser()
parser.add_argument("--port", default="/dev/ttyACM0")
parser.add_argument("--seconds", type=float, default=30)
parser.add_argument("--out", default="src/simulation/sorties/ppg_reel.csv")
args = parser.parse_args()

t, red, ir = [], [], []
with serial.Serial(args.port, 115200, timeout=1) as ser:
    ser.reset_input_buffer()
    start = time.time()
    while time.time() - start < args.seconds:
        line = ser.readline().decode(errors="ignore").strip()
        try:
            fields = dict(f.split(":") for f in line.split(","))
            red.append(float(fields["red"]))
            ir.append(float(fields["ir"]))
            t.append(time.time() - start)
        except (ValueError, KeyError):
            continue

t, red, ir = np.array(t), np.array(red), np.array(ir)
fs = len(t) / (t[-1] - t[0])
print(f"{len(t)} samples, measured rate = {fs:.1f} samples/s (expected 25 with sampleAvg=4)")
print(f"red: min {red.min():.0f} max {red.max():.0f} | ir: min {ir.min():.0f} max {ir.max():.0f}")
if max(red.max(), ir.max()) >= 262143:
    print("WARNING: saturation (262143) -> lower the LED current or raise the ADC range")

# The PC timestamps jitter (USB packets), so the time axis uses the sample index / rate
ts = np.arange(len(t)) / fs
with open(args.out, "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["t_s", "rouge", "ir"])
    w.writerows(zip(np.round(ts, 3), red.astype(int), ir.astype(int)))
print(f"saved {args.out}")

sos = butter(2, [0.5, 4.0], btype="band", fs=fs, output="sos")
fig, ax = plt.subplots(3, 1, figsize=(12, 8))
ax[0].plot(ts, red, "r", label="red")
ax[0].plot(ts, ir, "k", label="IR")
ax[0].set_title("raw ADC")
ax[0].legend()
ax[1].plot(ts, -sosfiltfilt(sos, red), "r", label="red")
ax[1].plot(ts, -sosfiltfilt(sos, ir), "k", label="IR")
ax[1].set_title("band-pass 0.5-4 Hz (inverted: up = pulse)")
ax[1].legend()
ax[2].plot(t[1:], np.diff(t) * 1000, ".")
ax[2].set_title("time between received lines (ms, PC side)")
ax[2].set_xlabel("s")
plt.tight_layout()
plt.show()
