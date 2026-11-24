---
title: "Lab 8 — Smart Car: Recognizing Manoeuvres with a CNN"
---

# Lab 8 — Smart Car: Recognizing Manoeuvres with a CNN

<div class="lab-meta" markdown>
<div><span class="k">Date</span><span class="v">Wednesday 25 November</span></div>
<div><span class="k">Depends on</span><span class="v">Lab 3 (IMU)</span></div>
<div><span class="k">Milestone</span><span class="v">The car names its own manoeuvres with a CNN running on the ESP32</span></div>
</div>

**Goal:** teach the car to recognize five driving events from its own
motion: **hard brake, hard accel, sharp turn, bump** and **normal** driving.
An MPU-6050 on an ESP32 measures acceleration and rotation 100 times a
second. You record labelled examples with your phone, train a small neural
network (a 1D CNN with 989 parameters) on your laptop or in Google Colab, and
run it on the ESP32. The car then names every manoeuvre by itself.

You use three programs, always in this order:

| Stage | Where it runs | Program | What comes out |
| --- | --- | --- | --- |
| 1 · Collect | ESP32 on the car + your phone | `car_logger.ino` | `data.csv`: labelled 1 s windows |
| 2 · Train | Google Colab or your laptop | `train_car_cnn.ipynb` or `.py` | `car_model.h`: the trained model |
| 3 · Run | ESP32 on the car | `car_classifier.ino` | Events on your phone (and ThingsBoard) |

![The three stages and what moves between them](lab08/stages.png)

The recorded windows leave the car once, as a file. The trained model comes
back once, as a header file. While driving, only events leave the car.

**Download:** [`ME222_SmartCar_Kit.zip`](lab08/ME222_SmartCar_Kit.zip).
Unzip it and keep each sketch in its own folder with its `.h` files next to it.

**Bring:** the car with a charged battery, a second ESP32, an MPU-6050, a USB
power bank, two phones, and something about 2 cm high for the bump (a book or
a cable cover).

## Step 1 · Install the software

Do this before the lab; it takes about 15 minutes.

1. Arduino IDE → Boards Manager: **esp32 by Espressif Systems**. Board:
   **ESP32 Dev Module**.
2. Library Manager: **Adafruit MPU6050** (it also installs Adafruit Unified
   Sensor and BusIO), **Chirale_TensorFlowLite**, and **PubSubClient** by Nick
   O'Leary (you have it from Lab 7).
3. Training: nothing to install if you use **Google Colab**. To train on your
   laptop instead, open a terminal in `python/` and run
   `pip install -r requirements.txt`.

## Step 2 · Wire the IMU

The sensing ESP32 is a **second board** on the car. The motors keep their own
ESP32 and controller, and you drive the car with them as usual.

| MPU-6050 | ESP32 |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

Mount the IMU **flat, near the centre of the car**, with its X arrow
pointing forward (x forward, y left, z up). Power this ESP32 from the USB
power bank, separate from the motor battery.

## Step 3 · Flash the logger and check it

1. Open `arduino/car_logger/car_logger.ino` and upload. If it stops at
   *Connecting…*, hold the **BOOT** button until the upload starts.
2. Serial Monitor at **115200**: it says *Join Wi-Fi 'SmartCar-Logger' and
   open http://192.168.4.1*. If it says *MPU-6050 not found*, check the four
   wires.
3. Unplug USB, power the ESP32 from the power bank, put the car on the floor.
4. On the phone, join Wi-Fi **SmartCar-Logger** (password `me222-lab`) and
   open **http://192.168.4.1**. If the phone says the network has no
   internet, stay connected and switch mobile data off.
5. In card **2 · Check the sensor**, read the line under the bars with the car
   still:

| Reading at rest | Meaning |
| --- | --- |
| az ≈ +1.00 g, ax and ay ≈ 0 | Correct: flat, z up |
| az ≈ −1.00 g | IMU upside down: turn it over |
| ax or ay ≈ ±1 g | IMU on its side: mount it flat |

6. Push the car forward sharply by hand: the *|a_xy|* bar passes its red
   line. Spin it on the spot: the *|w_z|* bar does. Lift one side and drop
   it: the *|a_z−1|* bar does.

The ESP32 makes its own Wi-Fi network and web page. No router or internet is
needed.

## Step 4 · Record labelled data

One **session** = one driver on one day: 25 windows of each task, about 20
minutes. Record **at least three sessions** with different drivers, floors or
battery levels.

Two people: the **driver** drives the car with its own controller; the
**recorder** keeps a phone on SmartCar-Logger and taps the tasks. A phone
cannot be on two Wi-Fi networks at once, so if your motor ESP32 is controlled
over Wi-Fi, the driver needs the second phone.

