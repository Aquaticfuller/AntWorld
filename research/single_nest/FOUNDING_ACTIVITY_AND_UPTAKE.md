# Local foraging and crop uptake in the single nest

The user reported a worker lost to energy depletion near day 57 in the
Physics 102 seed-2 continuation. A replay of the actual day-zero compact
save identified worker 10 at day 57.167931331, committed fact 61005. Its
body energy was zero, body water was 41 µg and its crop was empty. At the
day-57 cut there were 87,991 µg carbohydrates in feeder 4 and 4,421 µg
protein, zero carbohydrate and zero water in the nest store. The stocks
belonged to different locations and compartments. Worker 10 registered
501 autonomy decisions and zero moves between day 52 and its death.
Workers 8 and 9 committed 666 and 1,273 moves, respectively, during the
day 52–59 observation window. The local access probe at day 56 found
legal short moves for worker 10 and no direct step to the depot.

Feeder 4 in this profile contains carbohydrate, protein and water. Feeder 5
contains dry protein. Independent surface water and the chamber wick are
separate finite sources. During days 52–59, all 30 collections came from
feeder 4 and none led to a committed recruitment activation. Mixed food
can leave protein in the depot while more sugar and water are in crops.

## Experimental rules

Physics 103 enables short, collision-checked local searches when workers
have an unproductive care review or an idle review with a reason to look.
The search uses local clearance and a seeded tie-break from the worker's
heading. Workers check actual crop capacity and can refill known liquid
sources before the short-term body reserve reaches its critical level.
Finite storage and local hunger, brood and activity constraints still
apply. A returned load can create a local recruitment cue if it contains
enough carbohydrate or protein. The wake and recorded departure response
are separate. A cue encodes a nest handoff position and never a food
destination.

Physics 104 additionally allows a locally sensed return cue to prompt a
paid approach to the handoff. Local food sensing can prioritize a worker's
actual water or carbohydrate shortfall. Pantry feeding can supersede a
repeat trip when the worker can approach and pay for a useful local meal.
Workers defer small discretionary top-ups to a foundress who can already
cover the short-term upkeep budget. Actual transfer still needs contact,
available donor crop and recipient capacity.

Physics 104 integrates uptake from funded crop contents over elapsed
simulation time. The rates and body capacities come from the existing
profile. Eligible larvae can incorporate protein, and adults and larvae
can use carbohydrate and water. The compartment calculation limits the
whole-microgram increment by actual stock, available body capacity and
integrated rate. It keeps fractional credit below one microgram. Body
upkeep is booked at the same cut, and the chunk of sugar available for
sharing remains reserved for adult workers when their body can fund
upkeep. Uptake is settled at authoritative boundaries and readable between
boundaries from the projected physiological state. Positive integrated
transfers have a distinct payload on `PhysiologyUpdated` and independent
full-checkpoint replay verifies the elapsed-time mass. Lipid mobilization,
reproduction opportunities and developmental clocks retain their own
scheduling.

Physics 105 additionally lets an experienced collector start a new
connector from its actual position beside its personally remembered,
locally perceptible berth. Every leg still needs clearance. The liquid
sampling route uses the body's clearance and excludes dry freight. After
a paid sample enters the crop, the worker can return even if the small
sample rounded to water alone. Workers with prior trips can also respond
to a perceived handoff cue. The cue qualifies as an activation only when
it changes the decision to depart.

The comparisons match starting bodies, release rates, resource locations,
hydration budgets and physiological death rules. Physics 103, 104 and
105 use schemas 96, 97 and 98, respectively. Physics 104 and 105 are explicit
experimental options in the live viewer. The death event inspector shows
the recorded physiological trigger and the dead individual's final body
energy, water, tissue protein and crop where supported by the live state.

## Evidence and scope

