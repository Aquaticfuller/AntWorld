# Loaded return across chamber surfaces

## Reproduced failure

Physics 108 seed 2 was regenerated from the original nearby-supply input.
The day-46 compact SHA-256 was
`2b1393d9c1ce0efaa9069d7400f1f6a78f9f8ec12ba1527f2c949d9287159862`,
matching the earlier [supply experiment](FOUNDING_SUPPLY_CYCLE.md).
Worker 9 was at `(−4.8125, −2.25, 0.4375)` mm, carried 396 µg of crop
carbohydrate and had no motion or care action in flight. The support
normal was `(0, −1, 0)`, identifying the ceiling. The queen's center
was at `y = −4.00 mm`. Moving straight down between the faces would
require unsupported travel.

Across the next 12 simulated hours worker 9 committed 48 autonomy
decisions, zero moves and zero oral transfers to the queen. The probe
observed a provisional offer to a worker on the floor at all four reviews
in the first hour. The executor planned horizontal legs on each ant's
current plane and rejected this cross-plane approach before scheduling
movement. The first recovery prototype still depended on the absence of
an offer. A route probe found that clearance changed as the other worker
moved.

## Physics 109

The opt-in treatment gives a loaded returning worker with no current
mouth contact an opportunity to regain floor support. Its local route
search tracks position and heading on a quarter-millimetre lattice. Its
edges use the existing support, body-sweep and traffic rules. The first
edge uses the same clearance check as the motion transaction. Later
edges are reconsidered from the committed arrival pose. The search
bounds are 32 legs and up to 4,096 poses per query. The usual paid
approach schedules each segment. Floor contact lets the existing local
offer and feeding rules take over.

This is an `ENGINEERING_FIXTURE` navigation rule. Physics 109 uses
checkpoint schema 102 and live protocol v54. The search introduces no
resource, physiology rate or death-rule changes. The input audit
compared ten native initial frames for the five seed pairs across
Physics 108 and 109, including seed, starting stock, geometry and
foundress reserves.

## Matched 12-hour result

Both arms use the exact day-46 positions, resources and pending events.
Only the checkpoint version and declared model differ. Worker 9 began
its supported sequence at 3,975,784,115 ms, about 23 minutes after the
cut. Nine committed moves reached the floor at 3,975,784,355 ms.
The first leg moved toward a side wall at a slightly higher stance.
The following legs descended while maintaining lattice-scale collision
and support checks. The floor stance was `y = −4.00 mm` with an upward
support normal. The fact IDs for the first and last of these moves are
16575 and 16679.

At 3,980,449,315 ms the worker transferred 100 µg of carbohydrate to
the queen in fact 17014. This was 1 h 40 min 49 s after the cut.
Worker 9 transferred a total of 393 µg of carbohydrate over the 12-hour
window. The queen also received 26 µg from worker 8. The matched window
registered zero oral water to the queen. The Physics 109 terminal frame
SHA-256 is `611fdfb17e7baf44526485b1c6f40becf492d0b01849dccf2885420709278de8`.

The regression recreates this failure from day zero, checks the legacy
no-move/no-transfer control and verifies unchanged input stocks at the
fork. It checks paid vertical motion and a mouth transfer. It compares
split and uninterrupted advances and restores a compact save mid-route
with identical terminal frame and canonical suffix.

## Segmented 730-day protocol

Run all five prior seeds (1, 2, 3, 17 and 29) from day zero under the
same nearby supply. Advance in daily cuts and publish a checked compact
continuation at most every ten simulated days. Also cut at days 90, 150,
180, 365, 548 and 730. Each published segment consumes the canonical
record before history compaction. Verify the restored frame and resource
ledgers and rotate the last valid save. Each case retains one compact
checkpoint and one small receipt with the executable hash, counts of
actual emergences, censuses and oral or direct intake. The time between
positive nutrient receipts is combined across segment boundaries.

Use the same executable and options to resume at the last published
cut. A timed-out segment has no cumulative credit until it commits.
The year-two endpoint counts actual adult transitions after day 365.
Zero applies to the observed interval. A result before the end of the
second year has a censored later outcome.

