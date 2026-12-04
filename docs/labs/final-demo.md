---
title: Final Demonstration
---

# Final Demonstration

<div class="lab-meta" markdown>
<div><span class="k">When</span><span class="v">Wed 9 December or Mon 14 December <span class="pill pending">pending update</span></span></div>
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
| 1 · Drift | Drives straight using all four encoders | 20 |
| 2 · Distance | Stops at a distance chosen on the day | 20 |
| 3 · Obstacle avoidance | Gets past a box without touching it | 20 |
| 4 · IMU + CNN | Recognizes hard braking and hard acceleration | 20 |
| 5 · Cloud | Sends telemetry to ThingsBoard and takes commands from it | 20 |
| Bonus | Sharp turn recognition, a checkpoint mission, the curved road | up to +15 |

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

- **Retries are allowed.** For each check, the best result from any try counts.
- **Hands off.** Once the car starts, nobody touches it or its controller
  (Task 4 is the exception: you drive it). Touching ends that try.
- **Start from a button or a command:** the BOOT button, the Serial Monitor
  or ThingsBoard. Uploading new code between tries is allowed; uploading
  during a try is not.
- **Stay on the road.** A try ends if the car leaves the printed road
  (a wheel on the edge line is fine).
- **Explain it.** For each task, one team member explains in a minute how
  the car does it. Everyone in the team should be able to answer.
- **Be ready when your turn starts:** car charged, code uploaded and your
  ThingsBoard dashboard open.

## How each check is scored

| Type | How it works |
| --- | --- |
| **Full / partial** | Full points if the car does what the check says. Half points if it does it only partly. 0 if not shown. |
| **Scale** | We measure a distance in cm and you get the points for that step in the table. Past the last step, 0. |
| **By count** | You repeat the move 5 times. Points follow how many the car labels correctly. |

- **Retries:** there is no fixed number of tries. For each check, the best
  result from any try counts. A check you never show scores 0.
- **Task 5** checks can be shown during any task, in any order.
- **Total:** Tasks 1–5 out of 100, plus up to 15 bonus points. Bonus never
  takes points away.

## Task 1 · Drift (20 points)

The car starts at checkpoint 1 on the dashed centre line, pointing along it.
You start it, then nobody touches it until it stops.

| What we check | Scoring | Points |
| --- | --- | --: |
| You show all four wheel encoder counts changing live, on the Serial Monitor or the dashboard. All four numbers must change while the wheels turn. | Full 4 · Partial 2 · None 0 | 4 |
| The car drives to checkpoint 5 and stops on its own. No touching and no steering from a controller. | Full 4 · Partial 2 · None 0 | 4 |
| How far the car is from the centre line when it passes the 450 cm mark | ≤ 10 cm → 12, ≤ 20 cm → 8, ≤ 35 cm → 4, more → 0 | 12 |

!!! question "Why four encoders?"
    Every motor, gearbox and wheel is a little different, and on a
    skid-steer car each wheel can slip on its own. With an encoder on every
    wheel you can average the two wheels on each side for speed and
    distance, match the left side to the right side so the car goes
    straight, and spot a slipping wheel when the front and rear on one side
    disagree. One encoder per side cannot tell you which wheel slipped. The
    gyro from Lab 4 checks the heading on top of that.

## Task 2 · Distance (20 points)

We give you a distance between **150 and 400 cm**. The front of the
car starts on the **0** line. The car drives that far and stops.

| What we check | Scoring | Points |
| --- | --- | --: |
| You give the car the distance without uploading new code: typed in the Serial Monitor, set with buttons, or sent from ThingsBoard. | Full 4 · Partial 2 · None 0 | 4 |
| How far from the target the front of the car stopped | ≤ 5 cm → 16, ≤ 10 cm → 12, ≤ 20 cm → 8, ≤ 40 cm → 4, more → 0 | 16 |

## Task 3 · Obstacle avoidance (20 points)

The car drives from checkpoint 1 toward checkpoint 5. We put a
matte, light-coloured box (at least 20 cm wide, taller than the lidar) on the
road somewhere between the **250 and 400 cm** marks. Any sensor is fine.

| What we check | Scoring | Points |
| --- | --- | --: |
| Run 1: box on one half of the road. The car goes around it without touching it. | Full 7 · Partial 3.5 · None 0 | 7 |
| Run 2: box on the other half. The car goes around it without touching it. | Full 7 · Partial 3.5 · None 0 | 7 |
| In both runs the car stays on the road and reaches the 450 cm mark. | Full 3 · Partial 1.5 · None 0 | 3 |
| Run 3: boxes block the whole road. The car stops before them without touching. | Full 3 · Partial 1.5 · None 0 | 3 |

## Task 4 · IMU + CNN (20 points)

You drive the car by hand with its controller. The Lab 8 CNN on the car must
name each move. We watch the event counters on the phone page
or the Serial Monitor.

| What we check | Scoring | Points |
| --- | --- | --: |
| You show your training results (test accuracy and confusion matrix), so the model on the car is clearly trained on your own recordings. | Full 4 · Partial 2 · None 0 | 4 |
| You brake hard 5 times. | 4 or 5 labelled *brake* → 6, 3 → 3, 0 to 2 → 0 | 6 |
| You accelerate hard 5 times. | 4 or 5 labelled *accel* → 6, 3 → 3, 0 to 2 → 0 | 6 |
| 30 seconds of normal driving: at most 1 wrong event (a brake, accel or turn that did not happen). | Full 4 · Partial 2 · None 0 | 4 |

## Task 5 · Cloud (20 points)

Everything here goes through your **ThingsBoard** dashboard, as in Labs 6
to 8. We tick each one as soon as we see it, during any task.

| What we check | Scoring | Points |
| --- | --- | --: |
| The dashboard shows live values from the car while it drives: at least 3 values updating, for example distance, speed, heading or obstacle distance. | Full 6 · Partial 3 · None 0 | 6 |
| Pressing a button on the dashboard starts the car. | Full 5 · Partial 2.5 · None 0 | 5 |
| A value changed on the dashboard changes what the car does, for example the target distance for Task 2, or the speed. | Full 5 · Partial 2.5 · None 0 | 5 |
| Pressing STOP on the dashboard stops the car within about 1 second. | Full 4 · Partial 2 · None 0 | 4 |

## Bonus tasks (up to +15)

Optional. Each is worth 5 points, on top of the 100.

| Bonus | What we check | Scoring | Points |
| --- | --- | --- | --: |
| B1 · Sharp turns | You make 5 sharp turns. | 4 or 5 labelled *turn* → 5, 0 to 3 → 0 | 5 |
| B2 · Checkpoint mission | We pick checkpoint 2 or 3 on your dashboard. The car drives from 1 into that side road and stops within 20 cm of the checkpoint. | Full 5 · Partial 2.5 · None 0 | 5 |
| B3 · Curved road | The car drives from checkpoint 1 to checkpoint 4 along the curved road, staying on it. | Full 5 · Partial 2.5 · None 0 | 5 |

## Checklist before your slot

- [ ] Battery charged, spare battery if you have one
- [ ] Final code uploaded to every ESP32 on the car
- [ ] Serial Monitor or dashboard shows all four encoders
- [ ] Your own `car_model.h` on the CNN board, and the training summary on
      your laptop
- [ ] ThingsBoard dashboard open, with telemetry cards and START / STOP
- [ ] Every team member can explain each task