- Primary *Lasius niger* experiments distinguish sucrose and protein and
  show that the presence of brood affects food choices and recruitment.
  The protected founding profile uses the direction of these effects as
  a qualitative constraint. [Portha et al.,
  How food type and brood influence foraging decisions of Lasius niger
  scouts](https://www.sciencedirect.com/science/article/pii/S0003347204001071)
- Black garden ant recruiters can leave a resource with a partial crop
  load. A full nest, a full crop and an exhausted exterior food source
  are different observable conditions. [Mailleux et al., Food transport
  in ants](https://doi.org/10.1016/j.crvi.2008.10.005)
- Crop-controlled collective intake is a comparative mechanism supported
  in *Camponotus sanctus*. The measurements trace food exchange and crop
  contents. This project's crop-to-body rates are an engineering model.
  [Greenwald et al., Individual crop loads
  provide local control](https://doi.org/10.7554/eLife.31730)

The new quantitative choices are `ENGINEERING_FIXTURE`.

## Measured outcomes

The input audit matched 18 native initial frames across Physics 102–104
for nearby supply with seeds 1, 2, 3, 17 and 29 and absent supply with seed
2. The nearby comparison uses a 25 °C, 80% humidity protected founding
profile with a finite wet wick. The seed-2 continuation reached day 64 in Physics
104 with the foundress and workers 8, 9 and 10 alive. By day 56 worker 10
had made 1,500 actual moves and four successful collections. By day 57
the foundress had received 3,485 µg sugar in oral transfers and the
integrated uptake facts accounted for 3,485 µg of sugar entering her
body. The short archive and compact continuation agreed on the frame
and next event page after restoration. All 292 Release CTest cases and
the three focused live tests passed on Windows. A loopback check loaded
the Physics 104 preview, created a new colony, and paused the Core.

The same world recorded 43 collections from feeder 4 and 43 return cues
by day 56. There were zero new collections through day 64, zero observed
recruitment activations and zero trips to the distant protein feeder in
this cut. At day 58, workers 9 and 10 lacked sugar in their crops and
still had crop room. The refill access query found a remembered local
bearing for both, while the departure check found no current usable
connector. The colony's continuous external supply remains a separate
failure endpoint from the survival of worker 10.

The no-external-food seed-2 control ran through day 730. It produced three
first-cohort adults, zero food collections, and zero adults alive at day
730. The foundress died at 6,352,440,313 ms from energy depletion. The
runner consumed 1,546,547 facts with bounded in-memory compaction and
the final food and soil ledgers balanced.

### Matched day-56 refill experiment

The seed-2 Physics 104 day-56 cut provided the same starting body state,
geometry, supplies, identities and random state for both continuations.
The research fork switches only the declared model treatment and
checkpoint identity. In the first three hours, the liquid-berth
candidate yielded two paid collections and 36 µg of oral carbohydrate
to the foundress. Physics 104 yielded zero collections and 1 µg of oral
carbohydrate in that interval. The earliest positive paid sample
included 39 µg carbohydrate and 58 µg water from feeder 4. Worker 9
resolved a 36 µg carbohydrate and 10 µg water oral transfer to the
foundress at 4,846,040,779 ms.

An early Physics 105 build still kept worker 9 at feeder 4 after small
paid samples rounded to 1 µg of water. From day 56.25 through day 57 it
committed 18 of these samples and 2,124 rejected actions. Its crop held
19 µg carbohydrate and 981 µg water at day 57. The same-window retest
with paid water samples qualifying for return recorded 591 rejected
actions and worker 9 inside the chamber at day 57. The rejection count
includes all committed rejected actions by that worker in the stated cut.

The earlier Physics 105 day-zero run reached a complete day-90 cut. Worker
10 lived past the old energy-depletion event and died from dehydration at
6,419,369,267 ms. The foundress died from energy depletion at
6,799,703,378 ms. The runner counted 1,215 positive collections, all
from feeder 4, and 1,824 µg oral carbohydrate to the foundress in total.
Her oral carbohydrate total was constant from day 56 to death. The run
ended at its wall-clock budget before reaching a complete day-120 cut.
This failure isolates delivery continuity from collection frequency.

With the final return rule, both the foundress and all three first-cohort
workers were alive at day 60 of the matched continuation. Feeder 4 was
still the observed collection source. Local return cues occurred, with
zero committed recruit activations in the day-56 to day-60 window. The
day-zero repeat reached a complete day-57 cut with 185 positive
collections, 30 depot deliveries and 2,925 µg oral carbohydrate plus
210 µg oral water to the foundress. All four adults were alive at that
cut. The day-zero repeat stopped while advancing the next cut after the
wall-clock budget. Stable later founding, collection from distant sources
and year-two emergence remain unevaluated for the final build.

### Preview and compatibility checks

All 292 Windows Release CTest cases and five focused Python live tests
passed on the final build. A day-49 Physics 105 run published 10,285,056
bytes to a disposable SQLite replay archive. The independent Python
reader consumed its canonical prefix, native replay restored the exact
frame, and a split compact continuation matched the uninterrupted
frame. Compact and full restoration both passed the ledger check.

The loopback viewer created and paused a new Physics 105 colony and
loaded three compact saves. The day-zero save is the actual initial
Physics 105 seed-2 frame. The two day-56 saves start the matched Physics
104 and 105 continuation. Full replay is available for a newly started
world with its complete prefix. Compact test saves preserve the
continuation and their bounded event window.

## Reproduction

Build `antworld_m0_live` with the existing Release configuration. To
compare food and individual outcomes with the standard bounded-history
runner, use the same seed and supply in each arm.

```powershell
$core = 'build/m0-live/antworld_m0_live.exe'
py -3 -B -m tools.measure_first_meal --core $core --model chamber-contact-return --seed 2 --supply nearby --days 58 --feeding-continuity --trace-flux --include-water
py -3 -B -m tools.measure_first_meal --core $core --model rate-limited-uptake --seed 2 --supply nearby --days 58 --feeding-continuity --trace-flux --include-water
py -3 -B -m tools.measure_first_meal --core $core --model reachable-refill --seed 2 --supply nearby --days 90 --feeding-continuity --trace-flux --include-water
$env:M0_LIVE_CORE = (Resolve-Path -LiteralPath $core).Path
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_rate_limited_uptake_is_funded_and_restores op0.tests.test_live.LiveTests.test_reachable_refill_archives_idle_care_search
```
