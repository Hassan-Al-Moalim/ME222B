# %% [markdown]
# # ME 222 · Smart car: train a 1D CNN on IMU windows (TensorFlow)
#
# Input: one or more `data.csv` files downloaded from the car logger
# (http://192.168.4.1/data.csv). Each row is one labelled 1-second window:
# `id, session, label, ax_0, ay_0, az_0, gx_0, gy_0, gz_0, ..., gz_99`
# (acceleration in g, rotation rate in deg/s, 100 samples at 100 Hz).
#
# Steps: load → split by session → baseline → normalize → augment →
# CNN → train → evaluate → convert to TensorFlow Lite (FP32 and INT8) → `car_model.h`.
#
# Run as a script:  `python train_car_cnn.py --data "data/*.csv" --test-session s3`
# or open `train_car_cnn.ipynb` in Google Colab and run the cells in order.

# %%
import argparse
import datetime
import glob
import os
import sys

import numpy as np
import tensorflow as tf
from sklearn.metrics import classification_report, confusion_matrix
from sklearn.model_selection import train_test_split
from sklearn.tree import DecisionTreeClassifier

CLASSES = ["brake", "accel", "turn", "bump", "normal"]   # same order as the logger
WINDOW, CHANNELS = 100, 6                                # 1 s at 100 Hz; ax ay az gx gy gz
SEED = 42

ap = argparse.ArgumentParser()
ap.add_argument("--data", default="data/*.csv", help="glob for the downloaded logger files")
ap.add_argument("--test-session", default=None, help="session kept for testing (default: the last one)")
ap.add_argument("--epochs", type=int, default=80)
ap.add_argument("--out", default="model_out")
ap.add_argument("--copy-to", default="../arduino/car_classifier",
                help="also copy car_model.h into this sketch folder if it exists")
args, _ = ap.parse_known_args()          # parse_known_args lets the same code run in a notebook

np.random.seed(SEED)
tf.random.set_seed(SEED)
os.makedirs(args.out, exist_ok=True)
print("TensorFlow", tf.__version__)


# %% [markdown]
# ## 1 · Load the logger files
# `DEL,<id>,<label>` lines come from the **Undo** button: those windows are removed.

# %%
def load_logger_csv(path):
    rows, deleted = [], set()
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("id,"):
                continue
            parts = line.split(",")
            if parts[0] == "DEL":
                deleted.add(int(parts[1]))
                continue
            values = np.array(parts[3:], dtype=np.float32)
            if values.size != WINDOW * CHANNELS or parts[2] not in CLASSES:
                print(f"  skipped a malformed row in {os.path.basename(path)} (id {parts[0]})")
                continue
            rows.append((int(parts[0]), parts[1], parts[2], values.reshape(WINDOW, CHANNELS)))
    rows = [r for r in rows if r[0] not in deleted]
    return rows


files = sorted(glob.glob(args.data))
if not files:
    sys.exit(f"No files match {args.data}. Download data.csv from the car first.")
records = []
for path in files:
    recs = load_logger_csv(path)
    print(f"{os.path.basename(path)}: {len(recs)} windows")
    records += recs

X = np.stack([r[3] for r in records])                      # (N, 100, 6)
y = np.array([CLASSES.index(r[2]) for r in records])
session = np.array([r[1] for r in records])

print("\nWindows per session and class")
print("session".ljust(14) + "".join(c.rjust(9) for c in CLASSES))
for s in sorted(set(session)):
    m = session == s
    print(s.ljust(14) + "".join(str(int(np.sum(y[m] == k))).rjust(9) for k in range(len(CLASSES))))


# %% [markdown]
# ## 2 · Split by session, never by random window
# One whole session (a different run, driver or day) is the test set.
# Validation: 20 % of the remaining windows (triggered windows do not overlap).

# %%
sessions = sorted(set(session))
test_session = args.test_session or sessions[-1]
if len(sessions) < 2:
    print("WARNING: only one session: testing on a random 25 % instead (optimistic).")
    idx_tr, idx_te = train_test_split(np.arange(len(y)), test_size=0.25, stratify=y, random_state=SEED)
    test_mask = np.isin(np.arange(len(y)), idx_te)
else:
    test_mask = session == test_session
    print(f"test session: {test_session}   train sessions: {[str(s) for s in sessions if s != test_session]}")

X_rest, y_rest = X[~test_mask], y[~test_mask]
X_test, y_test = X[test_mask], y[test_mask]
X_train, X_val, y_train, y_val = train_test_split(X_rest, y_rest, test_size=0.2, stratify=y_rest, random_state=SEED)
print(f"train {len(y_train)}  ·  validation {len(y_val)}  ·  test {len(y_test)}")


# %% [markdown]
# ## 3 · Baseline: a decision tree on simple statistics
# The CNN has to beat this. Features: mean, std, min, max of each axis (24 numbers).