You need a clear straight run of about 3 m, and the bump strip taped to the
floor.

1. Card **1 · Session**: type a name such as `s1_ali` and tap **Set**. Use
   `s1_`, `s2_`, `s3_` in order; training tests on the last one.
2. Card **3**: tap a task. It turns orange and the status says RECORDING.
3. The driver performs the task. Each time the motion passes the trigger, the
   car saves a 1-second window: the phone flashes green and the counter goes
   up.
4. Wait until the car has stopped, then repeat. At **25 / 25** recording stops
   by itself.
5. A wrong move was saved? Tap **Undo last window** straight away. Only the
   most recent window can be undone.
6. Do all four tasks, then finish with **Normal driving**: about 40 seconds of
   gentle driving (it saves a window every 1.5 s).
7. Tap **STOP recording**.

![The logger page during a session](lab08/logger_page.png){ width="560" }

| Task | How to drive it | Avoid |
| --- | --- | --- |
| Hard brake | Medium speed, straight, then stop as hard as you can | A fast start: speed up gently, below the red line |
| Hard accel | From a full stop, full throttle for about 1 s | A hard stop afterwards: let it roll |
| Sharp turn | Drive, then turn as sharply as you can; half left, half right | A fast start before the turn |
| Bump | Drive slowly and straight over the strip | Hitting the strip at an angle |
| Normal | Gentle cruising and mild steering | Any hard start, stop or turn |

The trigger reacts to any strong motion. A fast run-up before a hard brake
also passes it and would be saved as *brake*, so keep the run-up below the
red lines. Under the tasks, the page plots each saved window: check its shape
matches the task, or tap Undo.

### Download after every session

The car holds about 300 windows, so download **after every session**.

1. Card **4**: tap **Download data.csv** (laptop or phone on SmartCar-Logger).
   It is saved as `car_<session>.csv`.
2. Open it in a text editor and check it has rows. Lines starting with `DEL`
   come from Undo; training removes those windows.
3. Put the file in `python/data/` (laptop) or keep it for the Colab upload.
4. Only then tap **clear all data** on the page.

## Step 5 · Train the model

Training turns your CSV files into `car_model.h`, a 5.6 KB model for the
ESP32, in about two minutes. It trains on all sessions but one, and tests on
the last session: a driver the model has never seen.

**In Google Colab**