Within the same physics, geometric sweeps take a faster branch when
their entire enclosing box is proven to be void. Rock, fill, uncertain
clearance and small partition budgets use the original exact partition.
The proof checks all intersected initial chamber bands and counts the
envelope's endpoint cells. In the matched seed-2 first hour and seed-3
day-50 six-hour window, the original and revised executables produced
identical frames and 280 and 5,005 identical facts respectively. The
seed-3 diagnostic wall time was 30.344 and 11.978 seconds. Concurrent
host workloads make these diagnostic timings unsuitable for a formal
performance gate.

The long runs started on executable SHA-256
`ca07cc024dfda7484b1278047993cd84f982901a444e6e8a948451efbb9a4cfb`.
They switched to
`8ff0af86b8b47358fecd294822f20f058dc0841bd0673244d13a7996bf44a4a2`
at the day-50 cuts for seeds 1, 3, 17 and 29 and the day-130 cut for seed
2. The runner compared one hour of exact frames and canonical facts on
both executables at each saved cut. The verification window did not
advance the retained trial. Each case's receipt records the transition.

Later diagnostic replays used direct point classification in the
covering brick to avoid allocating a list for each support sample.
Rock precedence, the latest overlapping edit and the initial solid
classification are preserved. In two runs per executable at each cut,
the median elapsed seconds were 9.95 to 6.18 for seed 2 day 264 plus
12 hours, 12.81 to 9.25 for seed 3 day 140 plus 4 hours, and 1.48 to
1.33 for seed 17 day 90 plus 3 hours. Both executables produced identical
terminal frames and canonical suffixes of 2,433, 3,218 and 2,713 facts.
These were concurrent-host diagnostics. The indexed executable's
SHA-256 is `929c83b5dc10fae3773d07c28d2bfba1697ac43f441190b13118062888c49a5d`.

The Physics 109 seed-1 run was stopped at its last published day-50
cut after reproducing the oscillation. A fresh Physics 110 run reached
day 50 with the same 60,436 fact count, three worker emergences and
991 µg of queen carbohydrate, then ran past the observed stall. The
Physics 109 seed-2 continuations were stopped at the checked day-264 cut
after reproducing the independently observed four-stance cycle. The
day-264 cut supersedes its redundant day-260 working copy.

```powershell
$core = 'out/supply-wall-replay/antworld_wall_return_fast.exe'
py -3 -B -m tools.measure_supply_cycle --core $core --model 109 --seed 2 --supply nearby --days 264 --segment-days 10 --seconds 7200 --resume-dir out/supply-wall-panel-109-recovery/seed-2
$env:M0_LIVE_CORE = (Resolve-Path $core).Path
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_loaded_worker_descends_from_ceiling_and_feeds_after_restart -v
```

## Nearby-supply outcome for seed 2

The queen received 6,207 µg of carbohydrate through oral contact and
2,633 µg of water through oral contact and the wick. The longest
interval between positive carbohydrate receipts was 23.99 days. The
last carbohydrate receipt was at day 87.99. The last water receipt was
at day 93.02. The queen died from energy depletion at day 93.07 in fact
2579364. The remaining body water was 141 µg.

The day-150 checkpoint contained five living adult workers, a dead
queen and no living egg, larva or pupa. It had recorded eight adult
worker emergences in total. The only reproductive caste in this case
was the queen. The subsequent native continuation directly observed no
adult emergence from day 365 through day 730.

The no-external-supply seed-2 control reached day 730. The queen obtained
825 µg of water from the existing wick and no carbohydrate. It died
from energy exhaustion at day 73.52 with 129 µg of body water. Three
workers emerged before day 365 and zero after it. There were no living
workers at day 730. The terminal frame SHA-256 is
`8da94429b1ed7ae32914202f534e62ad70033fd69d6b9ab17ebf2ffefa452480`.

## Completed nearby-supply panel

All five seeds reached day 730 with the original resources and mortality
rules. Physics 110 ran from day zero for seed 1. Seed 2 used Physics 109
through day 264 and Physics 110 afterwards to interrupt the observed
routing cycle. Its earlier nutrition and death history matches the
retained Physics 109 prefix. Seeds 3, 17 and 29 retained Physics 109.

