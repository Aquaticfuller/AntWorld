# Local recruitment and founding supply

Physics 106 through 108 are opt-in engineering experiments. They use
checkpoint schemas 99 through 101. Existing worlds keep their encoded physics.
The assays use the same seed, geometry, worker and brood budgets, external
supplies and protected wick as the Physics 105 runs. Mortality rules and
physiological rates are inherited. The extended environment supplies food
and water for a finite 730-day experiment at 25 °C and 80% relative humidity.

## Diagnosis

The Physics 105 seed-2 day-56 cut contains the original queen and three
workers. At that cut worker 9 held 20 µg of carbohydrate and 980 µg of water
in a full crop and had no room for another liquid load. Its body water was
already at the 2,000 µg capacity. The old uptake rule allowed only the
water that fit the body. The following 18 hours produced 591 rejected
actions by worker 9. The 36-hour control had 31 successful collections
from feeder 4, five deposit cues and no committed cue responses. The
queen received 449 µg of carbohydrate and 92 µg of water through oral
contact. Collection, crop intake, food delivery, cue perception and
feeding are assessed separately.

Physics 106 adds the following engineering models.

- Elapsed adult crop turnover uses the existing water throughput limit.
  Body hydration takes the amount that fits. Excess leaving the crop
  enters the unrecovered water ledger. Up to one existing transfer
  allowance of water can remain available for a nestmate. The fact records
  the actual removal from the crop and the discharged amount. The larval
  rule and previous adult rules retain their own treatment semantics.
- A worker can use its own successful collection count and current needs
  to sample other food types. Current sensory cues and the worker's own
  route govern the search. Dry protein requires a real return to a handoff.
  Reachable water can enter the crop through paid collection and intake.
- A paid return can leave a local cue after a solid delivery or an actual
  belowground liquid transfer. A worker can only consider a signal it
  can perceive locally. It still has to find a usable departure berth.
  The signal identifies a local return and its scout. Route selection
  uses the receiver's own sensory observations and experience.
  Activation records a change from the worker's ordinary task selection.

Physics 107 also addresses a separate first-worker failure in seed 3.
In the Physics 106 trajectory worker 10 emerged at 3,948,585,840 ms.
It excavated and deposited soil once by day 54 and died from energy
depletion at 4,914,467,964 ms without exterior food. A small repositioning
can reset the task review interval. The new review admits eligible
workers without an exterior itinerary between owned actions. They can
revisit their own visible partial shaft. They still have to reach the
work face and pay the existing excavation and transport costs.

In a day-zero Physics 107 seed-2 replay, worker 9 had made a real return
and retained 140 µg of payable carbohydrate at day 47. It completed
332 repositioning movements from day 45.55 to day 49. The queen had zero
crop food at day 49. The worker's mouth was then 8.80 mm from hers and
the mouth-sensing query was false. Its movement kept it near her posterior
throughout that window. Physics 108 changes the
orientation of the approach. A worker sensing the queen's body follows
her local body axis toward the head until mouth sensing takes over.
Each movement still requires a collision-free sweep, local perception
and scheduled payment. The existing contact and transfer rules apply.

