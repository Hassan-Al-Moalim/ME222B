"""send_test_windows.py  Test the CNN on the car without driving: synthetic windows made in Python.

    1. Upload car_classifier to the sensing ESP32 (with the demo car_model.h, or yours).
    2. Join the laptop to Wi-Fi "SmartCar-Edge" (password me222-lab).
       Open http://192.168.4.1 on a phone on the same network to watch.
    3. python send_test_windows.py --per-class 5

Each window is made by make_demo_car_data.window() on the laptop, sent to http://192.168.4.1/test,
classified ON the ESP32, and shown on the phone page marked TEST, with its plot. The script prints
true vs predicted label and a confusion table at the end. --save keeps the windows that were sent,
in the logger's file format, so they can be re-sent, plotted or used for training tests.

The synthetic shapes are cartoons. With the demo model (trained on the same cartoons) nearly every
window should be right: that checks the board, the model and the network. A model trained on your
real recordings will score lower on cartoons; that is expected and says nothing about the real car.
Test windows are not counted on the page and are never sent to ThingsBoard.
"""
import argparse
import json
import time
import urllib.error
import urllib.request

import numpy as np

from make_demo_car_data import CLASSES, window

HEADER = "id,session,label," + ",".join(f"{ch}_{t}" for t in range(100) for ch in ["ax", "ay", "az", "gx", "gy", "gz"])


def as_text(w):
    """100 x 6 window -> 600 comma-separated numbers, the same rounding as the logger's file."""
    return ",".join(f"{v:.3f}" if c < 3 else f"{v:.1f}" for row in w for c, v in enumerate(row))


def send(host, label, w, timeout=5.0):
    req = urllib.request.Request(f"http://{host}/test", data=(label + "," + as_text(w)).encode(),
                                 headers={"Content-Type": "text/plain"}, method="POST")
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.loads(r.read())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="192.168.4.1", help="the ESP32 running car_classifier")
    ap.add_argument("--per-class", type=int, default=5, help="windows per label")
    ap.add_argument("--labels", default=",".join(CLASSES), help="comma-separated subset, e.g. brake,turn")
    ap.add_argument("--delay", type=float, default=1.0, help="seconds between windows, so the phone can show each")
    ap.add_argument("--strength", type=float, default=1.0, help="scale of the synthetic manoeuvres (0.8 to 1.2)")
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--save", default="", help="also save the sent windows to this CSV file")
    a = ap.parse_args()

    labels = [l.strip() for l in a.labels.split(",") if l.strip()]
    unknown = [l for l in labels if l not in CLASSES]
    if unknown:
        raise SystemExit(f"unknown labels {unknown}; use {CLASSES}")
    rng = np.random.default_rng(a.seed)
    order = [l for l in labels for _ in range(a.per_class)]
    rng.shuffle(order)

    names = CLASSES + ["unsure"]
    table = {t: {p: 0 for p in names} for t in labels}
    rows, times = [], []
    print(f"sending {len(order)} synthetic windows to http://{a.host}/test")
    for i, label in enumerate(order, 1):
        w = window(label, rng, a.strength)
        try:
            r = send(a.host, label, w)
        except (urllib.error.URLError, OSError) as e:
            raise SystemExit(f"\nno answer from {a.host}: {e}\nIs the laptop on Wi-Fi SmartCar-Edge, "
                             "and is car_classifier running on the ESP32?")
        pred = r["label"]
        table[label][pred if pred in names else "unsure"] += 1
        times.append(r["us"])
        mark = "ok " if pred == label else "-- "
        print(f"{i:3d}  {mark} true {label:<7} -> {pred:<7} {r['conf']:.0%}   CNN {r['us'] / 1000:.1f} ms")
        rows.append(f"{i},sim,{label},{as_text(w)}")
        time.sleep(a.delay)

    correct = sum(table[t][t] for t in labels)
    print(f"\n{correct} of {len(order)} correct ({correct / len(order):.0%}), "
          f"CNN time on the ESP32: median {np.median(times) / 1000:.1f} ms\n")
    print("true \\ predicted " + "".join(f"{p:>8}" for p in names))
    for t in labels:
        print(f"{t:<17}" + "".join(f"{table[t][p]:>8}" for p in names))
    if a.save:
        with open(a.save, "w") as f:
            f.write(HEADER + "\n" + "\n".join(rows) + "\n")
        print(f"\nsaved the {len(rows)} windows to {a.save}")


if __name__ == "__main__":
    main()