| Seed | Queen death | Carbohydrate received (µg) | Water received (µg) | Worker emergences through day 365 | Emerged in year two | Living workers at day 730 | Canonical facts |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | Day 96.39, energy depletion | 6,804 | 2,677 | 7 | 0 | 1 | 9,304,740 |
| 2 | Day 93.07, energy depletion | 6,207 | 2,633 | 8 | 0 | 2 | 25,669,567 |
| 3 | Day 57.92, dehydration | 2,168 | 0 | 7 | 0 | 1 | 29,231,644 |
| 17 | Day 88.17, dehydration | 11,964 | 2,060 | 8 | 0 | 1 | 23,693,098 |
| 29 | Day 58.42, dehydration | 2,023 | 0 | 7 | 0 | 2 | 35,679,488 |

The final binary restored all five compact snapshots with identical
frames and balanced ledgers. The year-two counts matched the differences
between cumulative totals at days 365 and 730. The seed-2 terminal frame
SHA-256 is `467af28e1366842c70d370016e25740dc5c47cb1b3ae627b6921d7bc5c568247`
and its compact snapshot SHA-256 is
`e34adeba02b10d1071954791835ec55ed983d1c008dc034d0184d19466136097`.
An exact one-hour bridge on the original and indexed binaries compared
3,088 canonical facts for seed 3 at day 160 and 274 facts for seed 17 at
day 120. Both bridges preserved the frame.

Seed 1 is under `out/supply-wall-panel-110/seed-1`. The staged seed 2 is
under `out/supply-wall-panel-109-to-110/seed-2`. Seeds 3, 17 and 29 are
under `out/supply-wall-panel-109-fast`. The five terminal checkpoints,
three diagnostic checkpoints and one OP0 witness total 3,942,764 bytes.
Each case retains one compact checkpoint and a small receipt. The
result supports local routing recovery while sustained queen supply and
second-year worker emergence still fail in these runs.

Windows Release passed all 293 CTest cases on both builds, including
the prior geometry and persistence regressions. The Python matched
replay passed on both builds. A separate test matched the reviewed
legacy day-90 frame. SQLite and compact formats restored the Physics
109 continuation exactly. The staged-run smoke check matched the
day-3 frame and cumulative event totals after a fresh-process restart.

## Observer witness

The local trial save `seed-2-day-46-chamber-return.awstate` follows the
matched treatment at the original cut. Its SHA-256 is
`80184492e5c614b5cba5bfdd06c5fb8e9451613dae82e5073824f55fbab30a45`.
Open it with the trial executable and seek the next **Worker feeds the
queen** event. The first positive transfer is from worker 8. The first
worker-9 transfer follows around day 46.07. OP0 exposes a separate
**Chamber descent and feeding · Physics 109** option for a fresh colony.

## Refill interruption comparison

While the Physics 109 panel was running, a time-resolved seed-1
diagnostic found a separate routing loop near day 50.506. Worker 9
alternated between heights of −4.50 and −4.00 mm at the same horizontal
coordinates. The lower stance was already recognized as foraging home,
but had no valid departure. The immediate refill stimulus fell through
to a move toward the central depot. The following general review picked
the remembered refill approach and returned to the lower stance. Each
leg paid movement time and was followed by another review. The sampled
sequence had no collection or exchange. This is local task arbitration,
separate from the seed-2 ceiling failure.

Keep Physics 109 as the reproduction control. Compare Physics 110 at
the same compact cut before the loop, with the same source inventory,
pending events and individual resources. The candidate withholds the
generic depot reposition when a worker already at a recognized
foraging home has a local refill motive and a remembered liquid berth.
It can still depart using a legal route, pursue other actions, or wait
for a new review. Verify both that the repeated vertical reversal stops
and that the original Physics 109 observations still replay. Recheck
the seed-2 chamber descent and actual paid queen transfer in both
treatments. Evaluate longer development separately from this local
mechanism and preserve the measured Physics 109 trajectories.

### Matched interruption result