# %%
def stats_features(Z):
    return np.concatenate([Z.mean(1), Z.std(1), Z.min(1), Z.max(1)], axis=1)

tree = DecisionTreeClassifier(max_depth=6, random_state=SEED).fit(stats_features(X_rest), y_rest)
base_pred = tree.predict(stats_features(X_test))
base_acc = float(np.mean(base_pred == y_test))
print(f"baseline accuracy on the test session: {base_acc:.1%}")


# %% [markdown]
# ## 4 · Normalize with training statistics only
# The same `mean` and `std` go into `car_model.h` and are applied on the ESP32.

# %%
mean = X_train.reshape(-1, CHANNELS).mean(0)
std = X_train.reshape(-1, CHANNELS).std(0) + 1e-6

def normalize(Z):
    # (N, 100, 6) -> (N, 100, 1, 6): Conv1D written as Conv2D with a (5 x 1) kernel
    return ((Z - mean) / std).astype(np.float32)[:, :, None, :]

print("mean:", np.round(mean, 3))
print("std :", np.round(std, 3))


# %% [markdown]
# ## 5 · Augmentation with physics
# Each copy of a training window gets a small time shift, a small amplitude change and
# a small **mounting rotation** (±5° yaw, ±3° pitch) applied to both the accelerometer
# and the gyroscope vectors: the model learns to tolerate an imperfect mount.

# %%
def rotation(yaw_deg, pitch_deg):
    a, b = np.radians(yaw_deg), np.radians(pitch_deg)
    Rz = np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]])
    Ry = np.array([[np.cos(b), 0, np.sin(b)], [0, 1, 0], [-np.sin(b), 0, np.cos(b)]])
    return (Rz @ Ry).astype(np.float32)

def augment(Z, labels, copies=3, rng=np.random.default_rng(SEED)):
    out_x, out_y = [Z], [labels]
    for _ in range(copies):
        batch = []
        for w in Z:
            R = rotation(rng.uniform(-5, 5), rng.uniform(-3, 3))
            v = np.concatenate([w[:, :3] @ R.T, w[:, 3:] @ R.T], axis=1)       # rotate accel and gyro
            v = np.roll(v, rng.integers(-5, 6), axis=0) * rng.uniform(0.9, 1.1)
            batch.append(v)
        out_x.append(np.stack(batch).astype(np.float32))
        out_y.append(labels)
    return np.concatenate(out_x), np.concatenate(out_y)

X_aug, y_aug = augment(X_train, y_train)
print("training windows after augmentation:", len(y_aug))


# %% [markdown]
# ## 6 · The CNN: 989 parameters
# Conv(8 filters, k=5) → MaxPool(2) → Conv(16 filters, k=5) → GlobalAveragePool → Dense(5, softmax).

# %%
def build_model():
    L = tf.keras.layers
    inp = tf.keras.Input(shape=(WINDOW, 1, CHANNELS))
    x = L.Conv2D(8, (5, 1), activation="relu")(inp)
    x = L.MaxPooling2D((2, 1))(x)
    x = L.Conv2D(16, (5, 1), activation="relu")(x)
    x = L.GlobalAveragePooling2D()(x)
    x = L.Dropout(0.2)(x)
    out = L.Dense(len(CLASSES), activation="softmax")(x)
    return tf.keras.Model(inp, out)

model = build_model()
model.summary()


# %% [markdown]
# ## 7 · Train

# %%
counts = np.bincount(y_aug, minlength=len(CLASSES)).astype(float)
class_weight = {k: float(counts.sum() / (len(CLASSES) * max(c, 1))) for k, c in enumerate(counts)}

model.compile(optimizer=tf.keras.optimizers.Adam(3e-3),
              loss="sparse_categorical_crossentropy", metrics=["accuracy"])
history = model.fit(normalize(X_aug), y_aug,
                    validation_data=(normalize(X_val), y_val),
                    epochs=args.epochs, batch_size=32, class_weight=class_weight, verbose=2,
                    callbacks=[tf.keras.callbacks.EarlyStopping(monitor="val_accuracy", patience=15,
                                                                restore_best_weights=True)])

try:
    import matplotlib
    if "ipykernel" not in sys.modules:
        matplotlib.use("Agg")                  # script: save to file; notebook: also show inline
    import matplotlib.pyplot as plt
    fig, ax = plt.subplots(1, 2, figsize=(10, 3.5))
    for key, a_ in [("loss", ax[0]), ("accuracy", ax[1])]:
        a_.plot(history.history[key], label="train")
        a_.plot(history.history["val_" + key], label="validation")
        a_.set_title(key); a_.set_xlabel("epoch"); a_.legend()
    fig.tight_layout(); fig.savefig(os.path.join(args.out, "training_curves.png"), dpi=120)
    print("saved training_curves.png")
    plt.show()
except ImportError:
    pass