The recruitment concept is supported qualitatively by a
[black garden ant food-recruitment experiment](https://www.sciencedirect.com/science/article/pii/S0003347204001071).
Feedback from crop loads is an example of local food allocation measured
in a different ant species. [Greenwald et al.](https://elifesciences.org/articles/31730)
Regulation of water in another insect gives a physiological precedent.
The turnover rule, sharing allowance and sampling schedule here are
`ENGINEERING_FIXTURE` values. [Insect water excretion experiment](https://pmc.ncbi.nlm.nih.gov/articles/PMC28328/)

## Matched seed-2 cut

The same saved world was continued from day 56 to day 57.5. The fixture
conversion changes the model identifier, the corresponding checkpoint
schema and the declared nutrition policy. Positions, reserves, seeds,
queue entries and stocks come from the source state. Masses are in
micrograms. The queen's receipts can include crop contents from earlier
trips.

| Endpoint | Physics 105 | Physics 107 |
| --- | ---: | ---: |
| Paid collections from feeder 4 | 31 | 22 |
| Distant protein collections returned to the nest | 0 | 5 |
| Distant protein delivered | 0 | 125 µg |
| Water from sources 6 and 7 ingested from paid loads | 0 | 203 and 371 µg |
| Return cues | 5 | 16 |
| Committed cue observations | 0 | 16 |
| Departures changed by a cue | 0 | 7 |
| Oral carbohydrate and water to the queen | 449 / 92 µg | 450 / 93 µg |
| Living queen and workers at the final cut | 1 + 3 | 1 + 3 |

Worker 9 delivered 47 µg of carbohydrate and 10 µg of water to the queen
at fact 101421. Its cue follows at fact 101422. Later, worker 10's
activation at fact 108063 names scout 8 and cue 106451. Worker 10
collected 25 µg of protein at feeder 5 at fact 108238 and deposited 25 µg
in the nest at fact 108406. The ledger passed. Water was debited at
source 6 at fact 108632 and entered the worker's crop at fact 108639.
For source 7, facts 100874 and 100881 show the corresponding transactions.
The model does not preserve source labels after liquids mix in a crop.

The Physics 105 final frame SHA-256 is
`f834f59aef4a67ae7d5688e5c90406c48857beebe272dda575c09842821e8fd7`.
The Physics 107 final frame SHA-256 is
`22085a234ecc720e7f301fae6cde81a746d8e999354e9c357dc02f0bf09be7c8`.

In the 18-hour Physics 107 signal ablation, only the probability of
responding to a cue was set to zero. The first oral receipt and return cue
committed at the same time and with the same IDs in both arms. With the
response enabled, six departures changed and three distant protein loads
reached the nest. With the response disabled, there were 11 cue
observations, zero changed departures and zero distant protein
deliveries. Independent outings to feeder 4 still occurred in both arms.
The enabled and disabled final frame SHA-256 values are
`97e3387d6e3e8274f2983e059b5dd88c6c966f9680c3b6ca6f3032cacd3efd47`
and `5c054e4068a2dcbfa11d2946bccc04c67aea12c4eca67115d44cd73e267d05be`.
The effect is specific to this short software intervention and initial cut.

The six-hour inventory audit of the matched cut reached day 65.25 with
the queen and the same three workers alive. In the last interval the
queen received 62 µg of carbohydrate and 12 µg of water through oral
contact. She absorbed 73 µg of carbohydrate from current and earlier
crop contents. Some windows, for example day 62.5 to 62.75, had zero
oral water. At day 65.25 the queen had 1.994 J of body energy, 180 µg
of body water and 162 µg of crop carbohydrate. The nest inventory
contained 16,133 µg of protein. Protein at the depot and water still
outside are distinct from food in an individual's crop.

## Matched first-return cut

The Physics 107 seed-2 world advanced from its original initial state to
3,935,519,999 ms. Worker 9 had returned with a real crop load and the
queen was still at the far side of the chamber. The compact cut SHA-256
is `09c81557eae4280f6c6f91fd4ad40f08995347342b2612c7116a7475536f7d85`.
Only the encoded treatment changed for the Physics 108 continuation.

At 3,938,792,184 ms, about 55 minutes after the cut, worker 9's actual
transfer at fact 13679 brought the queen 89 µg of carbohydrate and
11 µg of protein. The next fact is the cue. The Physics 108 arm totaled
168 µg of oral carbohydrate to the queen by day 46.25, and two additional
individuals reached the adult stage. The Physics 107 arm stayed at one
worker with zero queen oral carbohydrate in the same window. The final
frame SHA-256 values for 107 and 108 are
`9c4ecb49109d1ca947d81a3c7689c48632fbf3c709b109bcbb54d6ac2e356685`
and `fab22bddfd4fabf0b31f76af83962a5880e653e6c2a6ac95bd5a530440247e4e`.
This cut assesses the in-chamber approach. Adult counts can also change
when bodies clear a delayed emergence site. It does not identify a
nutritional effect on physiological development time.

## Recurring wall return failure

An independent Physics 108 run fed the queen on the first outing. It then
reached day 46 with worker 9 at height −2.25 mm above the coordinate
origin. The queen's body center was at −4.00 mm. Worker 9's crop held
396 µg of carbohydrate. From day 46 to day 46.5, worker 9 completed
zero moves and the queen received zero oral carbohydrate. Worker 9
retained 392 µg of crop carbohydrate at the latter cut.

Both a direct-or-side-step descent and a bounded supported route search
were tried from the same day-46 cut. Neither candidate moved worker 9 or
enabled a meal in the three-hour comparison. A sequence of successful
autonomy reviews on actor 9 was still present. Both candidates were
discarded. The transition from the elevated return stance to an oral
encounter remains unresolved. The evidence identifies the stalled stance.
Attachment, route clearance and task ownership still need separate probes.
The day-46 compact fixture SHA-256 is
`2b1393d9c1ce0efaa9069d7400f1f6a78f9f8ec12ba1527f2c949d9287159862`.

## Day-zero trajectory results

The nearby-supply runs requested 730 days. The early stage markers,
source transactions and last complete cuts below are outcomes of the
actual runs. Each cutoff represents the end of the declared wall-clock
budget. A living foundress at a cutoff has an unobserved later outcome.
The rows are at different simulation ages.

| Seed | Physics 105 last day | Queen and workers | Physics 108 last day | Queen and workers | Physics 108 recruitment activations |
| --- | ---: | --- | ---: | --- | ---: |
| 1 | 56 | Alive, 3 | 47 | Alive, 3 | 0 |
| 2 | 57 | Alive, 3 | 71 | Alive, 4 | 9 |
| 3 | 92 | Dead, 3 | 51 | Alive, 5 | 12 |
| 17 | 57 | Alive, 5 | 50 | Alive, 5 | 26 |
| 29 | 60 | Alive, 5 | 49 | Alive, 7 | 24 |

In the Physics 108 seed-2 run, the last verified day-71 cut had
259,594 committed facts. The queen had received 5,743 µg of carbohydrate
and 985 µg of water through oral contact, plus 175 µg of water directly
from the wick. Her last carbohydrate transfer was about 30 minutes
before the cut. Her body energy was 1.999 J, with 123 µg of body water
and 176 µg of crop carbohydrate. Thirteen actual deliveries from the
distant protein source put 325 µg in the nest. Workers ingested
1,641 and 870 µg from exterior water sites 6 and 7. Forty cue observations
led to nine changes of departure. For example, worker 9's cue-driven
departure, distant pickup and delivery are facts 194346, 194640 and
194745. Four brood deaths from energy depletion were recorded by the cut.
The run used the 1,800-second budget. Foundress survival at day 730 and
worker emergence in year two remain unobserved under nearby supply.

The seed-2 initial frame SHA-256 is
`da4be4c7fc32b141afc285f7697404ce67672d60b03bfec92a2dc9b5f0f2da25`.
The last verified frame SHA-256 is
`94ef31e5143263d41cdb53f81c82f97fd626244015bac230b087fddd9cccc09c`.
The assay executable SHA-256 was
`1df9423b449c2f3bc2cc04d646342393b6304479e5bde1d23bf366dbd1476272`.
The preview build after duplicate-check removal has executable SHA-256
`7e507945d95f7b98d2ef2e7c630660bf82893f1b668bac92339bf5fe6ac366c3`.
Their matched six-hour replay equality is recorded below.

The Physics 105 seed-3 queen died from energy depletion at
6,442,311,204 ms. The first successful exterior collection in that
world came at 6,492,190,348 ms. In Physics 107, first worker 10
excavated and deposited soil before its first sugar collection at
3,961,834,003 ms, around day 45.85. The day-64 cut showed a living
queen, five living workers, 16 cue-driven departures and 1,541 µg
of oral sugar received by the queen. Physics 108 seed 3 recorded
1,321 µg of oral sugar by day 51. It also recorded 150 µg of distant
protein delivered and 921 µg of water ingested from the two exterior
water sites.

The independent 730-day Physics 108 no-external-supply arm still had
its finite wick. It produced three adult workers over the first year
and zero in the second. The foundress died from energy depletion at
6,352,440,322 ms with 129 µg of body water. Zero living workers
remained at day 730. Its frame SHA-256 is
`d55143ad95ac56ef64bd7f4770fe208b2cc8395e0e6e593ffa0db1b7117226a4`.

## Release checks

The input audit compared 24 actual native initial frames across Physics
105–108. It matched five nearby-supply seeds and one absent-supply seed.
The test suite passed 293 Windows Release CTest cases, including the
new adult water turnover test with a larval control and split
integration. Six focused OP0 tests passed, including a cold matched
seed-2 cut with a paid transfer and an exact restart. The loopback viewer
created and paused a new Physics 108 world. It also loaded the day-zero
and day-45 compact saves. A seed-3 Physics 107 day-52 cut with 170 µg
recorded as discharged water restored with identical frames and next
facts from a full SQLite archive and a compact save. A Physics 108
day-zero run also restored exactly in both formats after the queen had
received positive oral carbohydrate. The in-session test archives were
removed.

A repeated read-only oral-offer search was removed from one autonomy
review. The original and deduplicated builds produced identical 3,678
facts and identical frames over the first six hours of the matched
seed-2 cut. The suffix SHA-256 is
`811908ec1c78802b1f9ca99b97a8915513c3f01b8a53093334a3027ad3c24558`.
Concurrent host work prevented a controlled performance comparison.
Separately, the second call to the same peer sweep in each oral route
candidate was removed. A Physics 108 matched replay retained identical
frames and all 3,759 facts across builds. Its suffix SHA-256 is
`fbe6c682216338cda6e75681871f910e76ca80fb3121f5f9fcf95583d2652b18`.
Existing scientific and performance qualification decisions still apply.

## Reproduction

Use a Release build of `antworld_m0_live`. If the saved day-56 witness is
present, the matched replay and zero-response ablation can be run from
the repository root. The tool uses a scratch copy for the model
conversion and ablation.

```powershell
$core = 'out/physics-108-preview/antworld_m0_live_preview.exe'
$cut = 'out/physics-105-preview/saves/physics-105-seed-2-refill-day-56.awstate'
py -3 -B -m tools.measure_supply_cycle --core $core --model 105 --seed 2 --supply nearby --matched-cut $cut --days 57.5 --step-hours 6
py -3 -B -m tools.measure_supply_cycle --core $core --model 107 --seed 2 --supply nearby --matched-cut $cut --days 57.5 --step-hours 6
py -3 -B -m tools.measure_supply_cycle --core $core --model 107 --seed 2 --supply nearby --matched-cut $cut --days 56.75 --step-hours 6 --cue-disabled
py -3 -B -m tools.measure_supply_cycle --core $core --model 108 --seed 2 --supply nearby --days 730 --seconds 1800
```

The runner consumes committed fact pages and compacts history in memory
after each cut. A wall-clock interruption reports the last completed
cut. Later survival or emergence remains unobserved.
