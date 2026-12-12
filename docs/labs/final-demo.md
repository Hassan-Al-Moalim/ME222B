---
title: Final Demonstration
---

# Final Demonstration

<div class="lab-meta" markdown>
<div><span class="k">When</span><span class="v">By Sunday 13 December · <a href="../../booking/">book a slot</a></span></div>
<div><span class="k">Covers</span><span class="v">Labs 1 to 8</span></div>
<div><span class="k">Score</span><span class="v">100 points + up to 15 bonus points</span></div>
</div>

**Goal:** show that your car does what you built in the labs. There is no
single big mission. You get **five tasks**, each scored on its own with a
checklist, plus **optional bonus tasks** worth up to 15 extra points.

**How you solve each task is up to you.** Use any sensor your car has (the
RPLiDAR or the TF-Luna), any code from the labs, or your own.
We check what your car does, then ask you how it does it.

| Task | What the car shows | Points |
| --- | --- | --- |
| 1 · Connect to the cloud | Connects to Wi-Fi and ThingsBoard, shows a value, reacts to a button | 20 |
| 2 · Drive straight | Drives from checkpoint 1 to 5 on its own and stays near the centre line | 20 |
| 3 · Drive a given distance | Stops at a distance chosen on the day | 20 |
| 4 · Avoid obstacles | Gets past boxes without touching them, stops when the road is blocked | 20 |
| 5 · IMU + CNN | Recognizes hard braking and hard acceleration | 20 |
| Bonus | Sharp turn recognition, the side road, the curved road | up to +15 |

## The arena

All tasks run on the printed arena. The main street is about 1 m wide, with
a ruler along its left edge in centimetres. Checkpoint **1** is the start.
Side roads lead to checkpoints **2** and **3**, a curved road to **4**, and
the main street ends at **5**.

![The ME 222 arena](final/arena.png){ width="520" }

| Place | Ruler mark |
| --- | --- |
| Checkpoint 1 (start) | about 15 cm |
| Side roads to 2 and 3 | 135 to 215 cm |
| Curved road to 4 opens on the right | up to about 410 cm |
| Checkpoint 5 | about 470 cm |

## Rules

- **Hands off.** Once the car starts, nobody touches it or its controller
  (Task 5 is the exception: you drive it).
- **Start from a button or a command:** the BOOT button, the Serial Monitor
  or ThingsBoard. No uploading new code while the car is driving.
- **Stay on the road.** A wheel on the edge line is fine.
- **Explain it.** For each task, one team member explains in a minute how
  the car does it. Everyone in the team should be able to answer.
- **Be ready when your turn starts:** car charged, code uploaded and your
  ThingsBoard dashboard open.

## How we grade

There is no all-or-nothing grading. Each check has a maximum, and we give
anywhere from 0 up to that maximum, depending on how well the car does it and
the effort your team put in. For the distance and count checks, the table
shows a guide to what earns what, and we can adjust it for effort. Whenever
we give less than the maximum, we write down why.

- **Task 1** checks can be shown during any task, in any order.
- **Total:** Tasks 1–5 out of 100, plus up to 15 bonus points. Bonus never
  takes points away.

The evaluators fill in the [evaluation form](../../staff/final-demo/){ target="_blank" rel="noopener" }
during your slot. Open it to see exactly what we tick and how many points each
check is worth.

## Task 1 · Connect to the cloud (20 points)

The car is connected to the cloud (**ThingsBoard**), as in Labs 6 to 8. We
tick each one as soon as we see it, during any task.

| What we check | Guide | Points |
| --- | --- | --: |
| 1a: The car connects to Wi-Fi (shown on the Serial Monitor). | Our judgement | 5 |
| 1b: The car appears as **Active** on ThingsBoard. | Our judgement | 5 |
| 1c: One value from the car shows on the dashboard. | Our judgement | 5 |
| 1d: One dashboard button makes the car react, for example a button that stops the car. | Our judgement | 5 |

## Task 2 · Drive straight (20 points)

Place the car at checkpoint 1, on the dashed centre line and pointing along
it. Start the car. Without being touched or steered, it drives to
checkpoint 5 and stops on its own.

| What we check | Guide | Points |
| --- | --- | --: |
| Encoder counts change live while the wheels turn (Serial Monitor or dashboard). | Our judgement | 4 |
| The car reaches checkpoint 5 and stops by itself before the road ends. | Our judgement | 4 |
| Drift from the centre line to the middle of the car at the 450 cm mark | ≤ 10 cm → 12, ≤ 20 cm → 8, ≤ 35 cm → 4, more or not measured → 0 | 12 |

## Task 3 · Drive a given distance (20 points)

Place the front of the car on the **0** line. We choose a distance from
**150 to 400 cm**. The car drives that distance and stops.

| What we check | Guide | Points |
| --- | --- | --: |
| You enter the distance without uploading new code: Serial Monitor, buttons or ThingsBoard. | Our judgement | 4 |
| Error between the target and the front of the car | ≤ 5 cm → 16, ≤ 10 cm → 12, ≤ 20 cm → 8, ≤ 40 cm → 4, more or not measured → 0 | 16 |

## Task 4 · Avoid obstacles (20 points)

The car starts at checkpoint 1 and drives toward checkpoint 5. We place
boxes between the **250 and 400 cm** marks. Obstacles are static and each
car runs on its own. Any sensor is fine.

| What we check | Guide | Points |
| --- | --- | --: |
| Run 1: a box blocks one half of the road. The car goes around it without touching it. | Our judgement | 7 |
| Run 2: a box blocks the other half. The car goes around it without touching it. | Our judgement | 7 |
| Runs 1 and 2: the car stays on the road and reaches the 450 cm mark in both. | Our judgement | 3 |
| Run 3: boxes block the whole road. The car stops before them without touching. | Our judgement | 3 |

## Task 5 · Recognize driving moves with IMU and CNN (20 points)

You drive the car by hand using its controller. The CNN running on the car
names each move. We read the results from the event counters (phone page or
Serial Monitor).

| What we check | Guide | Points |
| --- | --- | --: |
| You show the test accuracy and confusion matrix for a model trained on your own recordings. | Our judgement | 6 |
| You brake hard 5 times. | 4 or 5 labelled correctly → 7, 3 → 5, 0 to 2 → 0 | 7 |
| You accelerate hard 5 times. | 4 or 5 labelled correctly → 7, 3 → 5, 0 to 2 → 0 | 7 |

## Bonus tasks (up to +15)

Optional. Each is worth 5 points, on top of the 100.

| Bonus | What we check | Guide | Points |
| --- | --- | --- | --: |
| B1 · Sharp turns | You make 5 sharp turns. At least 4 must be labelled *turn*. | 4 or 5 → 5, 0 to 3 → 0 | 5 |
| B2 · Side road | The car drives from checkpoint 1 into the marked side road and stops within 20 cm of its checkpoint. | Our judgement | 5 |
| B3 · Curved road | The car drives from checkpoint 1 to checkpoint 4 along the curved road, staying on it. | Our judgement | 5 |

## Checklist before your slot

- [ ] Battery charged, spare battery if you have one
- [ ] Final code uploaded to every ESP32 on the car
- [ ] Serial Monitor or dashboard shows the encoder counts
- [ ] Your own `car_model.h` on the CNN board, and the training summary on
      your laptop
- [ ] ThingsBoard dashboard open, with at least one value and one button the car reacts to
- [ ] Every team member can explain each task
