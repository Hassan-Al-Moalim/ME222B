"""make_demo_car_data.py — SYNTHETIC car windows in the logger's CSV format.

    python make_demo_car_data.py --out demo_data            # 3 synthetic sessions as CSV files
    python make_demo_car_data.py --out demo_data --plot     # ... and a picture of one window per label
    python train_car_cnn.py --data "demo_data/*.csv"

send_test_windows.py uses window() below to test car_classifier on the ESP32 without driving.

The shapes are invented (physics-inspired cartoons), not real recordings. Use them
only to check that the training and conversion pipeline runs before you drive.
"""
import argparse
import os

import numpy as np

CLASSES = ["brake", "accel", "turn", "bump", "normal"]
T = np.arange(100) / 100.0


def bump(c, w, a):
    return a * np.exp(-((T - c) / w) ** 2)


def window(label, rng, k):
    x = np.zeros((100, 6), np.float32)
    x[:, 2] = 1.0                                   # gravity on z
    c = 0.32 + rng.uniform(-0.02, 0.04)
    s = k * rng.uniform(0.8, 1.2)
    if label == "brake":
        x[:, 0] -= bump(c + 0.05, 0.09, 0.45 * s); x[:, 4] -= bump(c + 0.05, 0.06, 40 * s)
    elif label == "accel":
        x[:, 0] += bump(c + 0.06, 0.11, 0.35 * s); x[:, 4] += bump(c + 0.03, 0.06, 30 * s)
    elif label == "turn":
        sign = rng.choice([-1, 1])
        hold = 1 / (1 + np.exp(-(T - c) / 0.03)) * 1 / (1 + np.exp((T - c - 0.5) / 0.03))
        x[:, 1] += sign * 0.35 * s * hold; x[:, 5] += sign * 190 * s * hold
    elif label == "bump":
        dt = 0.15 / rng.uniform(0.8, 1.2)           # wheelbase / speed
        x[:, 2] += bump(c, 0.02, 0.9 * s) - bump(c + 0.04, 0.02, 0.5 * s)
        x[:, 2] += bump(c + dt, 0.02, 0.7 * s) - bump(c + dt + 0.04, 0.02, 0.4 * s)
        x[:, 4] += 60 * s * (bump(c + 0.02, 0.03, 1) - bump(c + dt + 0.02, 0.03, 1))
    else:   # normal: gentle driving
        x[:, 0] += 0.06 * np.sin(2 * np.pi * rng.uniform(0.3, 1.5) * T + rng.uniform(0, 6))
        x[:, 5] += 40 * np.sin(2 * np.pi * rng.uniform(0.2, 0.8) * T + rng.uniform(0, 6))
    noise = np.array([0.03, 0.03, 0.04, 4, 4, 4], np.float32)
    return x + rng.normal(0, 1, x.shape).astype(np.float32) * noise


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="demo_data")
    ap.add_argument("--per-class", type=int, default=30)
    ap.add_argument("--plot", action="store_true", help="also save (and show) one window per label")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    rng = np.random.default_rng(3)
    header = "id,session,label," + ",".join(f"{ch}_{t}" for t in range(100) for ch in ["ax", "ay", "az", "gx", "gy", "gz"])
    for sess, k in [("s1_demo", 1.0), ("s2_demo", 0.85), ("s3_demo", 1.15)]:
        with open(os.path.join(a.out, f"car_{sess}.csv"), "w") as f:
            f.write(header + "\n")
            i = 1
            for label in CLASSES:
                for _ in range(a.per_class):
                    w = window(label, rng, k)
                    vals = ",".join(f"{v:.3f},{v2:.3f},{v3:.3f},{g1:.1f},{g2:.1f},{g3:.1f}" for v, v2, v3, g1, g2, g3 in w)
                    f.write(f"{i},{sess},{label},{vals}\n")
                    i += 1
            f.write("DEL,1,brake\n")                # one undone window, as the logger writes it
    print("synthetic data written to", a.out)
    if a.plot:
        plot_examples(os.path.join(a.out, "synthetic_windows.png"))


def plot_examples(path, seed=11):
    """One synthetic window per label: acceleration on top, rotation below, trigger at 0.3 s."""
    import matplotlib
    import matplotlib.pyplot as plt
    rng = np.random.default_rng(seed)
    fig, axs = plt.subplots(2, len(CLASSES), figsize=(3.2 * len(CLASSES), 5), sharex=True)
    for k, label in enumerate(CLASSES):
        w = window(label, rng, 1.0)
        for ch, name in enumerate(["ax", "ay", "az"]):
            axs[0, k].plot(T, w[:, ch], label=name)
        for ch, name in enumerate(["gx", "gy", "gz"]):
            axs[1, k].plot(T, w[:, ch + 3], label=name)
        for row in (0, 1):
            axs[row, k].axvline(0.3, color="#d44024", ls="--", lw=1)
        axs[0, k].set_title(label)
        axs[1, k].set_xlabel("time [s]")
    axs[0, 0].set_ylabel("acceleration [g]")
    axs[1, 0].set_ylabel("rotation [deg/s]")
    axs[0, 0].legend(fontsize=8)
    axs[1, 0].legend(fontsize=8)
    fig.suptitle("Synthetic car windows (cartoons, not recordings); red dashes = trigger")
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    print("picture saved to", path)
    if matplotlib.get_backend().lower() != "agg":
        plt.show()


if __name__ == "__main__":
    main()
