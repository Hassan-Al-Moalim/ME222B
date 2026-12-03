---
title: Final Demonstration
---

# Final Demonstration

<div class="lab-meta" markdown>
<div><span class="k">When</span><span class="v">Early: Wed 9 or Thu 10 December · Deadline: Mon 14 December, 13:00–16:00 (proposed, to be confirmed)</span></div>
<div><span class="k">Covers</span><span class="v">Labs 1 to 8</span></div>
<div><span class="k">Score</span><span class="v">100 points + up to 15 bonus points</span></div>
</div>

**Goal:** show that your car does what you built in the labs. There is no
single big mission. You get **five tasks**, each scored on its own with a
checklist, plus **optional bonus tasks** worth up to 15 extra points.

**How you solve each task is up to you.** Use any sensor your car has (the
RPLiDAR, the TF-Luna or the front ToF), any code from the labs, or your own.
The evaluators only check what the car does and ask you how it does it.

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

- **Three attempts per task.** The best attempt counts.
- **Hands off.** Once the car starts, nobody touches it or its controller
  (Task 4 is the exception: you drive it). Touching ends the attempt.
- **Start from a button or a command:** the BOOT button, the Serial Monitor
  or ThingsBoard. Uploading new code between attempts is allowed; uploading
  during an attempt is not.
- **Stay on the road.** An attempt ends if the car leaves the printed road
  (a wheel on the edge line is fine).
- **Explain it.** For each task, one team member explains in a minute how
  the car does it. Everyone in the team should be able to answer.
- About **30 minutes per team.** Have the car charged, the code uploaded and
  your ThingsBoard dashboard open when your slot starts.

## Task 1 · Drift (20 points)

Drive from checkpoint 1 to checkpoint 5 in a straight line, hands-off, and
stop by yourself. Start on the centre line, pointing along it.

| Check | Points |
| --- | --- |
| All four encoder counts are shown live (Serial Monitor or dashboard) | 4 |
| The car drives from 1 to 5 hands-off and stops by itself | 4 |
| Sideways distance from the centre line at the 450 cm mark: ≤ 10 cm | 12 |
| … ≤ 20 cm | 8 |
| … ≤ 35 cm | 4 |

!!! question "Why four encoders?"
    Every motor, gearbox and wheel is a little different, and on a
    skid-steer car each wheel can slip on its own. With an encoder on every
    wheel you can average the two wheels on each side for speed and
    distance, match the left side to the right side so the car goes
    straight, and spot a slipping wheel when the front and rear on one side
    disagree. One encoder per side cannot tell you which wheel slipped. The
    gyro from Lab 4 checks the heading on top of that.

## Task 2 · Distance (20 points)

The evaluator picks a distance between **150 and 400 cm** on the day. Put
the front of the car on the **0** line, give the car that distance without
uploading new code, and let it drive and stop. The evaluator reads where the
front of the car stops on the ruler.

| Check | Points |
| --- | --- |
| The distance is given without uploading (Serial command, buttons or ThingsBoard) | 4 |
| Stop error ≤ 5 cm | 16 |
| … ≤ 10 cm | 12 |
| … ≤ 20 cm | 8 |
| … ≤ 40 cm | 4 |

## Task 3 · Obstacle avoidance (20 points)

Drive from checkpoint 1 toward checkpoint 5. The evaluator puts a matte,
light-coloured box, at least 20 cm wide and taller than the lidar, on the
main street between the **250 and 400 cm** marks. The car must get past it
without touching it and carry on to the 450 cm mark. Any sensor is fine.

| Check | Points |
| --- | --- |
| Run 1, box sticking out to one side: gets past, no contact | 7 |
| Run 2, box sticking out to the other side: gets past, no contact | 7 |
| Stays on the road and reaches the 450 cm mark | 3 |
| Boxes across the whole road: the car stops before them, no contact | 3 |

## Task 4 · IMU + CNN (20 points)

Show the Lab 8 classifier running on the car, with a model trained on **your
own recordings**. You drive the car with its controller; the evaluator
watches the phone page (or the Serial Monitor) and the counters.

| Check | Points |
| --- | --- |
| The model was trained on your own data: show the training summary (test-session accuracy and confusion matrix) | 4 |
| 5 hard brakes: 4 or 5 counted as *brake* | 6 |
| … 3 counted | 3 |
| 5 hard accelerations: 4 or 5 counted as *accel* | 6 |
| … 3 counted | 3 |
| 30 seconds of normal driving: at most 1 false event | 4 |

## Task 5 · Cloud (20 points)

Everything here goes through **ThingsBoard**, as in Labs 6 to 8.

| Check | Points |
| --- | --- |
| Live telemetry on your dashboard during a run: at least three values (for example state, distance, heading or obstacle distance) | 6 |
| A run is started from a dashboard button | 5 |
| A setting or target is changed from the dashboard (for example the distance in Task 2) and the car uses it | 5 |
| STOP on the dashboard stops the car within about 1 second | 4 |

You may combine this with the other tasks: for example, start Task 2 from
the dashboard with the distance typed there.

## Bonus tasks (up to +15)

Optional. Each is worth 5 points, on top of the 100.

| Bonus | What the car does | Points |
| --- | --- | --- |
| B1 · Sharp turn | The CNN counts 4 of 5 sharp turns as *turn* | 5 |
| B2 · Checkpoint mission | The evaluator picks checkpoint 2 or 3 on your dashboard. The car drives from 1, turns into that side road and stops within 20 cm of the checkpoint | 5 |
| B3 · Curved road | The car drives from 1 to checkpoint 4 along the curved road without leaving it | 5 |

## Checklist before your slot

- [ ] Battery charged, spare battery if you have one
- [ ] Final code uploaded to every ESP32 on the car
- [ ] Serial Monitor or dashboard shows all four encoders
- [ ] Your own `car_model.h` on the CNN board, and the training summary on
      your laptop
- [ ] ThingsBoard dashboard open, with telemetry cards and START / STOP
- [ ] Every team member can explain each task