1. [colab.research.google.com](https://colab.research.google.com) → File →
   Upload notebook → `python/train_car_cnn.ipynb`.
2. Run the first code cell and select all your `car_s….csv` files.
3. Runtime → **Run all**. A CPU runtime is enough.
4. When it finishes, open the folder icon on the left → `model_out` →
   right-click `car_model.h` → Download.
5. Copy `car_model.h` into `arduino/car_classifier/`, replacing the demo file.

**Or on your laptop**

```text
cd python
python train_car_cnn.py --data "data/*.csv" --test-session s3_ali
```

It writes everything to `python/model_out/` and copies `car_model.h` into
`arduino/car_classifier/` by itself.

**Read the results before you use the model:**

| Printout | What to look for |
| --- | --- |
| Windows per session and class | About 25 in every cell; a thin cell means a weak class |
| Baseline (decision tree) | The score to beat |
| CNN accuracy on the test session | The honest number: a driver the model never saw |
| Confusion matrix | Which tasks get mixed up; record more of those |
| TFLite FP32 / INT8 | INT8 within 1–2 points of FP32 |

No car data yet? `python make_demo_car_data.py --out demo_data --plot` makes
synthetic sessions, and
`python train_car_cnn.py --data "demo_data/*.csv" --out demo_out` runs the
whole training on them.

## Step 6 · Run the model on the car

1. Check that **your** `car_model.h` is in `arduino/car_classifier/`. Its first
   line names the training run. The one in the kit is a demo trained on
   synthetic data and will not recognize your car.
2. Open `arduino/car_classifier/car_classifier.ino` and upload.
3. Serial Monitor: *model 5616 bytes, arena used … bytes*, then *Join Wi-Fi
   'SmartCar-Edge'*.
4. Power bank on, car on the floor. The phone joins **SmartCar-Edge**
   (password `me222-lab`) and opens **http://192.168.4.1**.
5. Drive. The page shows the last event, a counter for each task and the CNN
   output for the last window. Normal driving and windows below 60 %
   confidence (*unsure*) are listed but not counted.

![The live page on the phone](lab08/live_page.png){ width="420" }

**Test it:** tap **Reset counts**, do one task 10 times, and write down what
the counters show. Do all four tasks, then a minute of normal driving.

<div class="worksheet" data-worksheet="lab08-test" markdown>

| Task | Done | Counted correctly | Counted as another task | Missed |
| --- | --- | --- | --- | --- |
| Hard brake | 10 | | | |
| Hard accel | 10 | | | |
| Sharp turn | 10 | | | |
| Bump | 10 | | | |
| Normal, 1 min | — | | false counts: | — |

</div>

The Serial Monitor also prints one line per window:
`E,<window>,<event>,<confidence>,<CNN time µs>,<peak g>`.

### Send the events to ThingsBoard (optional)

The car can also send every event to the lab's ThingsBoard on the Raspberry
Pi, as in Labs 6 and 7. The phone page keeps working at the same time.

1. In ThingsBoard, create a **new device** for this ESP32 (for example
   `car-cnn`) and copy its access token. Do not reuse the token of your motor
   ESP32.
2. At the top of `car_classifier.ino`: set `USE_THINGSBOARD = true`, and fill
   in the Wi-Fi password, the Raspberry Pi IP (both given in the lab) and the
   token.
3. Upload. The Serial Monitor shows `ThingsBoard connected`, and the bottom of
   the phone page says *connected · events sent …*.
4. On your dashboard, add cards for these keys:

| Key | Shows |
| --- | --- |
| `event` | brake, accel, turn or bump |
| `confidence` | How sure the CNN was, 0 to 1 |
| `peak_g` | Strongest acceleration in the window, g |
| `brake_count`, `accel_count`, `turn_count`, `bump_count` | Events counted since Reset |

Normal driving and *unsure* windows are not sent.

## Test without driving (optional)

Synthetic windows made on the laptop check the whole chain (ESP32, model,
Wi-Fi, phone page) before you have real recordings.

1. Upload `car_classifier` (with the demo `car_model.h`, or yours).
2. Join the laptop to **SmartCar-Edge**. To watch, open http://192.168.4.1 on
   a phone on the same network.
3. In `python/` run `python send_test_windows.py --per-class 5`.

Each window is classified on the ESP32 and shown on the phone marked
**TEST**. At the end the laptop prints the score and the CNN time. With the
demo model nearly every window should be right. A model trained on your own
recordings will score lower on these cartoon windows; that is expected and
says nothing about the real car.

![A test window on the phone page](lab08/test_page.png){ width="560" }

## Deliverable

**Deliverable:** the training summary (baseline, CNN accuracy on the test
session, confusion matrix) and the completed test table.

## Troubleshooting

??? failure "Upload stops at *Connecting…*"
    Hold the BOOT button on the ESP32 until the upload starts.

??? failure "*MPU-6050 not found*"
    Check VCC on 3V3, GND, SDA on GPIO 21 and SCL on GPIO 22.

??? failure "The phone does not open http://192.168.4.1"
    The phone must be on SmartCar-Logger (or SmartCar-Edge). If it warns that
    the network has no internet, choose to stay connected and switch mobile
    data off.

??? failure "A task never counts up"
    The manoeuvre does not pass the trigger. Watch card 2: drive it harder
    until its bar passes the red line.

??? failure "*Storage full*"
    Download data.csv, check it, then clear all data.

??? failure "`ThingsBoard connect failed`"
    `rc=5` means a wrong token. `rc=-2` means the ESP32 cannot reach the Pi:
    check the Pi IP. *No Wi-Fi* on the phone page: check the Wi-Fi password.

??? failure "car_classifier does not fit, or you added code"
    Tools → Partition Scheme → **Huge APP**.

??? failure "The car counts the wrong task"
    Look at the confusion matrix from training. Record more windows of the
    tasks that get mixed up, with more drivers and floors, and train again.

??? failure "Changed a setting in `car_imu.h`?"
    The sampling rate, window and trigger must match in both sketches and in
    `train_car_cnn.py`. Change it everywhere and record new data.

## Code

??? example "car_logger.ino"
    ```cpp
    --8<-- "docs/labs/lab08/kit/arduino/car_logger/car_logger.ino"
    ```

??? example "car_imu.h (the same file in both sketch folders)"
    ```cpp
    --8<-- "docs/labs/lab08/kit/arduino/car_logger/car_imu.h"
    ```

??? example "car_classifier.ino"
    ```cpp
    --8<-- "docs/labs/lab08/kit/arduino/car_classifier/car_classifier.ino"
    ```

??? example "train_car_cnn.py"
    ```python
    --8<-- "docs/labs/lab08/kit/python/train_car_cnn.py"
    ```