# %% [markdown]
# ## 8 · Evaluate on the unseen session

# %%
cnn_pred = np.argmax(model.predict(normalize(X_test), verbose=0), axis=1)
cnn_acc = float(np.mean(cnn_pred == y_test))
labels_present = sorted(set(y_test) | set(cnn_pred))
print(f"CNN accuracy on the test session: {cnn_acc:.1%}   (baseline {base_acc:.1%})\n")
print(classification_report(y_test, cnn_pred, labels=labels_present,
                            target_names=[CLASSES[k] for k in labels_present], zero_division=0))
cm = confusion_matrix(y_test, cnn_pred, labels=range(len(CLASSES)))
print("confusion matrix (rows = actual, columns = predicted)")
print("".ljust(9) + "".join(c[:6].rjust(8) for c in CLASSES))
for i, c in enumerate(CLASSES):
    print(c.ljust(9) + "".join(str(v).rjust(8) for v in cm[i]))


# %% [markdown]
# ## 9 · Convert to TensorFlow Lite: FP32 and INT8
# INT8 uses real training windows to calibrate the ranges; input and output stay float,
# so the ESP32 code is the same for both models.

# %%
def tflite_predict(model_bytes, Z):
    it = tf.lite.Interpreter(model_content=model_bytes)
    it.allocate_tensors()
    i_d, o_d = it.get_input_details()[0], it.get_output_details()[0]
    preds = []
    for z in Z:
        it.set_tensor(i_d["index"], z[None])
        it.invoke()
        preds.append(int(np.argmax(it.get_tensor(o_d["index"])[0])))
    return np.array(preds)

fp32 = tf.lite.TFLiteConverter.from_keras_model(model).convert()

conv = tf.lite.TFLiteConverter.from_keras_model(model)
conv.optimizations = [tf.lite.Optimize.DEFAULT]
calib = normalize(X_train)
conv.representative_dataset = lambda: ([calib[i:i + 1]] for i in range(min(200, len(calib))))
int8 = conv.convert()

acc32 = float(np.mean(tflite_predict(fp32, normalize(X_test)) == y_test))
acc8 = float(np.mean(tflite_predict(int8, normalize(X_test)) == y_test))
print(f"TFLite FP32: {acc32:.1%}  ({len(fp32):,} bytes)")
print(f"TFLite INT8: {acc8:.1%}  ({len(int8):,} bytes)")


# %% [markdown]
# ## 10 · Write `car_model.h` for the ESP32
# A C array of the INT8 model plus the labels and the normalization constants.

# %%
def write_header(path, model_bytes, note):
    hexes = [f"0x{b:02x}" for b in model_bytes]
    lines = [f"// {os.path.basename(path)} - generated by train_car_cnn.py on {datetime.datetime.now():%Y-%m-%d %H:%M}",
             f"// {note}; test session accuracy {acc8:.1%}",
             "#pragma once",
             f"const int kModelWindow = {WINDOW};",
             f"const int kModelChannels = {CHANNELS};",
             f"const int kNumClasses = {len(CLASSES)};",
             "const char* const kLabels[kNumClasses] = {" + ", ".join(f'"{c}"' for c in CLASSES) + "};",
             "const float kMean[kModelChannels] = {" + ", ".join(f"{v:.6f}f" for v in mean) + "};",
             "const float kStd[kModelChannels] = {" + ", ".join(f"{v:.6f}f" for v in std) + "};",
             f"const unsigned int g_model_len = {len(model_bytes)};",
             "alignas(16) const unsigned char g_model[] = {"]
    lines += ["  " + ", ".join(hexes[i:i + 16]) + "," for i in range(0, len(hexes), 16)]
    lines.append("};")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")

open(os.path.join(args.out, "car_model_fp32.tflite"), "wb").write(fp32)
open(os.path.join(args.out, "car_model_int8.tflite"), "wb").write(int8)
write_header(os.path.join(args.out, "car_model.h"), int8, "INT8 weights, float input/output")
if args.copy_to and os.path.isdir(args.copy_to):
    import shutil
    shutil.copy(os.path.join(args.out, "car_model.h"), os.path.join(args.copy_to, "car_model.h"))
    print("copied car_model.h to", os.path.abspath(args.copy_to))
model.save(os.path.join(args.out, "car_model.keras"))

print("\n=============== summary ===============")
print(f"test session        : {test_session if len(sessions) > 1 else 'random 25 %'}")
print(f"baseline (tree)     : {base_acc:.1%}")
print(f"CNN (Keras)         : {cnn_acc:.1%}")
print(f"TFLite FP32 / INT8  : {acc32:.1%} / {acc8:.1%}")
print(f"model size          : {len(fp32):,} B FP32  ·  {len(int8):,} B INT8")
print(f"parameters          : {model.count_params():,}")
print(f"files written to    : {os.path.abspath(args.out)}")