The matched seed-1 cut at 4,363,668,634 ms had compact SHA-256
`607ed3895ebf679db64913045b198b8c1a858aa0d2c8b001447cb913ffe96094`.
Through 4,363,669,800 ms, Physics 109 emitted 22 moves for worker 9,
alternating between the two measured stances, and 297 canonical facts.
Physics 110 emitted zero movements for that worker and one review fact
in the same 1,166 ms. It executed a further simulated hour. The candidate
restored with identical frame, fact suffix and balanced ledgers across
the decision. These results isolate the interruption policy. They do
not establish a feasible external route from either measured stance.

The candidate replays the seed-2 ceiling cut with the same first paid
transfer at 3,980,449,315 ms and 393 µg of sugar from worker 9 over the
full 12 hours. The terminal frame SHA-256 is
`a8947df52d23e2c33edba5cf4eca7eb5f93efad54f4e60f9873a5ca3b25c1ac3`.
Physics 110 uses checkpoint schema 103 and the v55 live protocol without
new queue or event fields. Its initial independent segmented runs use
the original supply and seeds 1 and 2, executable SHA-256
`7f32b8986786e901038a8007c180230a93f3cde2b31ef2bdd189568e3232ad92`.
These runs start from day zero in their own continuation directories.

A second interruption using seed 2 appeared after the queen's death at
approximately day 264.6555. From 22,866,235,800 to 22,866,237,544 ms,
worker 18 cycled across four horizontal poses with 99 µg of crop sugar.
Physics 109 executed 16 moves without a transfer. The matched Physics
110 fork performed the two already-intended moves and then stopped
cycling. It also recorded zero transfers in that short window.

Continue the original seed-2 trajectory from its last checked day-264
cut with Physics 110. This staged run preserves all prefix counts and
the death outcome under Physics 109. Label the post-cut trajectory with
the new physics. Keep the separately initialized Physics 110 run as a
distinct case. This continuation tests whether it can reach the
two-year observation horizon with the original supply and no restart
of individual state. It cannot retroactively affect queen intake.

The initial staged command uses the separately retained day-264 cut.
To continue it, omit `--fork-from` and retain the same destination.

```powershell
$core = 'out/supply-wall-replay/antworld_wall_return_indexed.exe'
$source = 'out/supply-wall-panel-109-recovery/seed-2'
$target = 'out/supply-wall-panel-109-to-110/seed-2'
py -3 -B -m tools.measure_supply_cycle --core $core --model 110 --seed 2 --supply nearby --days 270 --segment-days 2 --seconds 7200 --fork-from $source --resume-dir $target
py -3 -B -m tools.measure_supply_cycle --core $core --model 110 --seed 2 --supply nearby --days 730 --segment-days 10 --seconds 7200 --resume-dir $target
```

The separately initialized Physics 110 seed-2 comparison was retained
at day 120. Its queen died from energy depletion at day 82.98 after
3,204 µg of carbohydrate and 1,959 µg of water. The last carbohydrate
receipt was at day 77.90. Eight workers had emerged by this cut and five
were still alive. The continuation from the Physics 109 prefix is the
two-year observation for this seed. The exploratory seed-17 fork ran
from day 100 to day 104 with 1,030,496 cumulative facts and a final frame
SHA-256 of `29e336ef0871f4960d38da68beb0d6390a48785156def4fa64fe2dcc9df4d4c5`.
The original seed-17 trial proceeded past day 110, so the short fork was
stopped and its working save released. These explorations do not change
the interpretation of the seed-2 matched replay.

The final indexed build passed all 293 Windows Release CTest cases.
The cold and matched Python regressions passed for the refill handoff
build. The final indexed binary independently reproduced 393 µg and
the same 12-hour terminal frame. The OP0 creation and restore check
matched compact and SQLite continuations for Physics 110.

```powershell
$core = 'out/supply-wall-replay/antworld_refill_handoff.exe'
py -3 -B -m tools.measure_supply_cycle --core $core --model 110 --seed 1 --supply nearby --days 730 --segment-days 10 --seconds 7200 --resume-dir out/supply-wall-panel-110/seed-1
$env:M0_LIVE_CORE = (Resolve-Path $core).Path
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_refill_stimulus_does_not_reopen_empty_depot_trip -v
```
