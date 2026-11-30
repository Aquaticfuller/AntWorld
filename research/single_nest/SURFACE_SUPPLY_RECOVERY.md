# Surface traffic and founding supply recovery

## Reproduction

The original seed-2 `nearby` inputs use the same plugged nest, wetted wick,
temperature, humidity and resource releases. The audit reads committed facts
in cursor order, samples state at explicit cuts, validates the native ledgers,
and compacts in memory. A surface crossing requires a committed move across
the surface plane. A foraging program change alone does not count as an exit.
Liquid crop uptake, dry depot delivery, oral transfer and absorption have
separate counters.

| Model from day 0 | Queen sugar received (µg) | Queen sugar absorbed (µg) | Death day and cause |
| --- | ---: | ---: | --- |
| Physics 109 | 6,207 | 6,132 | 93.07138, energy depletion |
| Physics 110 | 3,204 | 3,129 | 82.98336, energy depletion |

Both worlds show a **23.98608-day gap** between oral receipts 83,363
(4,216,524,652 ms, worker 8) and 1,145,999 (6,288,922,217 ms, worker 18).
In between those receipts, workers 8 and 18 each crossed out. Worker 18 was
the only observed new collector and inbound crossing. It collected 400 µg of
carbohydrate, ingested the liquid from its own cargo and reached the queen.
No other worker took new food across the surface boundary during that interval.
The queen ingested 1,275 µg of wick water in those 23.99 days.

At day 49, worker 9 had 828 µg of carbohydrate in its crop at surface cell
(15, 18). It tried to return through (15, 17), occupied by worker 10. Workers
8 and 10 both chose the water source at (15, 18). The terrain and body
geometry admitted each attempted segment in isolation. The live occupancy
check refused those segments. Workers 8, 9 and 10 had no committed move until
the later handoffs and accumulated 207,122 `No legal step` decisions during
the gap. Their respective crop sugar stocks at day 49 were 249, 828 and 765 µg.

The five days before each death had zero food collection, zero inbound
crossings and zero sugar receipts by the queen. Wick intake continued
(275 µg in Physics 109 and 300 µg in Physics 110). The queen still absorbed
some substrate held at the start of each window. The limiting event was
energy depletion. The reference issue is a failed transport and resupply
chain in worlds with exterior food and, at times, sugar already in crops.

## Earlier death under Physics 110

From the day-45 audit boundary, the canonical streams match through fact
1,406,797 after removing only the world identity field. The first difference
is a worker-19 review at
6,702,776,647 ms. At that cut, its remembered berth was visible, the worker
could accept another crop load, and `can_forage` rejected its current stance.
There was no executable refill approach. Physics 109 initiated a legal
repositioning toward the depot. Physics 110's refill preference suppressed
that option on the strength of familiarity alone. Immediately before the
difference both queens had received 3,106 µg of sugar. From the start of
Physics 110's terminal five-day window to the Physics 110 death timestamp,
the Physics 109 queen received 1,523 µg in 116 transfers. The Physics 110
queen received zero. The difference in death times is 10.08802 days.

## Candidate rules

Physics 111 is an opt-in local traffic model (schema 104). After encountering
occupied traffic, an outbound collector considers the remaining legal,
locally sensed first steps and the cues they admit. A return attempt can use
a checked stance within the same cell on the worker's private return trace.
All moves still undergo terrain, anatomy, worker traffic and execution-time
checks. The short-step alternatives are `ENGINEERING_FIXTURE`.

A worker waiting at a familiar refill berth may accept a local depot step
when its present stance is unable to enter a connector and the candidate
stance has a legal departure route. Physics 110's rejection of unproductive
depot movement remains in place for candidates without a verified route.

In an early implementation trial, a seed-2 worker carrying 792 µg of sugar
and 72 µg of water reached the shaft but could not descend its next 0.25 mm.
Worker 10 blocked its anatomical sweep from below. The existing yield search
was tied to the 2 mm oral reach. In this geometry, a separation of 2.25 mm
opened a valid route. The candidate search uses the yielding body's length,
bounded by its existing perception radius. The stepping and handoff events
remain subject to their existing timing, anatomy and resource transactions.

## Matched local evidence

The Physics 109 day-49 cut was restored with unchanged bodies, positions,
resources, and geometry. Over the next three hours the control had no new
queen sugar receipt. Worker 9 returned underground and transferred 67 µg
in the first draft and 82 µg after the body-scale yield change. The split-run and resumed event suffix
are checked by `test_surface_traffic_unblocks_paid_return`.

In the matched shaft cut at day 50, two draft executables yielded no sugar
receipt over three hours. With body-scale yielding, worker 10 twice committed
a successful yield for worker 8. After the first, worker 8 advanced again
at 4,320,222,440 ms. Workers 10 and 8 delivered 47 µg of sugar to the queen
over the same three-hour window. The first yield, first resumed movement,
and actual oral transfer occur in the authoritative cursor sequence.

## Commands and evidence

```powershell
py -3 -B -m tools.trace_foundress_supply --core out/supply-wall-replay/antworld_wall_return.exe --seed 2 --model 109 --stop-ms 8041367176 --save-day 49 --out out/supply-gap-study/reproduce-109
py -3 -B -m tools.trace_foundress_supply --core out/supply-wall-replay/antworld_refill_handoff.exe --seed 2 --model 110 --stop-ms 7169762193 --save-day 49 --out out/supply-gap-study/reproduce-110
```

The replays used executable SHA-256 `ca07cc024dfda7484b1278047993cd84f982901a444e6e8a948451efbb9a4cfb`
and `7f32b8986786e901038a8007c180230a93f3cde2b31ef2bdd189568e3232ad92`,
respectively. `out/supply-gap-study` contains local aggregate receipts and a
small number of compact replay boundaries. No full event archive was written.

## Shaft and wick follow-up

An additional Physics 111 control reached day 730 for seed 1. Its queen died
of energy depletion on day 85.44578. At day 60, worker 8 had 810 µg of
sugar in its crop and was waiting inside the shaft. A read-only route query
found a legal step toward the chamber floor, but the still-active connector
required its own blocked waypoint. A second worker was waiting farther up.

Physics 112 allows a blocked liquid collector already inside the chamber to
finish its connector at a locally visible berth when the carried crop is
payable and a supported descent is available. The existing scheduled worker
movement then executes the descent, and gift transactions still require the
ordinary mouth contact. A food load held outside the crop keeps its normal
delivery obligation. The historical Nest contact decision anchors the
observed connector end in replay.

The same seed-1 day-60 cut resumed transport. Fact 435,039 records worker
8 selecting the chamber berth. Over three hours the queen received 296 µg
of sugar and 58 µg of water in oral transfers. Worker 9 made the first gift
at 5,189,380,960 ms. The control's last sugar receipt was on day 59.00808.

A different Physics 111 seed-2 cut at day 70 had 74 µg of body water,
1,500,000 µg in the nearby wick, and 50 µg of crop water in worker 8. The
foundress could see the wick but a read-only planner could not find a
legal approach with the actual worker placements. In a scratch geometry
probe, excluding worker 10 made the route solvable. A larger search budget
alone and unilateral candidate yields did not solve the occupied route.
This control queen subsequently died of dehydration at day 71.23333.

Physics 112 also allows a worker that can perceive a thirsty queen to draw
up to one existing sip as an available gift, subject to crop room and its
own water reserve. The same wick, contact checks, debit and uptake rules
apply. The existing joint oral route search can evaluate a hypothetical
sidestep without moving any third party or establishing contact.

From the matched seed-2 day-70 cut, worker 9 ingested a paid wick dose at
6,048,607,927 ms and worker 10 at 6,048,957,043 ms. Subsequent movement
opened a route for the queen, whose first direct intake occurred at
6,049,366,100 ms. Over six hours she absorbed 168 µg of sugar and retained
143 µg of water (50 µg direct and 93 µg oral). Her body water reached
202 µg. The old stationary cut delivered neither ingredient.

## Liquid carriers and competing movement decisions

The cold Physics 112 seed-2 run stopped giving the queen sugar at
4,665,655,142 ms. Worker 8 subsequently picked up a paid liquid load and
held 861 µg of carbohydrate in its crop. At day 55 it was on the surface at
(-5, 1, 0) mm, trying to reach the entrance at (-0.25, 1, 1.75) mm. Workers
9 and 10 both blocked the sweep. Terrain clearance and anatomy passed in
isolation. The entrance yield rule had recognized external freight. Physics
113 also recognizes a returning forager with a payable liquid crop.

Worker 9 was 6.0104 mm from the carrier's body center. Its own perception
radius was 6 mm, and a visible body segment was within that radius from its
mouth. The bounded spatial query now admits body-center candidates beyond the
radius only when a body segment passes the actual range and visibility tests.
Both blockers committed checked sidesteps. Worker 8 later gave the first
queen meal at 4,754,432,231 ms. The matched Physics 113 cut recorded 310 µg
of oral sugar and 33 µg of oral water in three hours, with 128 µg of sugar
absorbed and 30 µg of water retained.

The same replay exposed an alternating movement loop in worker 10. At
4,752,965,873 ms it reached the floor at (-0.5, -4, 2.5) mm. Its next
refill approach moved up to (-0.5, -3, 2.5) mm. At the wall stance the next
local step could reach a legal connector, but the descent rule ran first.
The worker repeatedly traversed the same floor and wall positions in about
0.23 seconds of simulated time. It was still carrying 89 µg of sugar. This
was an ordering conflict between two actual movements.

Physics 114 permits a refill departure to take priority over the descent
only when the worker is pursuing an already eligible refill and either owns
a usable departure from its current stance or has a checked step to one.
In-progress return handoffs and actual intake retain their priority. The
worker must still commit each move and acquire any new food or water at
the source. The candidate uses its own remembered berth and reveals no
remote food or recipient coordinates.

| Matched seed-2 day-55 cut, next three hours | Physics 112 | Physics 113 | Physics 114 |
| --- | ---: | ---: | ---: |
| Queen oral sugar (µg) | 0 | 310 | 305 |
| Queen oral water (µg) | 0 | 33 | 32 |
| New committed facts | — | 35,666 | 6,504 |
| Elapsed time on the local machine (s) | — | 584.7 | 22.0 |

The elapsed times include uncontrolled host load and serve as diagnostic
measurements. The number of committed actions changed with the behavior.
The Physics 114 run recorded a paid water pickup by worker 10 at
4,753,030,996 ms and the first queen sugar receipt from worker 9 at
4,754,074,010 ms. The resource ledger check succeeded. Both interventions
operate on existing resources and preserve death rules.

The compact regression at `evidence/SEED2_REFILL_WALL_CUT.awstate.gz`
contains the state at day 55 plus 15 minutes, with the original pending
actions and recent history. Its uncompressed SHA-256 is
`ee93892e04c91ff0fca1ba280ba909271dddf27bb413e298a2fd7503f149e8d2`.
The live regression compares the original oscillation with a matched policy
fork. It checks the surface crossing, paid water pickup, unchanged introduced
mass, and identical committed suffix and frame after a compact restart.

```powershell
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_checked_refill_departure_breaks_wall_floor_cycle
```

## Competition between drinking and yielding

Cold Physics 113 seed 2 received 7,022 µg of oral carbohydrate by day 70.
Its last queen meal was at day 67.76259. At day 70, the queen was down to
70 µg of body water and the wick contained 1,499,999 µg. A route to the
wick existed from her actual pose. Before her reviews at 6,048,587,948 ms,
6,052,457,948 ms and 6,072,365,948 ms that route remained available. The
separate carrier-yield request suppressed the wick route. The next rule
selected solicitation of worker 10, so the queen performed neither move.
The visits completed with no observed water intake. The queen died of
dehydration at 6,148,800,000 ms, day 71.16667. Cold Physics 114 also showed
the same loss of intake and queen death before day 73.

Physics 115 considers the queen's own wick path even when an incoming
carrier has triggered a yield. A real water shortfall, a sensed existing
water site, a checked route and the debit at mouth contact still apply.
The control fork from day 70 ended the next six hours at 55 µg of body
water. The candidate committed six queen moves, debited and drank three
25 µg doses, and reached 130 µg of body water. The first debit followed her
first reviewed path at 6,048,588,628 ms. The compact restore produced the
same frame and fact suffix. There were zero new queen sugar receipts in
that six-hour window under all three policies.

The test fixture `evidence/SEED2_WICK_PRIORITY_CUT.awstate.gz` has
uncompressed SHA-256 `9c3cb0228a7da8630bf246d6c1ffca594af62b2443d2a1cc3b63631588ff8f89`.
The worker wick debit is included in the stock check alongside the queen's
three doses. The suspended donor could still fail to supply sugar later.

## Loaded donor on the floor

The matched Physics 115 extension from day 70 was alive by day 77, with
275 µg of paid queen wick intake and 1,345 µg of new oral sugar. Sugar
first resumed at day 73.40350. At day 73, worker 8 had 797 µg of payable
sugar and had already crossed the entrance. It remained at cursor 4/35
on its own returning connector. Its next 0.25 mm movement failed the
traffic check. It was on the chamber floor with a checked local feeding
route, 2.15058 mm from the depot. That exceeded the original contact
radius by 0.15058 mm. The descent fallback found no step because the
worker was already on the floor.

Physics 116 may finish the occupied connector from that existing stance
within the established handoff envelope. The new route must be on the
floor with a locally signaled, payable queen meal and an admissible mouth
approach. The worker continues through the ordinary single-writer care and
transfer transactions. Clearing the berth alone records no material transfer.

From the same day-73 cut, Physics 115 logged 360 blocked decisions for
worker 8 in three hours and zero queen meals. Physics 116 accepted the
checked handoff at 6,307,215,233 ms. Worker 9 made the first actual gift at
6,308,777,629 ms. The queen received 311 µg of sugar and 25 µg of water in
six real mouth transfers, with 129 µg of sugar absorbed by the endpoint.
The donor identity matters here: the released worker changed traffic and
worker 9 completed the meals. The introduced mass matched the control,
the ledgers passed, and the compact restart reproduced the exact suffix.

The Physics 116 continuation from that cut reached day 85 with the queen
alive. The twelve-day matched window recorded 315 sugar transfers, 3,830 µg
of sugar received, 3,658 µg absorbed and 835 µg recorded in water-uptake events.
The longest observed interval between two sugar receipts was 1.96975 hours.
The queen had 190 µg of body water at day 85. This window starts at an
observed day-73 state. The separate cold run starts from day zero.

The short regression uses `evidence/SEED2_FLOOR_BERTH_CUT.awstate.gz`, with
uncompressed SHA-256 `40affb5406687b81eeb9b93e322b260444c2b7a18d235817299c665e0e4e2997`.

## Consistent chamber floor destination

The day-52 Physics 116 seed-1 run exposed a second chamber transition loop.
Worker 10 had 836 µg of crop sugar at 4,500,232,000 ms. Its descent search
returned the opposite step from each of two wall poses with center heights
of −3.50 and −3.75 mm. Each replan required another 0.50 mm drop from the
current height. The two legal steps repeated every 27 ms with no progress
toward a floor stance. One ten-second observation contained 370 moves and
4,810 total facts. This route search took the day-52 segment beyond the
earlier ten-day window's 1,800 second watchdog.

Physics 117 (`stable-chamber-floor`, schema 110) searches for the nearest
floor-supported stance in paid legs at or below the established chamber
berth height. The objective stays fixed as the first leg completes. Search
and execution retain the existing local visibility, body sweep, attachment,
load, traffic, and resource checks. The original Physics 116 behavior is
retained for its saves.

At the same saved cut, Physics 116 alternated 19 times in 500 ms. Physics
117 completed the in-flight movement, then took two checked legs to the
floor. It reached −4.00 mm after 67 ms. In the next three hours, worker 9
and the colony resumed paid provisioning. The queen received 45 µg sugar
and 7 µg water by mouth and absorbed 37 µg sugar. The ledgers balanced. A
restart after one minute preserved the final frame and canonical suffix.
The regression input `evidence/SEED1_FLOOR_TRANSITION_CUT.awstate.gz` expands
to SHA-256 `139b44efc12b80cdc2559b3d4f06d918d418296085d00af2dcd2ecdd8da12226`.

## Completing an admitted oral transfer

The cold Physics 116 seed-2 trajectory lost its water supply on day
81.92605 and received its last sugar on day 82.05789. At day 84 the queen
had 80 µg of body water, the chamber wick held 1,499,900 µg of water, and
worker 18 held 355 µg of crop sugar. The queen died of dehydration at
7,372,800,000 ms on day 85.33333. The postmortem trajectory preserves the
eight eclosions observed before day 86.

In the day-84 cut, worker 18 moved 0.50 mm to oral contact and selected a
transfer at 7,257,633,927 ms. The existing handling interval was 2,000 ms.
An autonomy review one millisecond later replaced the outstanding transfer
with a depot approach. The worker moved straight back. It repeated this
sequence six times in the first hour. Both Physics 116 and Physics 117
delivered zero sugar and zero water to the queen over the first six hours
of this cut.

Physics 118 (`complete-oral-offer`, schema 111) preserves an adult donor's
scheduled transfer while both ants still meet the existing contact test.
The transfer resolves at its original time. The existing payment, demand,
capacity and lifecycle checks still determine the outcome. If contact no
longer holds at the review, the ordinary policy can run. No new scheduled
event fields or donor reserves are needed.

In the day-84 comparison, the new policy sent 100, 100 and 79 µg of crop
sugar from worker 18 to the queen within ten minutes. The matched control
sent zero. The resumed cut 73 ms into the first handling interval produced
the same later frame and canonical facts as uninterrupted progression.
The conserved input is `evidence/SEED2_ORAL_OFFER_CUT.awstate.gz`, with
uncompressed SHA-256 `972a00549e844624480d8ae34a75790a5ce3d656769faa6654f1310a3a74ea79`.
Across the longer matched continuation, 88 transfers delivered 667 µg of
sugar and the queen absorbed 486 µg. She retained no new water and still
died of dehydration at 7,372,800,000 ms, the same time as the control. The
three-day diagnostic reached day 86 before its wall-time budget expired.
This isolates a remaining supply problem after successful sugar feeding.

## Local water demand and actual wick delivery

The day-84 foundress faced away from the original wick. The mouth of
worker 9 was roughly 8.5 mm from hers, outside the existing 6 mm sensory
range. It was close to the wick and to a visible part of the foundress's
body. Its own reserves covered near-term water needs. Physics 118 offered
no wick approach for this worker at that cut.

Physics 119 (`sensed-wick-demand`, schema 112) allows the existing limited
water-fetch response to use a visible anatomical lobe inside the same
sensing radius. This is an `ENGINEERING_FIXTURE` for a local cue. A
separate movement, mouth contact, funded sip and lawful gift still have to
occur. The model retains the same external supply, initial wick inventory,
physiology and death rules. No water enters a recipient from sensing alone.

Worker 9 made a checked approach and withdrew 25 µg from source 3 after
15.779 seconds. In the first two hours, workers took 268 µg from the
existing wick. Initially, all queen oral transfers still contained sugar
alone. Worker 10 later took wick water and committed a transfer of 42 µg
sugar and 12 µg water to the queen at 7,288,378,825 ms, about 8.55 hours
after the cut. Her physiology later recorded water uptake. At day 85.375
she remained alive with 119 µg of body water, past the
matched dehydration at day 85.33333. The worker withdrawal totals include
their own retained water, crop balances and later exchanges.
Through day 86 the queen received 856 µg sugar and retained 165 µg water
since the cut. Her body held 125 µg water at that boundary. Worker wick
withdrawals totaled 3,805 µg. The source ledger debited the full amount.

The compact cut from the previous section also regenerates this contrast.
After expanding it under `out/`, run the same day-84 input with models
118 and 119 using `tools.measure_supply_cycle --matched-cut`.
The unit test checks the funded wick debit and recovery during the approach.

## Route-search efficiency

Two derived bounded caches reuse exhausted nearby connector searches and
local mouth approaches. Keys include the exact geometry edits, participating
poses, physical loads and reserved destinations used by the query. Forecast
sidestep probes still evaluate their own hypothetical geometry. Both caches
live in memory. Scheduled actions still recheck live clearance.
The Physics 114 seed-2 day-50 cut advanced six hours in 1.86 s before the
mouth-route cache and 1.49 s with it during a diagnostic replay. Both used
the same terminal frame SHA-256 `87456deba682fb115bb45b4e7dc19d27dc5ebce2f11871fdcac67adcf6ff0139`
and the same 3,545 canonical facts. The timing was diagnostic under ordinary
host load.

The terrain cache reuses the same checked static steps while individual
clearance, visibility and reservation checks run on current state. In a
six-hour Physics 116 replay at day 80, it reduced diagnostic wall time from
25.77 to 19.01 seconds, with all 10,772 facts and the final frame identical.
The shorter seed-3 comparison preserved 2,134 facts and its final frame.
The final build includes the coordinate bit patterns in its cache keys.
The day-80 comparison again reproduced the same frame and 10,772 facts.
Each trial checked a one-hour terminal frame and fact suffix at its own
saved boundary before continuing with the optimized executable.

The same exact-pose key now also reuses founder wick approaches, including
the result of a search with no reachable stance. This cache is bounded to
eight entries. It includes the wick coordinate, the geometry edits, all
adult poses and reserved destinations. The Physics 119 day-84 six-hour
check measured 84.41 seconds before this cache and 60.88 seconds after it.
The final frame and all 3,721 facts matched byte for byte. These timings
describe a diagnostic replay under ordinary workloads.

The floor planner now also retains up to 16,384 exact static terrain
checks per world. It keeps terrain, body shape and support results in
memory. Candidate order, local reach and live traffic checks still run
on the current state. The independent six-hour check measured 62.78
seconds with the prior build and 31.05 seconds with this build. The final
frame and all 3,721 fact bytes matched. Seeds 1, 2, 17 and 29 each matched
the next hour of facts and state before resuming with the newer binary.

## Compact long-run protocol and interim control

The paired panel uses software seeds 1, 2, 3, 17 and 29, the original
25 °C and 80% RH fixture, sheltered mineral substrate, a plugged founding
chamber, the established wet wick, and the same `nearby` finite 730-day
supply schedule. Each saved boundary is loaded immediately and checked
against the terminal frame and resource ledgers. The current compact save
and its receipt replace the previous slot after successful validation.
Fact projections and checks run in memory.

The cold Physics 112 seed-2 control completed day 730. The queen died of
energy depletion at 7,123,144,812 ms (day 82.44381) after her last sugar
receipt on day 54.00064. She absorbed 2,919 µg of sugar and retained 1,800 µg
of water. Nine workers eclosed across year one, zero in year two, and one
remained alive on day 730. The verified final continuation is 459,614 bytes.
The absent-exterior-supply Physics 112 comparison also completed day 730.
It recorded 0 µg of queen sugar intake, 825 µg of water retained, a queen
energy death on day 73.52361 and zero workers alive on day 730. The original
wick remained in that negative control.

The cold Physics 119 seed-3 run completed day 730. The queen received her
last sugar at 5,303,794,948 ms on day 61.38652. She received water through
day 88.13334 and died of energy depletion on day 88.34725 after 26.96074
days without sugar. Nine workers emerged in year one. None emerged in
year two and no adults remained at day 730. The 379,730-byte final
continuation has SHA-256
`fc90b821f7933ab56a636730c62c554db6fa47bcc25fa964d4b970606f33fb48`.
The terminal receipt is `out/supply-gap-study/panel-119/seed-3/receipt.json`.
A fresh replay to the pre-loss period is separated from this frozen outcome.

Each cold Physics 119 case starts from day zero. The following command runs
or resumes seed 2 with the original fixture and two-day continuation slots.
The local case directory holds the current receipt and snapshot. A case
that still names the earlier build takes `--previous-core` with that
exact binary before resuming.

```powershell
py -3 -B -m tools.measure_supply_cycle --core out/supply-gap-study/antworld_sensed_terrain.exe --model 119 --seed 2 --supply nearby --days 730 --seconds 1800 --segment-days 2 --resume-dir out/supply-gap-study/panel-119/seed-2
```

## Local verification

- Windows Release passed all 293 CTests at Physics 114. Physics 116 passed
  all ten `ECO_CLOSURE_` CTests and the five targeted live Python tests.
- The optimized Physics 116 Release build passed 292 of 293 tests on the
  concurrent run. `FND_IF_BOUNDARY_COLONY` reached its 180-second timeout.
  The same test passed separately in 17.90 seconds at the original timeout.
- The subsequent Physics 117 and Physics 119 Release suites each passed all
  293 CTests. Seven targeted Python replay tests passed on the Physics 119
  build with the wick query cache. They include the oral transfer and wick
  regressions with exact compact recovery at in-progress action boundaries.
- A Physics 116 day-one archive and compact save both resumed the same
  frame and canonical fact page through day two.
- Debug with AddressSanitizer and UndefinedBehaviorSanitizer passed all ten
  ecological CTests. The three native matched windows also produced exact
  frame and canonical suffix bytes in Release and in the instrumented build.
  The Python harness reported Windows sharing violations during temporary
  directory cleanup in two instrumented tests. The separate native replay
  completed on all three cuts.
- The repeated release suite had left 3,772,406,488 bytes of generated
  test output under `build/m0-live/test-output`. That directory and temporary
  profiling and sanitizer builds were cleared after the checks. The local
  trial panel uses compact checkpoints and receipts.

## Seed 3 surface queue after the last sugar meal

The day-60 to day-64 Physics 119 replay reproduced the last oral receipt
at 5,303,794,948 ms. Worker 10 left the chamber again about one hour
later. The same four-day window logged no further collection or return
after its last exit. At the day-62 cut, workers 8, 9, 10, 11 and 12 each
made ten decisions marked `No legal step` in five minutes. The original
sugar source held 89,320 µg of carbohydrate, and workers 8, 9, 10 and 11
had 385, 850, 237 and 816 µg in their crops.

A read-only sweep check found that worker 10 already stood at its own
entrance. All four surface step destinations were occupied along their
sweeps. Its next step down was clear of both terrain and other adults.
The existing blocked-feeder return condition only ran for a selected
food-approach move. The filtered decision for this worker was already
`Rest`, so the earlier rule skipped its usable return path.

Physics 120 (`blocked-surface-retreat`, schema 113) admits the worker's
existing return trace in that narrow case. The worker has to be at its
own entrance, have an externally unloaded, payable sugar crop from a
previous collection and pass both terrain and live body checks. The
worker still walks the entire connector and completes oral transfers
through the regular contact transaction. With the same day-62 cut,
worker 10 first moved downward after 28.352 seconds. It delivered
100 and 93 µg within one hour. By day 64 the queen had received and
absorbed 234 µg of sugar, and had ingested 125 µg of water from the
original wick. The Physics 119 comparison delivered no sugar over that
interval. The Physics 120 replay did not record a new harvest over
those two days, so the residual crop delivery alone is not a sustained
supply result.

The remaining surface queue at day 64 comprised multiple reciprocal
blockers. Worker 8's entrance sweep hit worker 9. Worker 9's sweep hit
worker 11. Worker 11 had a legal sidestep that would clear a nearby
loaded worker's route, but its own pending return excluded it from the
existing surface-yield rule.

The committed replay source is
`evidence/SEED3_SURFACE_LOCK_CUT.awstate.gz`. The decompressed Physics 119
snapshot SHA-256 is
`53007f0bbf7ba7ab7f3cf8040deed4c7405739889e9cdd4548295a7a897bcb4a`.
The audit with unchanged Physics 119 semantics is
`out/supply-gap-study/seed3-loss-checked/audit.json`. The matched
Physics 120 output is `out/supply-gap-study/seed3-matched-retreat-checked.jsonl`.

## Compact restoration at a need deadline

The first hourly seed-3 audit stopped at 5,414,400,000 ms with
`invalid execution watermark`. The queen's scheduled thirst notification
executed in the Environment phase and rescheduled its next deadline.
Canonical cursor 502,756 did not change. The last committed fact was at
5,414,396,737 ms. The old reader required a fact to share the current
execution timestamp, which rejected a writer-produced compact file at a
valid quiet boundary.

The reader now admits a scheduled Environment watermark for the local
need-timer models when the last fact precedes that boundary. It still
checks the executed count, exact timestamp, sequence bounds, retained
fact ordering and the future queue against the same watermark. No
checkpoint layout, fact, queue ordering or model configuration was
changed. The live regression compares the same frame and fact suffix
after a compact restart at the formerly rejected timestamp.

## Local yielding by incoming surface carriers

Physics 121 (`return-lane-yield`, schema 114) allows an incoming carrier
to take an existing in-cell yield step when its own entrance is blocked.
It must still be on the surface, off the first segment of its connector,
and within local sensory range of a blocked nestmate. The candidate must
clear that nestmate's swept corridor and pass the normal body and terrain
checks. A liquid donor's actual payable crop can justify yielding even
when that liquid remained from a previous trip. The action retains the
connector cursor and cargo. It cannot interrupt a scheduled crop meal or
move an occupied connector segment. A normal move event records the
sidestep. Pending steps restore only when they match the existing bounded
in-cell step set and the retained return state.

At the same day-64 cut the Physics 120 control recorded no worker moves
in five minutes. In Physics 121, worker 9 moved from (2, 1, 1.75) mm to
(4, 1, 1.75) mm. Workers 8 and 11 advanced from the surface into their
existing connectors. The candidate's frame at the end of that short
window had SHA-256
`047c693bfa483c635229d42720fd577251390aa4459061ff2f66c6c251d43fbe`.
The regression reconstructs the cut from the day-62 fixture, verifies
the control, and compares the same state and canonical suffix across a
mid-step restart. The first regression execution detected a loader that
treated the pending sidestep as a connector step. The checkpoint reader
was corrected and the regression passed on the subsequent build.

The same day-64 treatment reached day 67. The queen received and absorbed
340 µg of sugar in eight real oral transfers, and retained 175 µg of water
from the existing wick. No harvest took place in this three-day window.
The result identifies successful ingress and payment of already collected
sugar from the later cut. It leaves renewable supply unmeasured there.
The receipt is `out/supply-gap-study/seed3-day64-sustained-lane.jsonl`.

Applying the Physics 121 treatment earlier, at the day-62 cut, also
restored fresh collection. From day 62 to day 65 five bouts collected
from the mixed source, two from the dry protein source and three from
the separate water source. Workers ingested 641 µg carbohydrate and
959 µg water from the mixed cargo, as well as 201 µg of water from the
separate source. The queen received 1,043 µg carbohydrate and absorbed
879 µg. She retained 175 µg water, including 75 µg directly from the
wick. Two distinct recruited trips completed physical pickup and
delivery, with 279 µg and 25 µg of protein deposited respectively.
The complete matched receipt is `out/supply-gap-study/seed3-matched-lane.jsonl`.
Its final frame SHA-256 is
`e71b973d89fdd5a066bafa4b8e826db04c1319da5376dadecd5ad6da041d609d`.
These three-day results establish a reopened collection and supply
chain from that cut. Persistent supply and year-two emergence require
the cold panel.

## Additional runtime attribution

A native host-only profile advanced six simulated hours from the
Physics 119 seed-2 day-104 checkpoint. It recorded 10,831 facts in
205.10 seconds. Policy took 184.85 exclusive seconds across 201 calls.
The separately timed spatial-validation entry point accounted for
4.23 seconds across 3,382,175 calls. Anatomy and terrain queries nested
inside policy are not all attributed to that separate entry point.
Scheduler operations and fact creation accounted for 0.005 and 0.040
exclusive seconds. The sampled window was advanced in memory. The
numbers attribute this dense window and do not establish a controlled
performance gate.

The first expensive autonomy wake in the replay was worker 23 at
8,986,048,941 ms. The read-only chamber-floor search reproduced its
failed route in 765.98 ms. The contact, wick-yield and offer queries at
that cut took less than 0.02 ms each. The stable floor search now stops
once its existing pose budget excludes all possible new entries. It
also skips candidates whose possible arrival headings have already
been admitted at the same or a shorter depth. The geometric checks and
ordering for every candidate that can be selected stay the same.

The six-hour day-104 comparison produced the same 10,831 facts and
terminal frame. The previous build took 202.714 seconds. The pruned
search took 76.706 seconds. A separate general sweep-cache candidate
produced the same bytes but took 325.068 seconds, so it was removed.
The run with an actual soil edit also matched state and fact bytes with
that rejected candidate. The timed comparison is diagnostic and was
made on the same input and work, without controlled host admission.
It preserves the historical performance decisions.

Receipts are under `out/supply-gap-study/seed2-active-bench/`.
The pruned build is
`out/supply-gap-study/antworld_supply_release.exe` (SHA-256
`fd0dfc45cc292938cb8edb2e78060be3d42fbcc599d8421e503f63dea4842fe7`).
The panel uses a one-hour byte and canonical-fact comparison with the
original executable before each change of native build within a model.

## Worker occupying the wetted wick

The Physics 121 seed-17 queen died at 8,196,480,000 ms (day 94.86667),
with the same death event as Physics 119. At the day-94 checkpoint
she had 52 µg of body water and no water in her crop. The wick still
held 1,499,031 µg. Her wick probe could see the source but could not
find a legal first step. Worker 14 stood at the wick and could offer
12 µg of water through the ordinary oral rules, but the mouths could
not meet. The worker took 21 individual one-microgram wick sips in the
day-94 to day-95 replay. The queen received no food or water in that
window. The 21 sips are actual source debits.

The read-only pose probe measured 6.55537 mm from worker 14's mouth
to the queen's mouth. The current local sensory radius is 6 mm. The
worker could sense a nearer body segment. Checking actual candidate
sweeps identified two legal sidesteps that would open the original
wick route. The ordinary yield rule considered only the distant mouth.
In addition, the worker could stay at the wick taking the auxiliary
sips while the queen lacked a usable approach.

The first trial suppressed the auxiliary sip but also failed to execute
the sidestep. A later decision pass could replace the verified move with
a provisional oral approach, which then failed its own start check.
That trial still produced the same dehydration time. Its receipt is
`seed17-matched-wick-lane.jsonl`.

Physics 122 (`wick-lane-yield`, schema 115) uses the existing visible-body
cue for a worker occupying the wick's mouth-access area. The worker can
choose a verified sidestep ahead of an auxiliary sip when its own water
is sufficient. The decision keeps that move through the subsequent
discretionary offer and recruitment passes. Active care and movement
retain their existing ownership. The queen still walks the route and
debits the wick when her mouth reaches it.

In the corrected replay worker 14 moved 0.9723 mm at 8,121,767,300 ms.
The queen then made seven legal movements and debited 25 µg from
source 3 at 8,121,942,802 ms (fact 948874). Physics 121 recorded no queen
wick debit in the paired first hour. The corrected re-run ended alive
on day 96, with 854 µg of orally received carbohydrate, 678 µg of
absorbed carbohydrate, and 271 µg of retained water. That water included
75 µg from the wick and 196 µg through worker transfers. The surface
record also includes 20 actual departures, twelve mixed food collections,
three and one water collections at the two independent sources, five
protein collections and five recruitment activations. A compact save
inside the first sidestep reproduced the state and facts through one hour.
The full two-day receipt is `seed17-wick-priority-replay.jsonl`.

The day-94 checkpoint, the control replay and the read-only sweep
attribution are retained under `out/supply-gap-study/` in
`seed17-121-prior-death-boundary/`, `seed17-121-terminal-hours/` and
`seed17-wick-lane.txt`.

## Exact occupancy-search follow-up

The floor search now resolves the arrival heading and checks the
existing pose admission rule before testing peer occupancy. Previously
it performed the more expensive sweep for poses it would discard even
if clear. The path ordering, clearance rules and visit budget are the
same. The original ordered pose table is retained.

With the seed-2 day-104 Physics 119 compact frame and a three-hour
advance, the measured host time was 44.535 seconds before the change
and 14.856 seconds after it. The terminal frame SHA-256 was
`9f6344e37c295069ac864de8aebf331ae33c9d6b29c2053ecc8e87a10487e2ec` in
both runs. All 6,266 canonical facts matched, with SHA-256
`b3dd9167ef7c01ba42e35b8e527a77821c086945f289091d47b9c73783cf2860`.
This is a case-specific runtime comparison on the existing host.
Transition receipts also compare one hour of canonical facts and the
terminal frame before continuing each affected trajectory.

## Completed 730-day controls

| Physics | Seed | Exterior supply | Queen outcome | Total worker emergences | Year-two emergences | Live workers at day 730 |
| --- | --- | --- | --- | ---: | ---: | ---: |
| 112 | 2 | Nearby | Energy depleted on day 82.44381 | 9 | 0 | 1 |
| 112 | 2 | Absent | Energy depleted on day 73.52361 | 3 | 0 | 0 |
| 119 | 3 | Nearby | Energy depleted on day 88.34725 | 9 | 0 | 0 |
| 119 | 17 | Nearby | Dehydration on day 94.86667 | 9 | 0 | 5 |
| 121 | 17 | Nearby | Dehydration on day 94.86667 | 9 | 0 | 5 |
| 122 | 2 | Absent | Energy depleted on day 73.52361 | 3 | 0 | 0 |
| 123 | 1 | Nearby | Energy depleted on day 144.66524 | 8 | 0 | 2 |
| 123 | 2 | Nearby | Energy depleted on day 146.30290 | 9 | 0 | 3 |
| 123 | 3 | Nearby | Dehydration on day 101.73333 | 10 | 0 | 3 |
| 123 | 17 | Nearby | Dehydration on day 132.48333 | 12 | 0 | 1 |
| 123 | 29 | Nearby | Energy depleted on day 249.21346 | 14 | 0 | 2 |

The absent exterior treatment retains the original wet wick. The
Physics 122 queen in that control absorbed no carbohydrate and retained
825 µg of water from the wick before she died. The final compact save
was 404,757 bytes, SHA-256
`a185b463936b37789d28355e651d89bd9c950cf50852551d59b9a8165bc68be2`.
Surviving workers in the older negative results were counted separately
from actual stage transitions in the second year.

The nearby-supply panel runs seeds 1, 2, 3, 17 and 29 from a single
foundress with the same pre-existing inputs. Each case retains one
compact continuation and a receipt. The receipt reports year-two
emergences as unobserved until the run enters the second year. To
reproduce a new seed-2 case from the current live binary:

```powershell
python -B -m tools.measure_supply_cycle --model 122 --seed 2 --days 730 --step-hours 12 --seconds 1750 --segment-days 2 --resume-dir out/supply-cycle-122/seed-2
```

## Local engineering verification

The Windows Release Core used for current continuations has SHA-256
`287f3132104f60b34efaee4760f0535276670b6226b23d7b626e45e3cdde1d80`.
The same binary is installed as `out/m0-live-bin/antworld_m0_live_v67.exe`.
It offers Physics 122 under Wet wick access in the experimental model
selector. Existing save versions retain their own behavior.

- Release CTest completed 293 of 293 cases on this source.
  An earlier four-way run of the previous build recorded a
  `FND_IF_BOUNDARY_COLONY` timeout at 180.13 seconds. Its isolated
  repeat passed in 94.77 seconds. It passed in 141.37 seconds in the
  final two-way suite. The timeout remains part of the verification
  record.
- Six targeted live tests passed on the final Release binary,
  including the paid chamber delivery, quiet need timer, incoming
  surface queue and wick occupancy cuts.
- The Debug build with ASan and UBSan passed ten native ecological
  closure tests and the paired seed-17 wick occupancy regression.
- In the Physics 122 early-world check, SQLite and compact restores
  both reproduced the terminal state and the 41 intervening
  canonical facts. The late wick test also restored an in-progress
  move and checked the source debit, body water and native ledgers.

Test build and intermediate database files were removed after
verification. The local exploration keeps compact states, short
receipts and hashes. A full durable history is not required to
continue these cases.

## Facing the wick in a crowded chamber

The cold Physics 121 and 122 seed-29 runs both reproduced the
dehydration death at 5,217,120,000 ms (day 60.38333). Worker 21's
last oral gift supplied 11 µg of carbohydrate and 1 µg of water at
4,939,858,267 ms. Both components ceased reaching the foundress for
the remaining 3.209 days. Workers still crossed the entrance,
collected external food and water, and drank from the original wick.
The last-five-days receipt is
`out/supply-gap-study/seed29-121-terminal-audit/audit.json`.

At the day-59 cut the queen had 83 µg of body water, no crop water,
and 1,253,244,263 nJ. The wick held 1,498,949 µg. The queen faced
the wall along negative Z. Her mouth was 8.76 mm from the wick.
The existing wick approach held her original heading for a short
lateral step. The read-only sweep probe found that a 62.5 µm step
along positive Z could instead execute an ordinary legal turn.
The new orientation brought her mouth into reach. The alternative
worker-sidestep probes found no single clearing stance at this cut.

Physics 123 (`wick-facing-recovery`, schema 116) tries that checked
one-leg turn when the usual wick route cannot produce a step. The
existing depot approach owns the move and uses an empty route
continuation budget to retain the turn. After it completes, the
ordinary mouth check and wick transaction debit the real source.
The checkpoint reader computes the turn duration using the available
caste and route budget, then verifies the founder ID after loading
the founding profile. This preserves an in-progress turn through a
compact save.

A previous prototype used a queen resting-site move and the
checkpoint reader rejected that action. The first depot migration
then rejected the saved duration because the founding profile was
read after the care row. The paired two-hour regression now restores
one millisecond before the move completes and reproduces the final
frame and canonical facts. It also checks that the source stock
equals the initial stock minus the actual wick debits.

The day-59 replay committed the 62.5 µm turn and a 25 µg wick debit
at 5,098,842,435 ms. Worker 9 then paid a gift containing 91 µg of
carbohydrate and 9 µg of water at 5,099,798,075 ms. The three-day
comparison left the queen alive at day 62. She absorbed 970 µg of
carbohydrate and retained 300 µg of water, including 50 µg drawn
directly from the wick. The fixture is
`evidence/SEED29_WICK_TURN_CUT.awstate.gz` and the replay receipt is
`out/supply-gap-study/seed29-matched-wick-turn-verified.jsonl`.

Initial ant state, soil geometry, surface geometry, source quantities,
introduced mass and stored mass were compared for the original
seed-2 supply fixture across Physics 109, 110, 119, 121 and 122.
The initial conditions matched, including 25 °C, 80% relative
humidity and the same physiological water loss and brood clocks.

The Physics 123 Release executable SHA-256 is
`5c53566915aa8abf7dd864564613183440dc01f9d571448bff76d914163304a5`.
All 293 native tests passed. Ten native ecological closure tests and
the in-progress wick turn recovery test passed under Debug ASan and
UBSan. A separate day-1 SQLite and compact save check reproduced the
day-2 authoritative frame and 41 intervening canonical facts.

## Later blockage in the underground passage

The cold Physics 123 seed-2 run completed 730 days. The foundress
absorbed 21,706 µg of carbohydrate and retained 5,728 µg of water.
She died from energy depletion at 12,640,570,257 ms, day 146.30290.
Nine workers emerged, with no emergence during year two. Three were
alive at day 730. The original resources, reproductive expenditures
and physiological death thresholds are the reference for this test.

The exact cold replay reproduced death fact 3,234,959. The replay
placed the last loaded return across the surface boundary in fact
2,489,203 at 11,417,834,950 ms. Worker 8 collected 25 µg of protein
on that trip and also owned crop carbohydrate. Its movement stopped
at (0, −2.5, 2) mm in the underground connector. Worker 9 had
already stopped on its outward route at (0.5, −4, 1) mm. At day 140
they still held 815 and 623 µg of crop carbohydrate respectively.
The final five days had no exterior collection or inbound crossing.
Worker 8 and worker 9 each recorded 14,400 `No legal step` decisions.
The queen got 252 µg of water and one 1 µg carbohydrate gift during
that window. Mixed feeder carbohydrate was still available at death.
The last substantial carbohydrate gift was 35 µg on day 134.07.

The sweeps from the loaded worker to its next waypoint passed the
terrain and body-support checks at day 145. The worker-to-worker
clearance check identified worker 9. Its outward and immediate reverse
waypoints were both blocked. The existing yield search found a legal
1.25 mm lateral motion at that time. An active outbound foraging program
could never call that search, even while its route motor was stopped.

Physics 124 (`connector-yield`, schema 117) permits a waiting unloaded
outbound worker on a local underground connector to select the existing
paid yield action. The worker senses a nearby blocked loaded return.
The same validated movement path, timed energy use, collision checks,
and care transaction apply. An uncompleted surface trace, dry freight,
carried soil and ongoing physical work retain their existing owners.

The paired day-145 replay executed worker 9's lateral move at
12,528,352,654 ms and worker 8's next descending segment 584 ms
later. Worker 8 paid 25 µg of protein into the nest before giving
100 µg of real crop carbohydrate to the queen at 12,531,337,758 ms.
She received 287 µg of carbohydrate in that hour. The unchanged
control recorded no movement by either worker and no carbohydrate
gift. The fix allows the next real transfer without changing any
pre-existing source allocation. By day 148 the paired branch had
absorbed 971 µg of carbohydrate and retained 280 µg of water during
the three-day interval. It also recorded a local recruitment that led
to a paid exterior pickup and delivery. The queen was alive.

The exact source is `out/supply-gap-study/seed2-123-late-exact/audit.json`.
The first paired hour is recorded in
`out/supply-gap-study/seed2-connector-yield-first-hour.json`. The reference
continuation is `evidence/SEED2_CONNECTOR_QUEUE_CUT.awstate.gz`. The raw
checkpoint SHA-256 is
`bc92f568621f8006941c895b209b45d58a4f82e566b78bd236b80bd90080fbfd`.
The test verifies the native ledgers and exact frame and fact equality
after compact restoration one millisecond before the yield completes.

```powershell
py -3 -B -m tools.measure_supply_cycle --model 124 --seed 2 --days 730 --step-hours 12 --seconds 1750 --segment-days 3 --retain-death-cut --resume-dir out/supply-cycle-124/seed-2
```

## Retreat from a stopped outward route

The cold Physics 124 seed-2 run still spent several days without new
collection before its day-111 recovery. At day 108, worker 8 occupied
an underground outward connector at (0.25, −4, 0.25) mm with 660 µg
of crop carbohydrate. Neither the ordinary forward step nor the
single cell reversal cleared the current body sweep. The queen had
zero crop carbohydrate, 1,248,797,799 nJ of body energy and 134 µg of
body water. A read-only probe identified a clear retreat to
(−1.5, −4, 0.25) mm along the same straight segment.

Physics 125 (`connector-backoff`, schema 118) lets an unloaded worker
waiting on its outward route take a bounded retreat along a known
straight prefix when both immediate steps fail. The candidate checks
one body length within the existing perception radius. It still checks
the entire body and terrain sweep before the normal timed movement
transaction pays for the retreat. An active bout, an unfinished exterior
trace, or external cargo excludes the action. An alternate consumer
can now take advantage of the changed local clearance.

The paired replay started from the same day-108 compact state. Worker 8
committed the 1.75 mm retreat at 9,331,203,770 ms, including 160 ms of
turning and 175 ms of travel. Worker 23 committed a real mouth-to-mouth
gift of 100 µg to the queen at 9,331,206,385 ms. The control recorded
neither worker 8 motion nor a queen carbohydrate gift in the first
minute. The replay checks conservation and exact continuation after a
compact save one millisecond before the retreat completes.

| Day 108 to day 111 | First carbohydrate gift after cut | Queen carbohydrate absorbed (µg) | Queen water retained (µg) | Mixed feeder collections |
| --- | ---: | ---: | ---: | ---: |
| Physics 124 | 51.37 h | 319 | 175 | 0 |
| Physics 125 | 6.385 s | 971 | 249 | 20 |

The positive replay also recorded four separate exterior water
collections at source 6 and three at source 7, plus actual pantry
delivery and direct wick intake. The source cut is
`evidence/SEED2_CONNECTOR_BACKOFF_CUT.awstate.gz`, raw SHA-256
`2df12c845c612c01da781555bda7b11a9cb327b552a5c4ffe8d462a09dd9d7a3`.
The two receipts are `out/supply-gap-study/seed2-backoff-control-108.jsonl`
and `out/supply-gap-study/seed2-backoff-candidate-108.jsonl`. The
first-minute event comparison is `out/supply-gap-study/seed2-backoff-first-minute.json`.

The Windows Release binary for Physics 125 has SHA-256
`28cf0ef6d4db75d65a27cac15b869492bd8cb27d25d8855f753b6b81305afc24`.
It is available in the local viewer as `out/m0-live-bin/antworld_m0_live_v70.exe`.
Release passed 293 native cases and all three focused compact recovery
replays for Physics 123–125. The Debug ASan and UBSan build passed
ten native ecological closure tests and the Physics 125 retreat replay.
A fresh Physics 125 world matched the Physics 109, 110, 123 and 124
day-zero ants, geometry, source, resource and seed fields. SQLite and
compact saves both recovered its day-1 frame and independently
reproduced the 41 canonical facts through day 2. The local receipt is
`out/supply-gap-study/save-smoke-125.json`.

The Physics 124 no-exterior-supply control reached day 730. It
reproduced the day-73.52361 energy death and 825 µg of retained wick
water. The queen received no carbohydrate. Three workers had emerged,
with no year-two emergence or adults alive at day 730.

## Independent dehydration failure under Physics 125

Seed 17 died from dehydration on day 79.3 with 1,116,988,398 nJ
remaining in the foundress. The last actual water receipt had been
3.38771 days earlier. This is an earlier failure than the Physics 124
seed-17 death on day 132.48333. Keep both trials as failed outcomes.

The stored day-78 input reproduced death fact 660,665. The queen
had 78 µg of body water and an empty crop water compartment. The
finite wick contained 1,496,134 µg. During the observed final 31.2
hours, workers 9, 10, 19 and 21 debited 987 µg from the wick across
152 actual intake events. The foundress had no direct intake and no
water gift. The nearby workers 9, 10 and 19 owned 25, 24 and 25 µg
of crop water at the cut. They could sense her mouth. The current
contact search found no admissible complete route. The queen could
see the wick and take some short steps. The tested one-worker shifts
and feasible one-leg queen changes did not produce a complete
drinking route or an admitted water-donor approach at this cut.
This identifies an access and delivery failure in the tested poses.
The local probes do not exhaust coordinated movement by several ants.

The death receipt and pre-death state are in
`out/supply-gap-study/panel-125/seed-17/`. The original fatal-window
replay is `out/supply-gap-study/seed17-125-terminal-water/audit.json`.
The bounded capture starts at day 78. It does not contain the full
five days before death. The retained pre-death compact save has SHA-256
`b0f57f6962cb0fb1dc1d855a8764045d7ffc6a920b22fad4a65033dc4d38941f`.

## Seed 2 continued supply and the entrance queue

| Cold run at day 730 | Foundress death | Sugar absorbed (µg) | Water retained (µg) | Worker emergences | Year-two emergences | Day-730 workers |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Physics 123 | Day 146.30290, energy depletion | 21,706 | 5,728 | 9 | 0 | 3 |
| Physics 124 | Day 179.84200, energy depletion | 31,673 | 7,988 | 9 | 0 | 2 |
| Physics 125 | Day 160.91667, dehydration | 32,209 | 6,728 | 11 | 0 | 2 |

Physics 125's last sugar receipt was at 13,404,748,719 ms and its last
water receipt was at 13,735,369,092 ms. The day-159 compact reproduces the
fatal event at 13,903,200,000 ms. Its coverage ends after 46 hours and does
not substantiate a new five-day audit for this version. No food collection,
inbound surface crossing, oral receipt, or direct wick intake was observed
from the cut to death. Sugar was still held by workers 8, 9 and 10. The
compact, local census, and terminal fact counts are under
`out/supply-gap-study/seed2-125-terminal-water/` and `panel-125/seed-2/`.

At that cut, worker 8 was climbing from `(-3.25, 0.5, 1.25)` mm. Worker 9
occupied its body sweep while attempting to enter from `(-5, 1, 0)` mm.
The earlier yield rule searched for workers already on the surface. It
excluded worker 8 while the loaded returning worker waited beside it.
Physics 126 looks for the next sensed, supported upward segment when an
incoming worker is waiting at its own entrance. It permits an existing,
checked lateral move inside the surface cell. The connected paths and
actual cargo remain owned by their workers.

On the matched replay, worker 9 moved 1 mm to `(-4, 1, 0)` mm at
13,737,604,308 ms. Worker 8 then took a retreating step and later collected
100 µg from exterior water source 6. Neither worker moved in that two-hour
window in the control. Through day 165, the matched Physics 126 run
recorded three worker-17 gifts of 12 µg of water to the foundress. It
recorded zero queen sugar receipts. The foundress died from dehydration
at 13,955,040,000 ms on day 161.51667, 0.60 days after the control.
The day-159 fixture `evidence/SEED2_ENTRANCE_LEVELS_CUT.awstate.gz` has
uncompressed SHA-256
`38976b7257b451b7547ad4fda5defd8055912c5cbb4227b748245bbd05037a5b`.
The cross-level-yield build passed 293 Windows Release CTest cases and
the focused replay, including exact continuation one millisecond before
the sidestep. The local observer opens it as an opt-in Physics 126 world.

## The blocked return after the entrance opens

At day 160 on the matched Physics 126 trajectory, worker 10 had already
ingested 160 µg of fresh carbohydrate from source 4. It held 750 µg or
more in its crop and waited at `(-5, 1, 0)` mm. Its intended entrance was
`(-0.25, 1, 1.75)` mm and worker 28 intersected the full sweep. The first
segment up to the obstruction was viable. Physics 127 permits a checked
prefix of this known surface leg, confined to the current cell. It leaves
the underground connector cursor unchanged until the actual entrance is
reached. Replaying the day-160 cut, worker 10 advanced in two segments,
worker 28 moved to `(3.5, 1, 2)` mm, and worker 10 went below the surface
at 13,824,035,921 ms. The control showed zero movement by either worker
during the first two minutes.

At day 160 plus one hour, worker 10 held 749 µg of sugar and remained
blocked on the underground side by worker 9. Its mouth was 7.073 mm
from the queen's, beyond the 6 mm cue radius. Two other workers on the
chamber floor mutually blocked their stored routes. A two-day matched
replay recorded 78 real collections at source 4 and no foundress sugar
or water receipt. It reproduced the same death time as the Physics 126
continuation. Entrance progress alone does not close delivery.

## Opening a drinking route and a separate feeding route

The wet wick was 6.386 mm from the foundress's center and 3.627 mm from her
mouth at the day-160-plus-one-hour cut. It was visible from the head.
The body-centered food index excluded it at a 6 mm query radius. Separately,
worker 26 blocked a legal approach and was stalled next to its own return
berth. It was excluded from the yield review by its forage program.
Physics 128 widens the index lookup by the body-to-mouth distance, still
requiring a local visible cue for a source outside the former query. It
permits a blocked return next to its own berth to use the existing wick
yield if a checked sidestep opens the route. It does not preempt work or
change uptake or water loss.

Worker 26 moved 1 mm at 13,828,190,342 ms. The foundress then completed six
checked steps and drew 25 µg from wick source 3 at 13,828,191,011 ms.
The control drew no water in that hour. The matched Physics 128 run
retained 150 µg by day 162 and survived with 121 µg of body water. It
absorbed no sugar in this interval. Physics 127 died from dehydration on
day 161.51667. The day-160 fixture `evidence/SEED2_STALLED_RETURN_CUT.awstate.gz`
has uncompressed SHA-256
`db010cc34be25f66cb3cd44d8ef2ba5d269769d764bda9f6e95e26480d4811eb`.
The focused test replays both the entrance prefix and the wick approach,
checks the finite source balance, and verifies a byte-identical continuation
from compact snapshots taken during each initiated move.

Physics 129 allows two waiting inbound workers to clear a local conflict
with the existing paid yield. Here worker 10 sidestepped at 13,827,789,957 ms
and worker 28 continued to the chamber floor. The new pose still left
payable donors without a complete oral route. Read-only tests also found
no complete contact path for the tested two-worker relay pairs at that cut.

At day 160 plus two hours, worker 9 had 747 µg of payable carbohydrate.
Its mouth was 1.885 mm from the queen's, which could request 300 µg of
carbohydrate. The accepted joint approach search found no legal full route
until worker 23's body was moved one millimetre. Worker 23 was itself
stalled on a return and could sense the two participants without touching
the queen. Physics 130 admits that narrow case to the existing intake
clearance rule. It requires a payable local offer and a verified route
after a legal sidestep. No food moves until two mouths actually meet.

In the matched hour worker 23 committed the predicted step at
13,831,252,265 ms. Worker 9 and the foundress completed the next legs.
The first gift was 100 µg at 13,831,254,548 ms, followed by two more
100 µg gifts and one 12 µg gift. The Physics 129 control gave her no sugar
in that hour. The compact source fixture
`evidence/SEED2_ORAL_PASSAGE_CUT.awstate.gz` has uncompressed SHA-256
`a9950942f7a93fed2a4fed70d1de0f89394e5ce9df15700484f9dd9a093e9132`.
The wider clearance policy remains an `ENGINEERING_FIXTURE`.

## Release replay and bounded continuation

The local Windows Physics 130 executable has SHA-256
`f0036ddd1cd1290174198ff3a9bd1e561eefb1efa7dddf9bcd2fd06f37cfc425`.
Start a new world with **Clear a feeding passage · Physics 130** in the
viewer, or run the measured founding fixture from the repository root.

```powershell
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v75.exe --model 130 --seed 2 --supply nearby --days 730 --step-hours 12 --segment-days 6 --retain-death-cut --seconds 2700 --resume-dir out/supply-gap-study/panel-130/seed-2
```

The day-zero audits found identical ants, initial geometry, sources, mass,
and seed across the two original variants and Physics 123–130. A separate
replay loaded each original seed-2 five-day death cut on its original binary
and the new executable. Both the terminal frames and the exact committed
fact digests matched for Physics 109 and 110. The identity receipts are
`out/supply-gap-study/save-smoke-130.json` and
`out/supply-gap-study/legacy-terminal-equivalence-130.json`.

Windows Release passed 293 native cases and five focused viewer and compact
replay tests. The Physics 130 compact and SQLite smoke runs restored the same
day-1 frame and independently reproduced the 41 canonical facts through day 2.
Runtime compacts keep one checkpoint per active case plus a validated
predecessor for the first foundress death. Fact pages are read into memory
and compacted between advances. There is no full history export.

The day-zero seed-2 no-exterior-supply control reached day 730. It drew
825 µg of wick water and no sugar. Energy depletion killed the foundress
at 6,352,440,312 ms on day 73.52361. Three workers emerged, with no
year-two emergence or day-730 survivors.

## Seed 29's conflicting refill and recruitment cues

A Physics 125 run stalled inside the segment after day 86.5 on the
original seed-29 supply. At 7,473,713,038 ms, worker 10 chose a real move
from `(0.25, -4, 1)` mm to its nearby refill stance at
`(0.25, -4.5, 1)` mm. Its arrival issued an immediate refill review. A
still-live recruitment cue redirected that review to the generic handoff
one millisecond later. The handoff arrival prompted another recruitment
review and the private refill move. Both short moves passed physical
validation. The two decisions competed without a new resource event.

Physics 130 repeated 131 moves by worker 10 in the final seven seconds
of the 120-second replay and committed 1,819 facts over the full window.
Physics 131 tags the refill-arrival review, so a standing cue cannot
override it. The worker did one move and the replay committed 58 facts.
The ordinary recruitment review remains available. The focused check
restores a compact save with the new refill wake still pending.

The matched Physics 131 continuation reached day 88 with seven adult
workers and the foundress alive. She absorbed 438 µg of carbohydrate and
retained 89 µg of water in the measured 1.5 days. Four new collections
and two dry deliveries were observed. This is a continuation from an
existing state. The new run from day zero is evaluated separately.

## Seed 1's later failure under Physics 130

Seed 1 reached day 730. The last carbohydrate gift had occurred on day
70.019. The foundress died from energy depletion on day 98.98402. She had
absorbed 7,689 µg of sugar, retained 3,021 µg of water, and produced eight
workers. No worker emerged in year two. The day-96 cut reproduced death
fact 1,376,110. In that 2.984-day capture there was no new collection,
inbound crossing, or queen sugar receipt. The queen retained 175 µg of
real wick water. The Physics 131 matched continuation reproduced the
same death time and lack of sugar.

At day 96, worker 8 held 583 µg of payable crop sugar on a wall. Worker 15
held a further 557 µg and occupied the next swept path. Terrain and body
clearance admitted worker 8's next step without the other worker. Worker
15 had no shipped food and remained in the excavation program throughout
the capture. A read-only probe found a legal 1 mm sidestep for worker 15
that cleared worker 8's next leg. The recorded evidence is in
`out/supply-gap-study/seed1-130-terminal/`.

## Yield of an inactive excavator

Physics 132 admits an excavator to the ordinary body-checked yield when
it is waiting, owns no soil or food cargo, and has no active move, soil
action or care lease. Worker 15 moved at 8,294,658,974 ms. Worker 8
completed its next lower step at 8,294,676,849 ms and continued along
its own connector. Neither worker moved in the first matched control
hour. The five-minute regression also verifies restoration during the
sidestep with identical events, geometry and ledgers.

In the longer matched run, worker 8 made a 100 µg oral gift at
8,488,023,828 ms before the original death time. By day 101 the foundress
had received 1,194 µg of oral carbohydrate in 79 actual gifts, absorbed
1,023 µg and retained 441 µg of water. She survived the paired window.
The input is `evidence/SEED1_IDLE_EXCAVATOR_CUT.awstate.gz` with
uncompressed SHA-256
`893453bae54ca0ab28863101eef220af639736b5a01951c8bf78dc7b14550ec6`.

The separate Physics 130 seed-2 matched run through day 165 recorded
523 µg of absorbed sugar and 314 µg of retained water. It survived its
original comparison window. Of the initial 312 µg of sugar received in
the first hour, 129 µg was already absorbed by the cut. These are measured
receipts and uptake from real sources or crops. The later cold runs use
the same finite inputs from day zero.

## Opposed workers on a shaft wall

The day-zero Physics 132 seed-1 run reached day 730. Despite the improvement
on the earlier matched cut, the foundress died of energy depletion on day
85.81749. Her last sugar receipt was on day 57.08246. She retained 2,247 µg
of water and absorbed 3,896 µg of sugar. Nine workers emerged in total and
none emerged in year two. The no-exterior-food control with seed 2 reached
day 730 and reproduced the day-73.52361 energy death. It retained 825 µg
of actual wick water with zero sugar uptake and zero year-two emergence.

The seed-1 day-81 cut had worker 9 climbing with 529 µg of crop sugar and
worker 10 descending with 314 µg. Worker 9 intersected worker 10's next
body sweep. Their next steps passed terrain validation in isolation.
Over the terminal replay both workers held position and separately recorded
13,873 `No legal step` decisions. The old same-height yield and straight
backoff did not provide a move. A supported route search found a first leg
for the climbing worker from `(-1.25, -1.5, 1.75)` mm to
`(-1.5, -1.75, 2)` mm.

Physics 133 enables that retreat only for a stopped, unladen outbound
worker blocking a local descending paid return. It uses the existing
footing, range, clearance, timing and resource payment checks. The returning
worker continues under its own connector. In the matched replay worker 9
committed the first retreat at 6,998,872,608 ms. Worker 10 resumed descending
at 6,999,749,258 ms and began a 100 µg oral transfer at 7,001,411,518 ms.
Two further gifts of 100 and 87 µg followed. The matched control recorded
no movement by either worker and no transfers in that hour. The fixture
`evidence/SEED1_OPPOSED_CONNECTOR_CUT.awstate.gz` has uncompressed SHA-256
`0caefb6040ec3754d4444ba4161fbfcc991c2a4e0e4075e81244ee2074c4239b`.

The continued match reached day 90 with the foundress and three workers
alive. The foundress absorbed 2,814 µg of sugar and retained 698 µg of water
over those nine days. There were 62 collections at the nearer mixed feeder,
two at the dry-protein feeder and 20 combined at the two outside water
sources. The successful hour, saved continuation and verified daily
observations are separate from the runs starting from day zero.

## A distinct delivery failure in the seed-2 day-156 cut

The Physics 130 day-zero run had received no foundress sugar between day
141.45 and its day-156 cut. Worker 9 had returned to within 0.25 mm of its
depot berth with 126 µg of external cargo and 601 µg of crop sugar. Worker
8's body blocked the final vertical sweep and the loaded worker's mouth was
outside the supply contact area. The model still reserved the external cargo
delivery, although a prospective oral route for worker 9 was otherwise
available after unloading. Worker 8 also held 735 µg of crop sugar and its
mouth was 0.901 mm from the foundress's. The bounded route probe found no
working one-step or two-step contact for that pair. A wider local lattice
and relative stride probe also found no safe horizontal sidestep for
worker 8 that cleared worker 9's final leg. Replaying one hour on both
Physics 130 and 133 produced identical event counts, zero new collections
and zero foundress meals. This is a different obstruction from the opposed
shaft workers and a reason to qualify the matched success narrowly.

## Continuation and checks

The Physics 133 Windows executable SHA-256 is
`fd5ad4e3f85c7e89909fa2414a8b9f9ef0cf7f7e2dc50525310cdf943871ef5c`.
It is opt-in in the live viewer. It uses checkpoint schema 126. Windows
Release CTest completed 293 tests with zero failures. The focused Release
test `test_opposed_workers_clear_a_shaft_and_complete_oral_delivery`
checks its matched control, the ordered movement and oral transfers, and
byte-identical continuation from a compact save during the retreat. The
Physics 133 viewer smoke test verified the original day-zero inputs and
the same 41 canonical facts on compact and SQLite restoration. The new
executable independently reproduced both old seed-2 terminal five-day
fact streams and checkpoint frames, with identical daily replay cuts.

```powershell
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v78.exe --model 133 --seed 2 --supply nearby --days 730 --step-hours 12 --segment-days 9 --retain-death-cut --seconds 2400 --resume-dir out/supply-gap-study/panel-133/seed-2
```

The segmented runner advances the same world, compares the restored frame
with the frame before save, and checks the native ledgers every segment.
It replaces the preceding rolling save once the new receipt is valid.
It preserves only one additional input cut when the foundress first dies.
The study uses no full event archive.

## Restoring the actual unloading step

The returning worker could reach the same depot from a different stance.
In the day-156 cut a loaded move from `(0, -3.75, 2)` mm to
`(-0.4375, -3.75, 1.875)` mm passed the ordinary geometry and traffic
checks and brought its mouth to the existing depot. Physics 134 tests
this short same-height adjustment at the blocked last connector leg for
dry-protein cargo. The new berth becomes the end of that private
connector, and the departure leg has a bounded length on restore. The
move and unloading both retain the original execution checks. No deposit
occurs until the loaded worker is in contact with the depot.

The matched worker moved 0.455 mm at 13,478,428,039 ms, deposited the
original 126 µg of protein at 13,478,458,040 ms and made its first oral
transfer to the foundress at 13,478,460,359 ms. Three transfers totalled
276 µg of carbohydrate. Over the control hour on Physics 133 the load
stayed on the same worker and the queen received no sugar. The matched
check verifies the ledgers and continuous versus restored execution with
the adjusted move still pending in the compact save.

The source fixture `evidence/SEED2_DEPOT_ALIGNMENT_CUT.awstate.gz` has
uncompressed SHA-256
`cd4195457dee32586b8fb0e35126156a54ddfb9a8a0006269e4cb15605f8c1c4`.
Physics 134 remains opt-in in the viewer, under **Adjust the unloading
stance · Physics 134**. It uses checkpoint schema 127. The local Windows
binary has SHA-256
`a2d5cc32d492ec97c83947a7187405a0dba4eef51a6d52fd34f194c1d7cacfed`.
All five original software seeds had the same initial ants, geometry,
sources, introduced material and stores across the editions compared in
`out/supply-gap-study/save-smoke-134.json`. Compact and SQLite restoration
both reproduced the original day-1 frame and the next 41 canonical facts.

```powershell
python -B -m unittest -v op0.tests.test_live.LiveTests.test_blocked_carrier_unloads_before_feeding_the_queen
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v79.exe --model 134 --seed 2 --supply nearby --days 730 --step-hours 12 --segment-days 18 --retain-death-cut --seconds 2400 --resume-dir out/supply-gap-study/panel-134/seed-2
```

The fixed day-156 continuation reached day 172 with the foundress and
seven workers alive. Across the 16 days she absorbed 4,397 µg of sugar
and retained 1,092 µg of water. The water included 1,042 µg from workers
and 50 µg directly from the wick. The receipt records 462 pickups from
the mixed feeder, eight from the dry-protein feeder and 154 from the
two exterior water sources. Four sampled recruitments link a local
activation to a later paid pickup and delivery. The first such worker
was worker 8, activated by the worker-9 cue at 13,481,224,903 ms.
The Physics 130 day-zero control died from energy depletion on day 170.848.
The matched run measures recovery from the observed day-156 state. Its
results and identity are stored in `out/supply-gap-study/seed2-134-depot-through172.jsonl`.

The Physics 131 day-zero seed-2 run exposes a separate late water deficit.
The foundress last retained water on day 171.221 and died of dehydration
on day 174.6. The verified day-172 state had 156 µg of queen body water,
no crop water in the queen or surviving workers and 1,499,064 µg still
at the wick. Her mouth saw the wick at 4.809 mm. The existing route and turn
queries could provide no legal step to it. Water availability and actual
intake therefore remain distinct in these controls. The earlier Physics
128 seed-2 run reached day 730, with queen death from energy depletion
on day 189.434, 34,531 µg of absorbed sugar, 8,626 µg of retained water,
eleven total emergences and no emergence in year two.

On Windows, Physics 134 passed all 293 Release CTest cases, the two
focused shaft and depot replays in Release, and ten native Debug tests
under AddressSanitizer and UndefinedBehaviorSanitizer. The focused depot
replay also passed on the Debug sanitizer executable. The Physics 134
no-exterior-food control completed 730 days with zero sugar and three
total emergences. Its foundress retained 825 µg of wick water and still
died of energy depletion on day 73.52361. The latest progress receipts
are under `out/supply-gap-study/panel-134/`.

## Completing a checked route to the wick

The Physics 131 seed-2 day-173 cut showed that worker 8 could sense both
the foundress's water need and the wick. The foundress held 96 µg of body
water and the worker could request a payable 25 µg sip. The generic
approach moved the worker between `(-4.875, -4.5, -0.125)` mm and
`(-4.875, -4.5, 0.375)` mm. It completed 48 such moves with zero uptake
in the matched hour. The geometry query could reach the existing wick
from that cut using a complete local route. It found a separate one-leg
route for worker 9.

Physics 135 uses the existing checked floor route for workers approaching
a wick. The search is bounded by the remaining approach steps and checks
current poses and traffic. A failed search produces no new movement. The
ordinary contact and ledger checks still govern all withdrawals. The
fixture `evidence/SEED2_WICK_ROUTE_CUT.awstate.gz` has uncompressed SHA-256
`b7774251ea98ae24860f8ed7208fce58c7b293e22cc54bb2293cbac0f727dfd0`.

Workers 8 and 9 drew seven actual sips totalling 154 µg from the finite
wick in the first hour. No worker fed the foundress in that first hour.
The first positive oral gift was from worker 8 at 14,957,271,349 ms,
with 76 µg of sugar and 24 µg of water. By day 176 the foundress had
absorbed 810 µg of sugar and retained 287 µg of water since the cut.
The water included 262 µg of oral gifts and 25 µg from the wick. Ten
adult workers were alive, including one that emerged during the replay.
The foundress still had 203 µg of body water and 1,998,206,630 nJ of body
energy. The old trajectory died on day 174.6. The measured continuation
is recorded in `out/supply-gap-study/seed2-135-wick-through176.jsonl`.

Physics 135 is available as an opt-in viewer choice and uses checkpoint
schema 128. The local Windows binary has SHA-256
`d5e7885baeb6c7b60205ca26604ddb20c70c5a52a49ffa017df7bc646f43a30a`.
Three targeted Release checks reproduce the shaft, depot and wick cases.
All compare exact committed facts across compact restoration. The
separate viewer and SQLite smoke test reproduces the day-1 frame and the
next 41 committed facts, with the same inputs for the five original seeds.

An additional matched seed-1 cut used the same Physics 135 policy at day
159. It survived to day 165 with seven workers after the Physics 133
comparison died of dehydration on day 162.16667. The queen absorbed 572 µg
of sugar and retained 379 µg of water in the matched interval. The new
cut also records a worker death from energy depletion. This is a second
matched trajectory, with no new exterior collections in its six days.

The segmented seed-2 continuation from day 173 reached day 192 with a
living queen. It absorbed 5,542 µg of sugar and retained 1,258 µg of water
since the intervention, and two workers emerged in that interval. This
case's `model_fork` metadata separates it from the day-zero Physics 135
run. Through day 90 of the day-zero run, the maximum interval between
positive queen sugar receipts was 1.48634 days, with 1,061 receipts.
The original 23.98608-day gap did not recur in this observed interval.

The Physics 135 Release native ecological closure group passed ten tests.
The legacy Physics 109 and 110 death-window replays also matched the
previously verified frames and committed event hashes in every daily
segment. The Physics 135 no-exterior-food control reached day 730 and
reproduced the zero-sugar result, day-73.52361 energy death, three total
emergences and no emergence in year two.

```powershell
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v80.exe --model 135 --seed 2 --supply nearby --days 730 --step-hours 12 --segment-days 18 --retain-death-cut --seconds 2400 --resume-dir out/supply-gap-study/panel-135/seed-2
```

## Limits of the day-zero wick treatment

The fresh Physics 135 seed-2 case had a living queen and ten adult workers
at day 126, after eleven emergences. The queen had absorbed 22,480 µg of
sugar and retained 4,542 µg of water. The longest observed interval between
positive sugar receipts was 4.97240 days through this cut. The last positive
sugar receipt at 11,013,349,442 ms preceded her dehydration death at
11,054,880,000 ms, day 127.95. Her total sugar absorption was 22,855 µg.
The case therefore restored sugar flow at intervals and still lost the
foundress. Its retained predecessor at day 126 has SHA-256
`165d2e2931c12bb4f2989b9eb8dde588118f2bd823a1b13fe39c5f9d5be8315d`.

The exact final-window replay recorded 47 µg of wick water taken by worker
8 and 163 µg by worker 18 during the observed day-126 to day-127.95 cut.
It recorded zero water transfers to the queen. At day 127 the queen held
57 µg of body water, and both workers held 25 µg of crop water. Each could
see her mouth, and could pay 12 µg by the ordinary offer rule. A bounded
full encounter gave no viable first step for either. The queen could
sense the wick and had no checked approach. Worker 20 was in actual oral
range and held no crop water. Testing a single change to its stance alone
also found no completed mouth route for either water donor. This replay
separates source withdrawal from actual delivery. The cut and exact replay
receipt are under `out/supply-gap-study/seed2-135-terminal/`.

The fresh Physics 135 seed-1 foundress died of dehydration on day 101.93333.
She absorbed 17,041 µg of sugar and retained 3,179 µg of water. The last
sugar receipt was about 8.8 minutes before death, and the last water receipt
was 2.322 days before death. Several workers still held crop water. In the
day-100 cut the queen sensed the wick, and worker 16 could offer 38 µg.
No verified route reached either source. The other worker at actual mouth
contact held zero water. The separate replay and access queries are under
`out/supply-gap-study/seed1-135-terminal/`.

## Completing a reachable refill departure

The same-state Physics 135 seed-2 continuation entered a separate late
refill conflict on day 198.38517. In the surrounding 15-minute window,
worker 28 executed 595 moves, with 197 placements at each of three
levels and no food collection. It held 12 µg of water and no sugar.
Its remembered starting stance was `(-1.75, -3.5, 1.75)` mm. A paid
step from the floor to `(-0.75, -3.5, 2.5)` mm shortened the distance
from 1.346 to 1.250 mm and queued the actual refill-arrival stimulus.
The next known local leg would shorten it to 1.031 mm. The floor
policy still sent the worker down because that next leg would not
yet allow departure. The cycle is visible in committed movement and
care facts. The route-timing diagnostic attributed about 37 seconds
of a 50-second host interval to depot search, with 397 floor route
calls in that simulated fifteen-minute interval. These timings are
diagnostic and include the ordinary competing host workload.

The hourly observation reached day 198.375 with a living queen, 176 µg of
body water and 1,998,662,930 nJ of body energy. The attempted 12-day segment
reached day 198 in memory and exhausted its 2,400-second host budget.
Its retained aggregate save is at day 192. The separate hourly diagnostic
cut reached day 198.375 and checked compact restoration, and a shorter
probe saved the exact refill conflict. The latter has SHA-256
`32d211c4a0b8a5767b33768057415e83944acace95b7b90d02358cc4df706009`.

Physics 136 keeps the typed refill-arrival continuation while each
legal new step gets closer to the old stance. On the same cut this allowed
worker 28 to approach within 0.354 mm, but the first 60 seconds still
showed no departure or collection. The aim of refilling cannot be
verified by step count or distance to the remembered stance alone. The
three-dimensional clearance probe instead found a lawful lift to
`(-0.75, -2, 2.5)` mm with an actual connector route from that stance.

Physics 137 checks a few supported rises from the current stance after a
committed refill-approach wake from an experienced worker with an empty
sugar crop. It accepts an alternative only when both the movement and
departure checks pass. The simulation checks clearance again at execution.
The worker may request another review after reaching a checked departure
stance even if that stance is farther from the old berth. All actual
collection, loading, navigation and transfer rules still apply.

The same ten seconds produced 3,804 committed facts in Physics 135,
2,505 in the partial Physics 136 treatment, and 105 in Physics 137.
The Physics 137 worker reached the alternative stance in two movements.
Worker 28 started foraging at 17,142,221,354 ms, about 29 minutes after
the cut. The first hour showed no collection by that worker. The native
ledger balanced and the one-hour compact save restored the exact frame.
This is a demonstrated departure and event-load change at one cut.
It provides no independent throughput or long-term ecological result.

The baseline cut is `evidence/SEED2_REFILL_LAUNCH_CUT.awstate.gz`. The
Windows executable is `out/m0-live-bin/antworld_m0_live_v82.exe` with
SHA-256 `48e586b2815a925a092fedb1f78c02e38dbc528f1c971d713d32fe4ac35de658`.
The model uses checkpoint schema 130. Reproduce the day-zero run and
same-state continuation separately. To resume an existing directory,
omit `--matched-cut` and keep the model, seed and executable identity.

```powershell
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v82.exe --model 137 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 15 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-137/seed-2
python -B -c "from gzip import decompress; from pathlib import Path; Path('out/refill-launch.awstate').write_bytes(decompress(Path('research/single_nest/evidence/SEED2_REFILL_LAUNCH_CUT.awstate.gz').read_bytes()))"
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v82.exe --model 137 --seed 2 --supply nearby --matched-cut out/refill-launch.awstate --days 730 --step-hours 6 --segment-days 4 --retain-death-cut --seconds 1400 --resume-dir out/supply-gap-study/forked-137/seed-2
```

The segmented Physics 137 continuation reached day 202.385 with the
queen and eleven workers alive. She absorbed 1,099 µg of sugar and
retained 206 µg of water over the four days. This later-cut recovery
does not extend the early, day-zero result. A separate Physics 137
replay from the thirsty day-127 cut reproduced the earlier death at
11,054,880,000 ms with zero water reaching the foundress.

Windows Release passed all 293 native CTest cases. Four directed
viewer/Core replays passed. The additional departure case checks the
three-pose loop, the two real replacement legs, a later actual departure,
balanced ledgers and byte-identical recovery in the middle of the lift.
A separate smoke check compared physical inputs for all five original
seeds, compact restoration, and independent SQLite restoration. The
no-exterior-food case completed 730 days, with the same day-73.52361
energy death, zero sugar and no worker emergence in year two.

## A supported change of height during a water offer

The day-127 failure has a geometrical limit beyond refilling. The queen
still had 57 µg of body water. Worker 8 sensed her mouth and could pay
12 µg from its 25 µg crop load. The ordinary encounter proposes
horizontal strides only. The independent probe found a full route
when the donor could use existing supported vertical motion. Its first
leg was a 0.5 mm step along Z, to `(1.875, -4, 2)` mm. Extending the
foundress's own wick search to 62.5 µm strides did not find a route.
A hypothetical sidestep by the dry worker alone did not open a route.

Physics 138 tries the supported donor route after the planar encounter
fails for a thirsty foundress and a worker with a payable water offer.
The decision still requires actual local visibility and body clearance.
The route cache distinguishes payable-water cases and the terrain cache
distinguishes the two sets of candidate steps. No resource is credited
until ordinary mouth contact and the original nutrient transaction.

The reproducible cut is `evidence/SEED2_CROSS_LEVEL_WATER_CUT.awstate.gz`,
uncompressed SHA-256
`c13e100408f495d1132e88ad3dda068d04df98d1ee56c8a1c191a5ef9794e8ac`.
The Windows Physics 138 build uses schema 131 and executable SHA-256
`62e8bc215d1f94e189e4d95faab105eba71c1db8eba03c1a99938c83298308c0`.
The day-127 paired replay records four real movements by worker 8.
It changed height from -4 to -3.75 mm in fact 1,403,429 at
10,972,929,839 ms. The first positive transfer paid 12 µg of water from
worker 8 to the foundress in fact 1,403,451 at 10,972,931,940 ms.
The wick stock at the end of the five-minute window matched its starting
stock. The foundress held the 12 µg in her crop at that point. The restored
mid-lift continuation matched the frame and canonical fact digest
`c85f5019287cc9c6c6305685c4ab4ba48a18ca42ad9dc9c2515769596d4c9c06`.
The earlier control had no transfer in the same five minutes.

The continued paired experiment reached day 128.25 with the queen and
ten workers alive. She had absorbed 366 µg of sugar and retained
222 µg of water over the interval, including 197 µg by mouth and 25 µg
from the wick. She held 204 µg of body water at the cut. This survival
extends beyond the observed control death at day 127.95. The result
uses the real day-127 snapshot. The runs from day zero remain separate.

```powershell
python -B -c "from gzip import decompress; from pathlib import Path; Path('out/cross-level-water.awstate').write_bytes(decompress(Path('research/single_nest/evidence/SEED2_CROSS_LEVEL_WATER_CUT.awstate.gz').read_bytes()))"
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v83.exe --model 138 --seed 2 --supply nearby --matched-cut out/cross-level-water.awstate --days 128.25 --step-hours 6 --segment-days 0.25 --seconds 420 --resume-dir out/supply-gap-study/forked-138/seed-2
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v83.exe --model 138 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-138/seed-2
```

The paired continuation reached day 150 with a living queen, ten
workers, 6,885 µg of absorbed sugar and 1,700 µg of retained water since
day 127. The fresh Physics 138 seed-2 run died from dehydration on day
102.45 after real prior sugar and water intake. At day 102 the queen held
27 µg of body water and the wick held 1,498,333 µg. Workers 8 and 23 held
100 µg and 38 µg of crop water and their mouths were outside the queen's
local visibility. Worker 10 was visible and could spare 8 µg, yet the
bounded encounter failed. The terminal replay records external collection
and zero oral water gifts to the foundress. It isolates a different
configuration from the successfully repaired day-127 encounter.

## Repeated surface conflict at the top of a return

The Physics 137 late continuation had no sugar receipt between day
201.50941 and day 223.23079, a 21.72136-day interval. Water was still
available. The foundress ultimately died of energy depletion on
day 230.46581. At day 210.38517 no new external collection had occurred
since the matched start. Worker 18 retained 448 µg of crop sugar at that
cut. Terrain and body geometry allowed its next connector leg, and worker
9 physically blocked the sweep. Worker 9 was still on the surface raster.
The earlier yield test examined only the exact entrance point, even
after a nearby returning carrier had entered the upper connector.

Physics 139 detects this qualified local return and finds a valid 2 mm
sidestep. The paired application replay still produced no movement by
either worker. The selection trace identified a second condition.
Worker 9 repeatedly proposed a move that would fail the actual body
clearance check. The earlier selection offered to yield only when the
current decision was already `Rest`. Physics 140 also considers the
existing sidestep when a worker at its familiar entrance cell is already
waiting and its proposed surface segment is physically blocked.

The cut is `evidence/SEED2_ENTRANCE_CONFLICT_CUT.awstate.gz`, uncompressed
SHA-256 `2872674a5121355e388753a70b6dfd9f61338c95fe46bbb09e39817df84b7bfd`.
The Windows Physics 140 build uses schema 133 and executable SHA-256
`c76ac751cfc45e2797690d910e83d1c2987e09fc9f2affb6dd6d017f0c11214d`.
Worker 9 committed the 2 mm sidestep in fact 4,323,704, then worker 18
committed the previously blocked leg in fact 4,323,724 and descended.
Worker 9 later collected 124 µg of sugar and 186 µg of water from actual
source 4. The twelve-hour replay shows the collection and ingress.
The observed window has no positive sugar transfer to the foundress.
The three-dimensional geometry and live traffic tests still apply at
every movement. The replay is in `out/supply-gap-study/route-timing/`.

The longer replay traced the carrier to a real mouth-to-mouth transfer.
The first positive sugar fact was 4,361,628, at 18,250,428,078 ms.
Worker 18 paid 100 µg to the foundress, about 20.32 simulated hours after
the matched cut. The selected state and committed history are identified
in `out/supply-gap-study/seed2-140-first-restored-sugar.jsonl`. By day
214.38517 the foundress had received 654 µg in 27 positive sugar doses,
absorbed all 654 µg and retained 225 µg of the wick's water. The next
four days recorded an additional 250 µg of retained wick water and no
additional sugar receipt. This isolates the repair to one observed
traffic failure. Continued replenishment is a separate outcome.

The Physics 137 matched control completed day 730. The foundress died
from energy depletion at 19,912,245,715 ms (day 230.46581). One worker
remained at day 730, with no year-two eclosures after the matched cut.
The Physics 140 matched continuation retains its own lineage and elapsed
time from the day-210.38517 input. Its intake summary excludes the
canonical prefix carried by that input.

```powershell
python -B -c "from gzip import decompress; from pathlib import Path; Path('out/entrance-conflict.awstate').write_bytes(decompress(Path('research/single_nest/evidence/SEED2_ENTRANCE_CONFLICT_CUT.awstate.gz').read_bytes()))"
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v85.exe --model 140 --seed 2 --supply nearby --matched-cut out/entrance-conflict.awstate --days 730 --step-hours 6 --segment-days 4 --seconds 1400 --resume-dir out/supply-gap-study/forked-140/seed-2
python -B -m tools.measure_supply_cycle --core out/m0-live-bin/antworld_m0_live_v85.exe --model 140 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-140/seed-2
```

The Windows Release application ran the focused departure, cross-level
oral contact and blocked-entrance replay tests. All three passed. The
tests check the matched canonical continuation after restoring a compact
snapshot during real motion. Day-zero comparisons for seeds 1, 2, 3, 17
and 29 confirmed that the physical inputs match Physics 109, apart from
the opt-in physics selection. An independent six-hour continuation of
the Physics 140 save matched the uninterrupted checkpoint, compact
restore and SQLite restore for the complete checkpoint and nine
canonical facts. The hashes and selected schema are recorded in
`out/supply-gap-study/save-smoke-140.json`.

Ten native ecological tests passed under Windows Debug with ASan/UBSan.
The targeted archived cross-level water replay also passed against that
instrumented executable.

The preceding release executable also passed the full 293-test native
regression. The live death-milestone check independently decoded the
cause, previous stage and retained terminal physiology from the
canonical death fact and terminal frame.

### Separate failures after the entrance opens

The Physics 140 day-zero seed-2 run reproduced the Physics 138 death on
day 102.45 (fact 1,175,356). The last 10.8 hours were replayed from the
verified day-102 snapshot. Worker 8 crossed out and back 42 times and
collected 5 µg of sugar plus 19 µg of water across three sources. There
was no delivery to the queen during that window. She absorbed the 63 µg
of sugar already in her crop, retained no additional water and died of
dehydration. At day 102 she held 27 µg of body water while the finite
wick still held 1,498,333 µg. The replay is in
`out/supply-gap-study/seed2-140-to-death/audit.json`. The separate
day-127 water intervention cannot serve as a day-zero success.

The day-218.38517 cut of the matched Physics 140 world shows a different
failure. The returning worker 9 remained on its fourth connector leg with
728 µg of payable crop sugar. Its next 0.25 mm descent was clear of terrain
and supported its own body. Worker 8 rested directly below it and blocked
the swept volume. Worker 31's separate next leg was incompatible with its
body posture at the wall. The next two hours recorded 240 `No legal step`
decisions for each of those workers, no exit, collection or return and no
sugar delivery to the queen. Allowing the worker to change height during
an oral encounter still produced no mouth route at that cut. A read-only
collision check found that worker 8 could descend by 0.25 mm and leave
worker 9's swept volume. The historical yield check considered horizontal
alternatives and did not admit that step.

The day-218.38517 compact input is preserved as
`evidence/SEED2_FLOOR_YIELD_CUT.awstate.gz` with uncompressed SHA-256
`c119c3e583ca24a4fabbd3c827f5bdd3add9ba1e3bb0f40cf2d0139afffbdf0f`.
Physics 141 uses the existing local yield transaction to consider one or
two terrain quanta downward after horizontal positions fail. It checks the
real blocked carrier's next leg, the yielding worker's own supported body
and the cleared swept volume. The descending carrier still owns its own
route. Existing physics versions retain their original yield choices.

The matched Physics 141 release run uses schema 134. Worker 8 moved at
18,869,018,525 ms (fact 4,631,200). Worker 9 committed the released step
8,305 ms later (fact 4,631,213). The pair repeated the release and reached
Y = -4.5 and -3.5 mm, respectively. The observed two extra steps by the
carrier used real body traffic and support checks. It still held 726 µg
after six hours and no oral sugar transfer to the queen occurred in that
window. The Physics 140 continuation later delivered another 826 µg of
sugar by day 222.38517, after the short blocked window. The latter is a
separate measured outcome with different subsequent events.

The first drop replays from 1 ms before its committed event with matching
frame bytes and canonical facts. The Windows Release binary SHA-256 is
`d798cba8497254124b036baceef28b72a3a534fbe654c6d1de2662b89f926b90`.
All 293 native Release tests and all four selected live-viewer regressions
passed with the rebuilt code. The paired movement record is
`out/supply-gap-study/seed2-141-chamber-yield.jsonl`.

### An offer rejected before it can become an action

The Physics 140 day-102 cut has a second observable bottleneck. Worker 23
held 38 µg of crop water and could see two lobes of the thirsty queen. Her
mouth was outside that worker's local view. A legal first step toward the
sensed body was available at `(0.625, -4, -0.375)` mm. The worker made nine
decisions in the first two hours without committing a movement or transfer.

The selector chose to approach worker 22 instead. It used a one-sided
mouth approach and passed `(1, -4, -0.25)` mm to the executor. The real
two-body encounter calculation required worker 22 to move first, with a
four-leg route. Worker 23 could not execute that path. At the starting
cut the losing attempt took precedence over the branch that considers a
checked step toward a visible foundress. The nine subsequent observations
establish no movement. They do not identify every internal candidate.

Physics 142 evaluates the same two-body encounter before selecting an
adult recipient. It chooses a movement only when the proposer owns the
first leg. Touching partners still use the ordinary resource transaction.
The frozen day-102 input is `evidence/SEED2_STALLED_ADULT_OFFER_CUT.awstate.gz`
with uncompressed SHA-256
`84ecc28860d9100079396c993495d50dba7bb1a2d27b8927fd808faa143114e6`.

With Physics 142 the same worker committed the previously available
movement in fact 1,144,155 at 8,812,842,773 ms. In the first two hours
the foundress received 143 µg of sugar and 1 µg of water from worker 16.
The first dose carried 99 µg of sugar and 1 µg of water
(fact 1,147,605). The subsequent replay recorded 253 µg of oral sugar
in total and no further water. The foundress died of dehydration at
8,853,120,000 ms (day 102.46667), 24 minutes after the prior control death.
The match removed the stationary offer block. It did not supply enough
water to keep the foundress alive.

The later movement cycle contains a committed approach to the depot and
an immediate return to a resting position. Worker 23 went up 0.5 mm in
fact 1,152,827 at 8,822,482,683 ms and reversed 53 ms later in fact
1,152,840. It held 35 µg of crop water and 2,000 µg of body water at the
cut. A read-only check found neither the queen's mouth nor any of her
body lobes visible at either end. The depot probe found the upward step
and the local wick probe found no available approach. A direct command
to feed the nearby queen from these positions would bypass the existing
local sensing and oral-access checks. The actual two positions and care
facts are in `out/supply-gap-study/seed2-142-wall-cycle.txt`.

The paired offer and chamber-yield replays both passed the Windows Release
live regressions. Each restores an actual compact save 1 ms before the
first newly committed movement and independently checks exact frame bytes,
canonical facts and the resource ledger. The Physics 142 executable has
schema 135 and SHA-256
`33028ff75569a53678b239f358aaca315724bdeb7d93d55947f86b3725523f5d`.
Its seed-2 absent-exterior control ran to day 730. The control queen died
of energy depletion on day 73.52361, with zero sugar intake, 825 µg of
water retained from the finite wick, three lifetime eclosures and zero
year-two eclosures. That experiment isolates the no-supply behavior.

All 293 native Windows Release tests passed on the rebuilt Physics 142
source. A day-zero input comparison independently checked all five
original seeds against Physics 109. Ant states, geometry, surface, food
stocks, introductions and other model flags were equal. The native
six-hour continuation from a day-two state matched after compact and
SQLite restore, with the same frame and eight committed facts. The
remaining evidence is in `out/supply-gap-study/save-smoke-142.json`.
Both original five-day terminal replays also matched each daily frame
and the complete canonical digest under the new executable. See
`out/supply-gap-study/legacy-terminal-equivalence-142.json`.
The full live-viewer test attempt encountered WinError 10013 for its
loopback socket in this environment. Its expectations for the enhanced
death event were corrected and independently rerun successfully.
Windows Debug with ASan/UBSan also passed ten native ecological tests
and both targeted archived Physics 142 replays. The instrumented build
and temporary regression archives were removed after verification.

### Recurrence after the late entrance repair

In the Physics 140 late continuation, the queen absorbed 2,057 µg of
sugar and retained 1,596 µg of water after the day-210.38517 cut. She
died of energy depletion at 20,474,362,427 ms on day 236.97179. The
longest interval between positive sugar receipts in this continuation
was 8.37794 days. The final positive sugar receipt came on day 236.44993.
The intervention extended survival by about 6.51 days compared with
the Physics 137 matched trajectory. It demonstrated actual transport
and a resumption of intake, followed by another supply failure.
The Physics 140 continuation reached day 730 with three living workers
and zero year-two eclosures. The sealed continuation is
`out/supply-gap-study/forked-140/seed-2/receipt.json`.
The separate day-zero Physics 140 seed-2 run also reached day 730.
Its queen died on day 102.45, and the run ended with eleven lifetime
eclosures, three living workers and zero year-two eclosures. The sealed
record is `out/supply-gap-study/panel-140/seed-2/receipt.json`.

### Day-zero repeat with the checked adult offers model

The independent Physics 142 seed-2 trajectory took a different route
before day 102. Replaying its own day-102 compact save for one day
recorded 15 µg of oral water from worker 8 and 48 µg from worker 17.
The foundress absorbed 293 µg of sugar and 63 µg of water over that
day. She was alive at day 103 with 123 µg of body water. The paired
day-102 transplant from Physics 140 and the trajectory run from day
zero are separate outcomes. The audited one-day continuation is
`out/supply-gap-study/seed2-142-fresh-day102/audit.json`.

At the verified day-150 boundary the same day-zero trajectory had a
living foundress, eight living workers and nine lifetime eclosures.
The foundress had absorbed 30,117 µg of sugar and retained 6,415 µg of
water. The largest interval between observed positive sugar receipts
so far was 2.54733 days. The largest interval between positive water
receipts was 1.42928 days. These are inter-receipt intervals with the
day-150 endpoint specifying the observation window.

```powershell
python -B tools/build_m0_live.py
python -B -m tools.measure_supply_cycle --model 142 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-142/seed-2
```

Each segmented run validates its compact snapshot hash, restores the
native frame, and checks all ledgers before replacing the previous
segment. It records cumulative real intake, larval and worker stage
transitions, and the exact cutoff. Only the latest continuation and, if
requested, the first pre-death cut are kept. History compaction during
advancement does not change the committed simulation trajectory.

### Seed 29 retains a distinct hydration failure

The Physics 142 day-zero seed-29 foundress died of dehydration on day
117.73333 (fact 2,200,481). Her final positive sugar receipt occurred about
14.84 minutes before death. Her final water receipt preceded death by
2.26239 days. The replay from day 114 confirms that workers 9, 10, 16, 19,
20 and 21 continued to withdraw real water from the wick during the
terminal interval. Worker 10 also collected 100 µg of exterior water on
day 117.69245. The queen received no water during these later withdrawals.

At the day-117 cut the queen had 44 µg of body water and no crop water.
Worker 8 could reach her mouth and held sugar. Its crop contained no water.
Workers 9, 16, 20 and 21 held a combined 95 µg of crop water. Their mouths
were outside her direct local view. The queen could sense the wick and
the current route search found no approach. Of the workers that could
sense her mouth, worker 8 had 20 physically legal tested displacements.
None opened a full path for the queen to the wick in the frozen geometry.

Two separate prototypes at the same day-117 cut tested a connected
route cue for a locally needed wick and a higher-priority approach by a
worker carrying water without sugar. Both left the queen's death time
unchanged. The first reproduced the original death fact. The second
changed worker decisions without establishing hydration. Both hypotheses
remain outside the live model. The input compact SHA-256 is
`be05374376e18253fe0cd9023245e3f0baea24da27af70eede7b503eb4b6924b`.
Local receipts are in `out/supply-gap-study/seed29-142-to-death/`,
`out/supply-gap-study/seed29-wick-path-prototype/` and
`out/supply-gap-study/seed29-water-offer-prototype/`.

At that cut a supported stance change could bring the queen's mouth
into sensory range for workers 9 and 21. The queen herself had zero
admissible first steps in the enumerated local set. A separate prototype
turned a real head-lobe cue into a checked approach by worker 21. It
changed her water collector's movement and yielded real exterior pickups,
including water source 7. The worker still made no water transfer to the
queen. The queen died at the original time. A second trial added a
nutrient-specific oral berth yield and protected that yield from an
immediate meal proposal. It reproduced the same terminal result. These
trials separate acquisition and expanded perception from actual mouth
contact. Neither trial was adopted. The cut, probe and audit receipts
remain under `seed29-142-terminal-cuts/`, `seed29-head-lobe-prototype/`
and `seed29-nutrient-berth-prototype/` in the local study directory.

### Seed 2 terminal replay after day 180

The Physics 142 day-zero seed-2 foundress died from dehydration on day
181.23333 at 15,658,560,000 ms (fact 3,159,299). She absorbed 37,666 µg
of carbohydrate and retained 8,152 µg of water before death. The last
positive transfer of carbohydrate preceded death by 3.57148 days. The
last positive water receipt preceded death by 2.4 days. These terminal
intervals extend past the last receipts. The earlier maximum of 2.54733
days measures completed intervals between carbohydrate receipts.

During the exact day-180-to-death replay no worker exited or returned
across the surface plane, collected food, delivered food to the depot
or transferred food to the queen. Worker 8 drew 30 µg of water from the
wick in 30 actual intake events. Workers 8, 17 and 27 still held water
at the start. Workers 17 and 27 each absorbed 30 µg of crop water for
themselves during the replay. The foundress did not reach the wick.
The replay source and matched test fixture use the same compact bytes
with SHA-256
`36859561091f755a7b641ed05e158de8929744aeae33ca17bf87acf06a9e3580`.
The committed evidence is summarized in
`out/supply-gap-study/seed2-142-fresh-terminal/audit.json`.

At the day-180 cut worker 17 was on its inbound connector with a paid
crop load and 56 µg of external cargo. Its next 0.25 mm horizontal leg
passed terrain and body checks. The sweep was blocked by worker 27's
occupied space. Worker 17 made 3,552 `No legal step` decisions during
the replay. The old yielding policy tried horizontal berths. Its small
downward recovery applied to a descending carrier. A local sweep probe
found a supported upward movement of 2 mm by worker 27 that cleared this
horizontal leg. The report does not treat a successful probe as a move.

### Checked upward yielding at a chamber return

Physics 143 adds the supported upward alternative for a nearby idle
worker that obstructs a horizontal return leg. It applies after the
existing horizontal alternatives fail. The worker uses the same local
candidate range, body checks, transit ownership, movement time, and
transaction finalization as the existing yield. Both sweeps must clear.
An active task retains its movement lease. The worker neither changes the
returner's private trace nor assigns it a destination. The alternative is
an `ENGINEERING_FIXTURE` and preserves the existing resource ledger and
death conditions. Schema 136 identifies the explicit opt-in semantics.

The exact day-180 intervention recovered both deliveries and oral intake.
In the initial checked replay worker 27 completed its first yield for
worker 17 at 15,553,009,193 ms (fact 3,131,626) and the carrier delivered
its first load at 15,553,040,575 ms (fact 3,131,652). Worker 17 gave the
queen 91 µg of sugar and 9 µg of water in its first positive meal at
15,608,172,045 ms (fact 3,141,151). Worker 27 also later fed the queen.
By day 181.25, the foundress had absorbed 339 µg of sugar and retained
191 µg of water after the cut. The control died before that endpoint.
The matched intervention tests the specific cause of one supply gap.
Independent runs from day zero cover the original five seeds.

The Windows Release executable for Physics 143 has SHA-256
`cd461ffe388cb38e053bd3c2f62a81240e96302893f9de0befc91a08863bf560`.
The compact example used by the versioned regression is
`research/single_nest/evidence/SEED2_WALL_YIELD_CUT.awstate.gz`.

At the day-192 continuation boundary, the matched run was still alive.
Since the day-180 cut she had absorbed 3,123 µg of sugar and retained
779 µg of water, including 754 µg accepted in oral transfers and 25 µg
drawn from the finite wick. Workers made additional collections from
the initial nearby carbohydrate, dry protein and both water sources.
The same continuation retained a living queen at day 240, with 16,490 µg
of sugar absorbed and 4,120 µg of water retained since the switch. It
included additional egg laying. The surviving cohort and the duration
of each receipt gap require the longer endpoint.
All 293 Windows Release native tests passed. The targeted archived
chamber-yield and blocked-offer replays passed, including split
advancement, compact restoration and canonical fact equality. A
read-only recheck of the original Physics 109 and 110 terminal cuts
matched the daily checkpoint hashes and canonical suffix hashes for
each of their five days before death. The Physics 143 absent-exterior
control reached day 730. Its foundress died at day 73.52361 after zero
sugar uptake, 825 µg of retained wick water and three eclosures. There
were zero year-two eclosures and zero workers at the endpoint.

```powershell
python -B tools/build_m0_live.py
python -B -m unittest op0.tests.test_live.LiveTests.test_worker_climbs_to_clear_a_horizontal_return_leg
python -B -m tools.measure_supply_cycle --model 143 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-143/seed-2
```

### A refill and floor-descent cycle found in the two-year continuation

Continuing the original Physics 142 trajectory after the queen's death
exhausted the 30-minute segment budget. The verified boundary remained
day 192, with the last evaluated sample at day 192.75. An eight-minute
retry toward day 192.75 stopped at an in-memory sample on day 192.5.
The compact day-192 boundary was intact after both attempts.

A bounded timestamp-by-timestamp diagnostic isolated a distinct
navigation cycle at 16,642,400,837 ms on day 192.62038. Worker 20 had
95 µg of crop sugar and no payable acute sugar or body-water shortfall
at the cut. It descended from the wall in two committed depot-approach
legs, moved laterally to its remembered refill area, and climbed back to
the previous height. These four poses repeated. The remembered berth
and a valid movement segment did not establish a usable continuation to
the surface. Of 22 physically legal alternatives in the local probe,
zero qualified as departures. The old refill review still accepted a
climb that immediately handed control back to the floor approach.

In the first 15 simulated seconds from this exact cut both Physics 142
and 143 committed 2,781 facts, including 193 movements by worker 20
among four positions. Physics 144 checks the departure from a proposed
upward refill stance for a collector with a partial sugar crop. It may
choose another checked height on the same reach. When none is suitable,
the worker retains the ordinary local choices. This is an
`ENGINEERING_FIXTURE`. Successful short descents, collision checks and
normal intake and depletion continue intact.

The matched regression observed four movements and preserved the first
two descent legs in the 15-second window. It verifies the same terminal
state and canonical facts after splitting the advance and restoring
immediately before the first move. The prototype continued from the
cut to day 193 in 23.71 seconds of wall time with 9,787 facts. It did not
produce a new departure by worker 20 in that window. The control facts,
configuration and failed budgets remain separate from the checked climb
trajectory. The queen was already dead in this post-mortem replay.

The archived input fixture `SEED2_REFILL_CLIMB_CUT.awstate.gz` expands to
a compact snapshot with SHA-256
`473e2096f6b8b8c54598716f0810605c2c21c1e2a954e9df2738858fb25cee5c`.
Physics 144 uses schema 137 and the same fact payloads. Its Windows
Release binary has SHA-256
`638811eca8e76fab89826cb6b689c69088d68323f578d3992b8e71f2fa26df7f`.
The old control exhibits the same repeat in the versioned executable.

The combined Physics 144 policy was also restored at the actual
day-180 horizontal return blockage. At day 181.25 the queen was alive
with 339 µg of carbohydrate absorbed and 191 µg of water retained since
the cut. This reproduced the observed intake of the original passage
repair. `out/supply-gap-study/same-state-144-yield/receipt.json` identifies
the matched source, world, resource ledger and continuation state.

All 293 Windows Release native tests passed on Physics 144 source.
The two archived live regressions for passage yielding and refill climbs
passed on that executable. Windows Debug with ASan and UBSan passed
the ten native `ECO_CLOSURE_` tests and the refill climb replay. Compact
and SQLite continuation of a separate 144 world produced the same
terminal frame and eight new canonical facts. Initial resource stocks,
ants and geometry match the original Physics 109 inputs for all five
seeds. The original 109 and 110 five-day replays retain their ten daily
frame hashes and corresponding canonical suffixes under this executable.
The 144 no-exterior control reached day 730 with the same death on day
73.52361, zero sugar absorbed, 825 µg water retained and zero second-year
worker eclosures. These checks cover the specified engineering cases.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_refill_climb_checks_departure_before_reversing_a_descent
python -B -m tools.measure_supply_cycle --model 144 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-144/seed-2
```

### Residual sugar after a pure-water trip

The paired Physics 143 seed-2 trajectory from day 180 ran to day 730.
It had eight additional eggs and one additional worker eclosure after
the switch. The queen died of energy depletion on day 266.20306. Her
absorbed sugar and retained water since day 180 were 19,738 µg and
5,799 µg. At day 730, two living workers remained. No worker eclosed
during the second year. This trajectory grew from an observed late cut.
The independent day-zero Physics 143 founder died from dehydration
earlier, on day 147.96667.

The final 2.20306 days of the matched 143 trajectory were replayed
exactly. The only positive queen sugar transfer was 6 µg from worker
20. The queen absorbed it and separately retained 150 µg of wick water.
Worker 20 made 162 surface exits and 161 returns with no new food pickup.
Seven other workers each recorded approximately 6,345 `No legal step`
decisions. Several already carried sugar. The main nearby food still
had more than 321 mg of carbohydrate at the initial cut. Switching to
Physics 144 at day 264 reproduced the same time and cause of death.

Food source 4 and several workers shared the same raster cell. A core
decision trace confirmed that their proposed actual approach to the
feeder's physical position was blocked. Worker 9 held about 643 µg of
sugar and had a clear approach to its own nearby entrance. The original
fallback rejected a return because its last recorded collection, source
6, contained only water. This mixed up the type of the most recent
pickup with the worker's actually payable crop inventory.

Physics 145 allows the existing blocked-feeder fallback to use paid
crop sugar regardless of the most recent source's type. It still
requires an actual blocked approach, the collector's private return
route, local reach, body and terrain clearance, and giftable sugar.
No food moves until the ordinary collection, return and contact
transactions commit. This is a versioned engineering candidate in
schema 138.

The matched prototype from day 264 saw worker 9 cross underground at
22,809,617,482 ms (fact 35,553,056). Three subsequent oral receipts from
worker 9 totaled 288 µg of sugar. The first was 100 µg at 22,812,606,294
ms (fact 35,556,760). With a later 2 µg transfer by another worker the
queen absorbed 290 µg of sugar. She also retained 175 µg of water from
the finite wick and survived through day 267. The fixture
`SEED2_PAID_SUGAR_RETURN_CUT.awstate.gz` expands to a compact snapshot
with SHA-256
`db262ae8ba33928267df2add5b26a7b03299c640d346b05bf89c83584e5ac6d0`.
The observation comes from a matched engineering replay. Its terminal
survival and day-zero behavior need separate longitudinal measurements.

The Physics 145 Windows Release executable is
`out/m0-live-bin/antworld_m0_live_v90.exe` with SHA-256
`9826db844c864edb32372b77b16e560734350ac8f6bf4e1f27a5ed012dc2565a`.
Its archived test also observed the three original payments in order
and checked a deterministic continuation from just before the return.

The fresh Physics 144 seed-1 founder died at day 146.42937 from energy
depletion. Its last five days included no new surface exit, collection,
return or positive sugar receipt. The queen retained 325 µg of wick
water in that interval. This failure is preserved independently of the
matched seed-2 repair. Its summary is in
`out/supply-gap-study/seed1-144-fresh-terminal/audit.json`.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_blocked_feeder_returns_payable_sugar_after_a_water_trip
python -B -m tools.measure_supply_cycle --model 145 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-145/seed-2
```

### Check the actual approach to a same-cell feeder

The first late repair sends back usable sugar already in workers'
crops. The terminal trace also showed five workers repeatedly selecting
food source 4 in their own raster cell. The food cue had a raster
distance of zero. The direct physical approach was blocked in every
one of the recorded choices. Nearby workers still had admissible
alternative landings. The source position, the feeder's stored mass,
and the candidate locations were unchanged during the paired tests.

A separate cue-only intervention treated those locally sensed foods
as temporarily unavailable when neither immediate contact nor the
actual approach satisfied clearance. It resumed 73 exterior pickups
over three days from the same cut. The queen absorbed 973 µg of sugar,
retained 259 µg of water, and was alive on day 267. The recorded actions
are in `out/supply-gap-study/seed2-late-feeder-prototype/audit.json`.

Physics 146 adds that check to the existing paid-return policy. It
checks same-cell cues for unloaded foragers and keeps the remaining
local cues and ordinary program choices. A cue that cannot be reached
on this wake may re-enter the next local observation. It receives no
guarantee of contact or pickup. The rule retains the existing movement,
collision, timing, crop capacity, transfer and death transactions.
Physics 146 uses schema 139 and the original fact payloads.

In the paired six-hour intervention worker 17 collected 310 µg of
carbohydrate and 464 µg of water from the original nearby food, ingested
from its cargo, and crossed underground at 22,825,403,013 ms. The next
positive oral transfer to the queen contained 10 µg of sugar and 43 µg
of water. Across the six hours the queen absorbed 169 µg of sugar and
retained 94 µg of water, including the ordinary wick supply. The audit
is in `out/supply-gap-study/seed2-late-combined-surface-prototype/`.
The unmodified control produced no new pickup in its full terminal
replay. The 146 regression uses the same day-264 compact fixture as
the 145 blocked-return experiment and checks the new committed chain.

The Physics 146 Release executable has SHA-256
`a78aab5239eb5bda63c64f71e56d01fd7726c2daca0a7f15680811a921a69db1`.
All 293 native Windows Release tests passed. The three archived live
tests for surface collection, paid sugar return and refill climbs
also passed on this executable. In a Windows Debug build using ASan
and UBSan, ten native `ECO_CLOSURE_` cases and the archived surface
collection and paid-return Python tests passed. The two Python tests
took 1,021.349 seconds. The current viewer selects the same
physics and schema through the local API. Both compact and SQLite
restore matched a six-hour continuation and eight canonical facts.
The two historical five-day terminal replays matched every daily frame
and canonical suffix. Five independent day-zero cases verified equal
initial physical inputs with Physics 109 before the new trajectories.

The absence of exterior supplies remains a negative control. With
the same finite founding wick, the Physics 146 seed-2 control reached
day 730 after the queen died on day 73.52361. It absorbed zero sugar
and retained 825 µg of water. There were no year-two eclosures and no
workers at the endpoint. The run's compact slot and audit receipt are
in `out/supply-gap-study/panel-146/negative-absent/`.

The preceding Physics 145 paired continuation from day 264 also reached
day 730. It gained access to the stored crop sugar and then failed to
maintain intake. The queen died from energy depletion on day 267.17400.
The continuation ended with one worker and zero year-two worker
eclosures. This remains a separate result in `forked-145/seed-2/`.

The fresh Physics 146 seed-17 run exposed a distinct terminal access
failure. Its foundress died from dehydration at 7,564,320,000 ms
(day 87.55, canonical fact 1,333,508) with about 1.11 billion nJ
remaining. A replay from its day-84 compact reproduced that fact. The
last sugar and water gift was 11 µg and 2 µg from worker 10 on day
85.23063. Worker 20 subsequently took 275 µg in twelve debited wick
sips. The queen had no later oral or wick intake. At day 86 she could
sense the wick but the current local plan had no admissible first
step. On day 87 worker 19 could offer 13 µg of water and the pair could
sense one another's mouths. The bounded contact planner found no
complete route. On day 87.5 the queen had 3 µg of body water and no
crop water. The exterior food stock and the finite wick still held
material. Read-only pose searches identify access at those cuts and
do not exhaust all coordinated routes. This remains an observed
negative result for the new surface plan.

The day-84 compact input has SHA-256
`1ac32c8b29cd2d877f7449e3156b4d8bf0cf25e2d2d1ea5bd9679cdefcf437e2`.
The canonical audit receipt is
`out/supply-gap-study/seed17-146-terminal/audit.json`. It covers
3.55 days and includes the last positive water transfer and the lethal
event.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_blocked_surface_cue_does_not_prevent_new_collection
python -B -m tools.measure_supply_cycle --model 146 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-146/seed-2
python -B -m tools.trace_foundress_supply --model 146 --seed 17 --snapshot out/supply-gap-study/panel-146/seed-17/before-queen-death.awstate --stop-ms 7564320000 --step-hours 3 --out out/supply-gap-study/seed17-146-terminal
```

## Backtracking through the occupied return passage

At the seed-17 day-86 cut, workers 8 and 14 had valid terrain and
anatomical sweeps toward their fixed inward connector waypoints.
Worker 9 blocked both translated bodies. Each returner recorded sixty
foraging decisions and sixty committed rests in the subsequent half
hour with no translation. Worker 8 owned 136 µg of dry protein cargo.
Worker 14 still carried the liquid it had previously ingested in its
crop. Its external cargo was empty. Physical visibility and attempted
activity therefore did not represent new delivery.

A read-only pose experiment found a wick route when other adult
bodies were excluded from the probe. Excluding any one adult did not
yield a complete route. Among the tested pairs, excluding both 8 and
10 exposed a first wick leg. These are counterfactual clearance
checks. A separate relaxation of the idle excavator's yield
eligibility did not change the day-87.55 outcome. The two blocked
animals were foragers, not excavators.

Holding each forager's current alignment still clipped worker 9.
The sampled horizontal clearance steps offered worker 9 no exit from
its current position. The two returners each had a legal reverse step
along their own traversed route. The position and clearance audit is
in `out/supply-gap-study/seed17-146-geometry-probe/`. The unsuccessful
yield experiment is in `seed17-146-idle-wick-trial/replay/audit.json`.

Physics 147 (`inbound-backtrack`, schema 140) adds a retreat option for
a returner without external cargo. After a blocked inbound review,
the worker can select its previous physical waypoint if the standard
clearance checks pass. That ends the current inbound attempt and
allows the worker to follow the same connector outward, find
resources and re-enter through ordinary decisions. Actual freight
keeps its delivery obligation. No other worker is moved by this
decision. No nutrient or source position changes at the transition.

The matched prototype from day 86 recorded the first reverse movement
by worker 14 at 7,430,406,947 ms (fact 1,280,950). After retreating,
worker 14 made new water collections from the mixed feeder and both
outdoor water sources. It ingested these resources and crossed back
underground. Its first positive water transfer to the foundress paid
48 µg at 7,456,500,623 ms (fact 1,341,341). The other workers also
made real oral transfers. At day 88 the foundress was alive, with
171 µg of body water after taking up 198 µg of water and 680 µg of
sugar in the two-day interval. No additional water was supplied to
the world. The audit is in
`out/supply-gap-study/seed17-146-retreat-trial/replay/audit.json`.
The committed-fact test uses the same day-86 compact input with
SHA-256 `5cf44c1bdac189074e0c19aa0f01b21c8b088bfafc691e46a49f678eeb1e6b42`.

The independent day-zero Physics 146 seed-2 trajectory absorbed sugar
and retained water through day 150. It subsequently died from
dehydration at day 150.48333 (fact 3,341,099). The exact replay from
day 150 had no new collection, surface crossing or oral gift. At
day 150 the foundress had 29 µg of body water and could sense the
wick but had no viable first step. Worker 17 carried 25 µg of crop
water. An offer geometry query could sense the foundress but could
not find a complete contact route. There was no active forager at
the cut. This failure is distinct from the seed-17 connector blockage.
The limited terminal observation is in
`out/supply-gap-study/seed2-146-terminal/audit.json`.

The Lasius niger founder in the matched seed-17 backtrack experiment
survived the original terminal interval. She later died from
dehydration on day 103.38333. The day-102 terminal replay recorded
79 sugar gifts totaling 392 µg from worker 11, which had no crop
water at the sampled cuts. Worker 19 took 33 one-microgram sips at
the wick. Workers 10 and 19 each held 25 µg of crop water at day
102, but neither could sense the foundress's mouth there. The
foundress received one further 4 µg water gift, from worker 18.
Her last sugar gift was about five minutes before the lethal event.
The wick retained more than 1.498 g of water. The trace therefore
demonstrates that the restored sugar transfer schedule can persist
while water access to the foundress still fails. The day-102
boundary and terminal replay are in `forked-147/seed-17/` and
`seed17-147-matched-terminal/audit.json`.

A separate prototype tried a verified wick-clearance move ahead of
a dry sugar offer to the foundress. It reproduced the seed-17 death
at day 103.38333. That change is excluded from the model. A matched
probe switching the Physics 146 seed-2 day-150 cut to Physics 147
also reproduced the day-150.48333 dehydration event. The scoped
backtrack rule does not produce new care or water when no inbound
traffic is active.

The Physics 147 Windows Release executable is
`out/m0-live-bin/antworld_m0_live_v92.exe` with SHA-256
`dd830650dd3fd39d909b1c551cb7a91db4de7acd604f264c1eef2be77b4a41a0`.
All 293 native Release tests passed and the archived backtrack live
test passed. The latter compares control and treatment at the same
cut, verifies the reverse movement, new collection, return and
oral water transfer, and checks byte-identical continuation after
saving in the first reverse action. The same physical inputs,
foundress reserves and release reserves were verified at day zero
for seeds 1, 2, 3, 17 and 29 under Physics 109, 146 and 147. The
small smoke receipt also records ten byte-matched continuation
facts for the Physics 147 compact and SQLite loads. The observer
shows the new option only when the installed core supports it.
The Windows ASan and UBSan Debug build passed ten native ecological
closure tests and the same archived backtrack live test. The latter
took 751.152 seconds. The new executable reproduced both five-day
terminal intervals for Physics 109 and 110 with byte-matched state
and canonical facts at every daily cut. The proof is
`out/supply-gap-study/legacy-terminal-equivalence-147.json`.

The Physics 147 no-exterior-supply control reached day 730.
The seed-2 foundress died on day 73.52361 with zero absorbed sugar
and 825 µg of retained water from the finite wick. There were three
worker emergences, none in year two, and no workers alive at day
730. The unchanged control complements the physical input and
ledger comparisons.

## Level movement at the shaft lip

The Physics 147 day-zero seed-2 trajectory had a second sugar
interruption. The last oral sugar gift was on day 136.78671.
At day 150 the unfinished interval measured 13.21329 days, even
though the longest completed interval had measured 0.54169 days.
The exact days 138–150 replay observed zero positive queen sugar
transfers and 748 µg of retained water. Workers 9 and 24 held
575 and 673 µg of crop sugar at day 150. They had spent much of
that interval resting at the shaft entrance. The replay recorded
34,559 and 34,558 `No legal step` decisions for those workers.
The near feeder contained 194,719 µg of carbohydrate at the cut.

At the day-150 cut worker 9 was on the surface and trying to reach
its connector entrance. Worker 24 was trying to leave through a
level segment at y=0.5 mm. Its planned segment and the incoming
worker's segment passed the terrain and anatomical checks in
isolation. Present bodies blocked both movements. The existing
local yielding rule recognized an outbound neighbor only when its
next leg gained height. It did not consider an otherwise clear
horizontal leg in this junction.

Physics 148 (`horizontal-lip-yield`, schema 141) checks for a
locally visible outbound connector step in the layer between
the terrain surface and the navigation raster. An entering
worker may use the existing swept-body sidestep if the target leg
was blocked by its own body and the sidestep clears that leg.
The same check still governs ascending workers. The motors keep
their private connector paths and only execute verified movement.

In the paired prototype worker 9 made the first sidestep at
12,960,015,302 ms (fact 5,395,149). Worker 24 later crossed
underground at 12,960,038,813 ms (fact 5,395,291). It paid a
first sugar gift of 100 µg at 12,967,727,861 ms (fact 5,411,114),
then made further ordinary gifts. The foundress absorbed 1,026 µg
of sugar and retained 318 µg of water over the three-day trial.
The terminal state included 200 µg of body water. No material was
introduced by the yield rule. The original day-150 compact has
SHA-256 `b20c6261df45b9ab259e802b047820a8576f20a86ec1225088f7ac0d8191170e`.
It is stored as `SEED2_HORIZONTAL_LIP_CUT.awstate.gz` for the
automated paired replay. The audit receipts are
`out/supply-gap-study/seed2-147-supply-lapse/audit.json` and
`out/supply-gap-study/seed2-147-horizontal-lip-trial/replay/audit.json`.

The original day-zero Physics 147 seed-2 trajectory completed all
730 days. The unfinished sugar interruption became a terminal
27.33627-day gap. The foundress died from energy depletion at
14,180,225,548 ms on day 164.12298. Its exact final five days
showed no new exterior pickup or positive sugar receipt and
300 µg of retained wick water. Return crossings still occurred,
so movement across the surface plane alone does not establish
resupply. The near feeder still contained 215,719 µg of sugar.
The full trajectory recorded 10 worker emergences, zero in the
second year and one worker alive at day 730. Its receipt and
terminal audit are in `panel-147/seed-2/` and
`seed2-147-terminal/audit.json` below the study output directory.

The official Physics 148 replay test passed with the same source
and first contact gift. It restored the pending sidestep and
reproduced the terminal frame and canonical facts. The inherited
Physics 147 backtrack regression passed on this executable too.
The Windows Release native suite passed 293 tests. The executable
`out/m0-live-bin/antworld_m0_live_v93.exe` has SHA-256
`c62660d9dd9318c3590f550bc56d5b514a8271d5a3dbbfd3f0ffa3625e795727`.
The input and save smoke in `save-smoke-148.json` independently
matched the five original seeds, founding reserves, terrain and
sources with Physics 109 and 147. Physics 148 compact and SQLite
loads gave identical frames and ten continuation facts. Its option
is available to the observer when using this executable.
The Windows Debug ASan and UBSan build passed all ten native
`ECO_CLOSURE_` tests and the archived shaft-lip regression. The
Python regression took 59.105 seconds on that build.

In the day-150 paired Physics 148 continuation, the foundress
absorbed 3,711 µg of sugar and retained 926 µg of water through
day 162. The study retains that continuation separately from the
five independent day-zero trajectories. The no-exterior-supply
seed-2 Physics 148 control completed day 730, with the same
day-73.52361 energy death, zero sugar absorption, 825 µg of
wick water, three lifetime emergences and zero year-two emergences.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_level_approach_at_shaft_lip_reopens_sugar_delivery
python -B -m tools.measure_supply_cycle --model 148 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --retain-death-cut --seconds 1800 --resume-dir out/supply-gap-study/panel-148/seed-2
```

## First later-year emergence in a matched continuation

The Physics 146 seed-2 continuation beginning at the observed
day-264 Physics 143 cut passed the year boundary with the queen
alive. By day 389 it recorded one worker emergence after day 365,
four since the model switch, 37,082 µg of absorbed sugar and
8,485 µg of retained water since that switch. Native ledger checks
and the compact reload matched the recorded state. This outcome
has a shared day-264 input with the terminal Physics 143 and 145
controls. The five independently initialized Physics 148 trials
have separate roots. The day-389 outcome witness is
`out/supply-gap-study/seed2-year-two-witness/` with compact SHA-256
`8c1bbc2cee893829226a31a536ccb1687ca76f3b8ac4614b0f29bc0a55367257`.

## Loaded worker waiting at an uncommitted entrance

The day-zero Physics 148 seed-3 run exhausted the queen's energy on day
163.05231. She absorbed 26,301 µg of sugar and retained 6,896 µg of water
over her life. Her last positive sugar receipt preceded death by 22.1195
days. The exact terminal replay starts on day 162 and observes no fresh
exterior collection, inward crossing, or oral sugar. It observes 75 µg of
wick water and 46,704 chamber movements by worker 8, mostly climbs along
its connector followed by backtracking. The exterior still held sugar.

At the replay cut, worker 9 had 416 µg of crop sugar on the surface and
its next inbound movement was blocked by worker 12. Worker 12 had 51 µg
of crop sugar and its next inward leg was blocked by worker 24. Worker 24
carried 147 µg of protein as physical cargo and still had the outbound
connector flag. Its attempt to initiate the return had yet to commit a
step. The existing clearance probe found a legal sidestep for worker 24.
Selection withheld that check because it required either a committed
inbound flag or an empty worker. The cut is archived as
`evidence/SEED3_LOADED_ENTRANCE_CUT.awstate.gz`. Its uncompressed SHA-256
is `81d6b60398cc003a8debf07f7058701649a57c2ea23b43ea0556fee0b449a2e9`.

Physics 149 (`loaded-entrance-yield`, schema 142) permits the existing
local clearance check during a blocked, loaded return attempt at the
worker's known entrance. The worker must have reached the surface end
of its connector, be at its own home cell, have observed an obstruction,
and be proposing an inbound step. Any sidestep keeps the connector and
actual load. It uses the same reach, sight, terrain and body sweeps.
Ordinary return and oral payment can follow when the route is open.

The paired prototype executed worker 24's sidestep at 13,996,829,227 ms
(fact 16,988,078). Worker 12 advanced in fact 16,988,096 and worker 9
crossed underground in fact 16,988,620. Worker 12 paid 51 µg of sugar
to the foundress at 13,997,754,213 ms (fact 16,991,892). This happened
within 16 simulated minutes of the original cut. Worker 24 subsequently
returned with its load and made a 100 µg sugar gift of its own. By day
165 the foundress had received 1,153 µg of sugar from four workers and
was alive past the original death. The observations are in
`out/supply-gap-study/seed3-loaded-entry-trial/audit.json`. The archived
regression compares the Physics 148 control and checks compact restart
immediately before the clearance move.

The final Physics 148 binary also replayed the original Physics 109 and
110 terminal intervals with the same state and canonical fact digests at
all ten daily cuts. The proof is `legacy-terminal-equivalence-148.json`.
In the separate matched run from the original seed-2 day-49 Physics 109
cut, Physics 148 advanced to day 72.78845 with the queen alive. From that
cut she received 7,244 µg of sugar in 618 transfers, absorbed 7,161 µg,
and retained 1,257 µg of water. The first new sugar transfer was about
43 minutes after the cut. This is a paired repair of the original
interruption. Its receipt is `seed2-legacy-gap-148/receipt.json`.

## Local entrance clearance at and below the raster

Two independently initialized seed-2 runs reached day 730 with no
second-year worker emergence. Physics 148 recorded the queen's energy
death on day 232.85549 after a final 21.85116-day sugar gap. Physics 149
recorded energy death on day 137.32383 after a final 28.58051-day gap.
The two histories use the same sources and initial budgets. The newer
policy changes which workers and trajectories later arrive at the shaft.

The day-228 Physics 148 replay had no collection, inward crossing or
positive queen sugar transfer until death. It observed 300 µg of wick
water. Workers 8, 9 and 20 held 418, 520 and 434 µg of sugar at the cut.
Worker 20 already occupied its exact entrance point. Its next descent
was blocked, and its body obstructed the sweeps of workers 8 and 9.
Its checked sidestep was excluded from the return review by the exact
entrance equality. A Physics 149 fork alone reproduced the death at
the same timestamp.

At the day-126 Physics 149 cut, worker 20 held 591 µg of crop sugar
and was already below the raster. Worker 9 held 621 µg and physically
blocked worker 20's next horizontal step. The direct mouth-to-mouth
line was occluded. The other worker's body segments were visible at
4.26–4.50 mm, within the existing 6 mm perception range. The native
geometry probe found a collision-checked surface sidestep for worker 9.
Food was present at the original sources in both terminal replays.

Physics 150 (`entrance-queue-clearance`, schema 143) considers the same
existing sidestep when the actor's inbound leg at the exact entrance is
blocked. This surface action keeps the connector cursor at the entrance
instead of consuming an underground leg. Checkpoint validation uses the
same allowed local directions, distances and action mode before a
pending sidestep can be restored. The local query accepts a visible body
segment when terrain occludes a neighboring worker's mouth. A proposed
sidestep must still clear the other worker's real swept movement and pass
its own terrain and body checks. Gift payment still requires mouth contact.

In the paired prototype from day 228, worker 20 sidestepped in fact
19,940,517, then workers 8 and 9 crossed in facts 19,940,787 and
19,940,841. The first new queen sugar was a 77 µg transfer from worker
10 at 19,718,587,957 ms (fact 20,054,167), about 5.39 simulated hours
after restoring the cut. In the day-126 cut, worker 9 sidestepped in
fact 3,688,823 and worker 20 crossed in fact 3,688,864. Worker 20 paid
100 µg of sugar at 10,898,582,499 ms (fact 3,701,668), about 3.38 hours
after restoration. The original controls had no positive sugar receipt
in either interval. The replay receipts are `seed2-queue-early-148.jsonl`
and `seed2-queue-early-149.jsonl` under the study output directory.

The archived inputs are `evidence/SEED2_AT_ENTRANCE_QUEUE_CUT.awstate.gz`
and `evidence/SEED2_OCCLUDED_LIP_QUEUE_CUT.awstate.gz`, with uncompressed
SHA-256 `f28c6362d2f34623f1b7934bf57fb713550a30461d609c95d154c51278606bb2`
and `473937707620de61894b61a9f5dc47e1fad624a003e5a1870cd1fbf85fadc724`.

The final five days of the independently initialized Physics 149 seed-2
world contained 465 outward crossings and 465 inward crossings, with
no new collection and no positive queen sugar receipt. The queen still
took 300 µg of water at the wick. These crossings alone did not complete
a meal. The control receipt is `seed2-149-terminal/audit.json`.

## Restoring a paid drink in the connector queue

The native scheduler allowed a worker to ingest owned cargo while it
waited in a connector. The previous compact reader rejected this queued
action because its connector check recognized waiting and delivery but
omitted ingestion. A seed-17 Physics 147 continuation reproduced the
exception at day 241.5. Worker 11's scheduled action 8,594,552 requested
one microgram of water. Its pose, route, cargo and source were recorded
before the event was due.

The reader now recognizes the already legal queued action for a waiting
worker with physiology, a recorded collection source, and enough carried
mass to pay its scheduled dose. The normal simulation still checks and
executes the dose. The saved fields and model version are unchanged.
The restored fixture reproduces the original frame SHA-256
`04e9779c544f37504f19e74211f5b229e0c31a39ce3e2f1790b36134e5af5fb5`.
At 20,865,618,954 ms the actor commits one funded `CargoIngested` fact.
The regression compares uninterrupted and resumed frames and fact
bytes through that event, including a save immediately before it.
The compact input is `evidence/SEED17_PENDING_CONNECTOR_MEAL.awstate.gz`,
uncompressed SHA-256 `7914ec7c305c8c3a84b18e16a3e6e2b90f54b2e2eb8446a4a889e5a666847abc`.

The final Windows Release executable is `antworld_m0_live_v96.exe`,
SHA-256 `d3a2fcffaee41054c9b1f286c527a28fd1351d62c2197bd86600dd7ac6023dd7`.
The Release native suite passed 293/293. In a separate ASan and UBSan
Debug build, all ten native ecological closure cases and the pending
connector drink regression passed. The Physics 150 entrance regression
also passed both archived queue cases on the Windows Release build.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_visible_entrance_queue_reopens_seed_two_supply op0.tests.test_live.LiveTests.test_pending_connector_drink_restores_without_changing_legacy_facts
python -B -m tools.measure_supply_cycle --model 150 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --seconds 1800 --retain-death-cut --resume-dir out/supply-gap-study/reproduce-entrance-queue-2
```

## Sugar delivery across a supported change of height

The Physics 150 continuation of seed 2 from day 126 passed the original
day-137.32383 energy death. It eventually died of energy depletion on
day 176.81685. The replay from day 174 includes actual exterior food
collection, ingestion and return. The final sugar transfer was 1.549 days
before death. All four surviving workers held crop sugar at the last
live cut, with 814–900 µg each. A later shortage in oral access persisted
after ingress had been restored.

Six hours before this death, worker 8 was stationary on a support level
0.5 mm below the foundress. The mouths were visible 0.800 mm apart. The
worker could pay sugar. The planar search returned no contact route,
while the existing supported-motion search found a single legal step to
the queen's level. The narrow change-of-support check was restricted to
urgent water offers. The foundress still had 127 µg of body water and
requested sugar. A separate straight-approach prototype in the congested
seed-3 mouth cut produced no feeding and is excluded from the model.

Physics 151 (`cross-level-sugar`, schema 144) allows the same check when
the foundress requests sugar, the worker can pay it, and their support
levels differ. The planar route still gets the first attempt. A realized
movement must satisfy the same terrain, swept-body, timing and collision
validation. The transfer still requires mouth contact and an actual
crop debit. Neither hydration limits nor lethal thresholds changed.

In the paired prototype worker 8 stepped to the queen's level at
15,255,770,339 ms. Two seconds later it paid 88 µg of sugar and 12 µg of
water in committed fact 6,855,368. This first meal occurred about 6.6
minutes after restoring the cut. The experimental queen received 422 µg
of sugar by the control death timestamp and was alive at that cut. The
control received zero. The input is
`evidence/SEED2_CROSS_LEVEL_SUGAR_CUT.awstate.gz`, uncompressed SHA-256
`de7a3bab7a0aad32a3672a5bbc9cb18a13f49db56189bcca755cf4fde903af12`.

The earlier Physics 146 day-264 seed-2 continuation remained alive into
the second year and then died at day 526.29358. The terminal five-day
replay recorded 178 outward and 178 inward crossings, real exterior
collection, and 954 µg of sugar paid to the queen before the last gap.
The final positive payment preceded death by 1.782 days, with several
physically present workers still carrying sugar in their crops. In the
same final six-hour input, Physics 150 already restored 431 µg of actual
oral sugar and 107 µg of oral water. The separately continued Physics
150 fork starting on day 521 also passed the old death time and reached
day 548 with the queen alive. It absorbed 8,055 µg of sugar and retained
1,815 µg of water during that continuation. All of these runs share the
original budgets on their respective matched cuts.

The Physics 151 Windows Release executable is `antworld_m0_live_v97.exe`,
SHA-256 `7628a3984a2b676f95a5a6f9207303dbf1f5ed4935b0569607d4f8ec4c80a1df`.
The paired regression reproduced the supported step, the paid oral dose,
and bitwise continuation from a compact save immediately before the
movement. The Windows Release CTest suite passed 293/293. The Debug
ASan and UBSan build passed ten ecological closure cases and the same
supported sugar regression. Compact and SQLite smoke tests reproduced
the same frame and canonical suffix. The five starting seeds used the
same terrain, adults, initial resources and scheduled reserve mass as
Physics 150. The original Physics 109 and 110 terminal replay frames
and canonical digests matched the historical receipt at all ten cuts.

The Physics 151 no-exterior-supply seed-2 control reached day 730. Its
queen died at day 73.52361 with zero absorbed sugar and 825 µg retained
wick water. Three workers emerged, all before the second year. None was
alive at day 730. The identical founding outcome retains the planned
resource-limited negative control.

## Room to pick up food

In the Physics 150 continuation of seed 2 from day 228, the queen
surpassed the original death at day 232.85549. She eventually died of
energy depletion at day 271.79893. The final five days had no exit,
return or collection facts and only one 23 µg oral sugar transfer.
Workers 10 and 20 repeatedly made actual collection attempts at source
4. Both received `Blocked`. The cut on day 268 contained more than
326 mg of sugar at the locally observed source. The narrow issue was
space to take an external load while at the source.

In a six-hour Physics 151 replay of the same cut, each worker had 720
rejected collection attempts and neither collected food. The native
clearance query verified that worker 10's current pose satisfied food
contact and the loaded terrain footprint but failed live traffic
clearance with the loaded footprint. An unloaded lateral move of
0.25 mm stayed in contact range and left room for the load. This check
uses the existing local raster cue, anatomical sweeps, trajectory
reservations and terrain clearance.

The broad Physics 152 experiment scheduled the step. Fact 22,992,858
recorded its actual movement at 23,155,219,782 ms. Worker 10 and
worker 20 then collected and ingested paid cargo. After returning
underground, worker 10 paid the first 88 µg of sugar and 12 µg of
water to the foundress in fact 23,057,136 at 23,173,145,225 ms. It
paid 347 µg of sugar during the six-hour replay. All checks ran against
actual native ledgers.

The day-zero Physics 152 seed-2 run exposed a regression. The
collection filter also checked loading clearance before approaching
the food. At the first difference, worker 9 was 5.62 mm from source 4.
The previous rule admitted a direct approach. The precheck eliminated
that cue and the worker moved to the next raster waypoint instead.
The whole case reached day 730 with zero queen sugar and only three
worker emergences. The queen died of energy depletion on day 73.52361.
The receipt is `out/supply-gap-study/panel-152/seed-2/receipt.json`.
Physics 152 remains an identifiable experimental control.

Physics 153 (`contact-pickup-stance`, schema 146) restricts the
extra check to workers already in physical contact range with
unobstructed sight of the source. A worker at a distance uses the
existing checked approach. At the earlier matched cut worker 9
commits the same 400 µg sugar, 364 µg protein and 600 µg water
collection as Physics 151 at 3,932,370,495 ms. Their canonical event
suffixes to that point are byte-identical. The day-268 test still
records worker 10's step, actual collection, return and paid
mouth-to-mouth transfer. Resuming immediately before the new movement
produces the same checkpoint frame and exact canonical suffix.

| Archived compact cut | Uncompressed SHA-256 |
| --- | --- |
| `evidence/SEED2_LOADED_PICKUP_STANCE_CUT.awstate.gz` | `372d72f9016ab6997b36703c5e2c03fce0de72f223f4d33b6c9ab09f26aa92ed` |
| `evidence/SEED2_FIRST_FEEDER_APPROACH_CUT.awstate.gz` | `8221cf17877d0eee08f183512204284fcbd4cecaa1727f2e1cd8722f0518ba34` |

The Physics 153 Windows Release binary is `antworld_m0_live_v99.exe`,
SHA-256 `99bb318e93cb07ea0e2e8a7e41427962dc3cf19319b62be8fe050926c90fee8e`.
The Windows Release CTest suite passed all 293 tests. These two
independent archived-cut tests also passed.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_pickup_clearance_preserves_the_first_reachable_food_approach op0.tests.test_live.LiveTests.test_same_cell_food_has_a_legal_loaded_pickup_stance
python -B -m tools.measure_supply_cycle --model 153 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --seconds 1800 --retain-death-cut --resume-dir out/supply-gap-study/reproduce-contact-clearance-2
```

## Second-year shortage at the mouth

The Physics 150 continuation that began at day 521 outlived the
Physics 146 comparison. It died of energy depletion on day 597.39335.
From the preserved day-596 cut through the actual death there was
no exterior collection or crossing, one 6 µg oral sugar payment
from worker 27, and 75 µg of real wick water. Workers 10, 16, 17,
49, and 53 still held 422–843 µg of crop sugar each at the last
live cut. The queen's crop was empty of sugar. The compact day-596
input has SHA-256
`648ea53aea52cc07e590b301b7852a409c3d1c14a4c6eda54fa1ab909815c335`.

Physics 151 and 153 both allow worker 53's supported move across
the height boundary and commit the same 100 µg oral sugar transfer
in fact 56,884,841 at 51,494,773,136 ms. The step is 125 µm up from
the previous floor pose. The first hour's queen sugar total is
121 µg under each version. This recovery follows the supported
handoff rule inherited from Physics 151. The recent surface pickup
change is not needed for that transfer. The Physics 153 continuation
from day 596 reached day 599 with the queen alive and had absorbed
878 µg of sugar and retained 164 µg of water since restoration.
The original death and the continued counterfactual remain separate.

## Two-year control after the day-264 intervention

The Physics 146 seed-2 continuation from the day-264 Physics 143 cut
completed the full chronology through day 730. Its queen died from
energy depletion on day 526.29358. Seven workers emerged from the
switch to the end, four after day 365. Three of those four emerged
before the queen's death. Ten workers remained alive at day 730.
From the switch, the queen absorbed 77,180 µg of sugar and retained
17,203 µg of water. The independent reload checked the native
ledgers and reproduced the exact terminal frame after 63,982,688
committed facts.

The continued control's final compact save is 502,170 bytes.
The SHA-256 is
`f7d35a8a1d5a98b6f1e8ca97bdd309d9e7ad070ac85366836f8e31faabaf55e7`.
The independent check is
`out/supply-gap-study/forked-146/seed-2/verified-day-730.json`.
The subsequent Physics 150 and 153 forks inherit the actual
earlier cohort. Counts after each fork exclude emergences that
occurred before its input cut.

## Additional local checks of Physics 153

The release build and full Windows CTest suite passed 293/293 after
rebuilding all targets. The Debug ASan/UBSan build passed the ten
ecological closure tests and the two paired pickup regressions.
The compact and SQLite smoke test reproduced 14 canonical facts
around the first food pickup, including the identical saved frame
on recovery. The five starting seed pairs for Physics 151 and 153
had the same terrain, adults, initial stocks and queen reserves.

A diagnostic alternate build with link-time optimization produced
byte-identical checkpoint frames and canonical suffixes in two
six-hour cuts, 11,558 and 77,252 facts. The ordinary build took
19.68 s and 36.85 s to advance them. The alternate took 19.48 s
and 31.32 s. These two uncontrolled comparisons are insufficient
to establish a general throughput gain. The trial used the ordinary
release binary, and the temporary build was removed. Its timing
receipt is `out/supply-gap-study/v99-equivalent-build-timing.json`.

## Food approach and a reachable return trace

The Physics 153 seed-2 continuation from day 596 reached day 730.
The queen died of energy depletion on day 636.41630. Two workers
emerged after day 596, both while she was alive. She absorbed
11,640 µg of sugar and retained 2,719 µg of water during the
continuation before dying. The final replay uses the same verified
day-635 input. It counts 422 outward crossings and 423 inward
crossings ending at her death, no food collections, and 12 µg
of oral sugar from previous crop stocks. The queen also drank
125 µg at the wick. An extra inward crossing belongs to a worker
already on the surface when the observation started.

On the surface, worker 17 repeatedly reached (10, 1, 0) mm.
The raster cue pointed toward food through the next cell. A body
at that cell blocked its center landing. The worker alternated
between the surviving search choice and the same blocked food
approach. An outbound flank prototype used a checked same-cell
alternative at (-1.75, 1, -1.75) mm. It collected and ingested
401 µg of sugar from source 4. One hour later the worker was still
at the food with 384 µg of sugar in its crop. Both its next
recorded return waypoint and the center of its adjacent home
cell failed the live traffic check. The native probe found a
clear landing at (1, 1, -8) mm in the same known home cell.

Physics 154 (`surface-food-return`, schema 147) uses the
existing local flank search when the preferred step toward a
sensed food cue fails the traffic check. A loaded worker, or one
with a paid liquid sample on its current trip, can also try an
earlier **adjacent** cell from its own trace when the next return
step is blocked. An admissible pose needs a clear terrain, body
and traffic sweep. The actual move truncates the trace normally
on arrival. Collection, ingestion, movement, entry between
levels, and nutrition transfer still have their separate normal
transactions.

| Matched pilot from day 635 | First six hours | Result at the old death boundary |
| --- | --- | --- |
| Physics 153 | 100 outward crossings, 0 pickups, 0 µg sugar to the queen | Death on day 636.41630 |
| Food flank only | 1 real pickup, 401 µg ingested by worker 17, 0 µg sugar to the queen | Death on day 636.27527 |
| Food flank with return along a reachable earlier waypoint | Worker 17 collected and crossed underground. Worker 49 actually paid 137 µg of sugar to the queen. | Alive on day 637, with 649 µg of sugar and 204 µg of water paid since day 635. |

The combined pilot produced 39 paid pickups by day 637. Its first
100 µg queen sugar meal was at 54,884,289,137 ms (fact 67,500,533),
after both collection and return. Worker 17 later delivered
250 µg through oral transfers. Nothing was added to the original
source budgets or to the queen's reserves.

The compressed input is
`evidence/SEED2_SURFACE_ROUTE_RECOVERY_CUT.awstate.gz`,
uncompressed SHA-256
`875159679ed232baf717de25ada4ab4fdd213c7637517f69128a67f681ca1219`.
The production Windows Release binary is `antworld_m0_live_v100.exe`,
SHA-256 `8d8e03add94b6cdcf14a8c1b01f865dab40f615a8e6d8eda574c4a7be4f4a558`.

```powershell
python -B -m unittest op0.tests.test_live.LiveTests.test_local_route_clearance_restores_collection_return_and_queen_sugar
python -B -m tools.measure_supply_cycle --model 154 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 12 --seconds 1800 --retain-death-cut --resume-dir out/supply-gap-study/reproduce-food-return-2
```

## Independent dehydration replay in seed 3

The fresh Physics 150 seed-3 queen died on day 191.85. The last
five days had 96 outward and 96 inward crossings, 59 exterior
pickups, 151 µg of oral water to the queen, and 229 worker
wick sips. The queen did not drink at the wick. At the day-191
cut she sensed the wick but had no checked route to it. Her
body held 51 µg of water and her crop held none. At the last
live cut body water was 6 µg. Exterior and underground water
were still in their original stocks. This outcome came after
real foraging and real transfers had occurred earlier.

In the exact day-191 input with Physics 153, the same queen
survived the old death boundary and reached day 193. Paid
oral transfers supplied 267 µg of water. The queen absorbed
679 µg of sugar. No new input water was added to the cut.
The two traces are `seed3-150-terminal-water/audit.json` and
`seed3-153-day191-water/receipt.json` in the local study folder.

An independent matched replay at the original death timestamp
separated the Physics 151 change from the later pickup change.
Both Physics 151 and 153 first recorded 100 µg of sugar from
worker 26 at 16,502,456,083 ms. The first actual water arrived
from worker 21 at 16,534,490,430 ms, a 12 µg dose. By the old
death timestamp they each delivered 521 µg of sugar and 132 µg
of water and the queen remained alive. The effect in this cut
was already present with the supported oral approach. The two
rows are recorded in `seed3-day191-water-attribution.json`.

## Physics 154 verification

The production build reproduced the matched movement, paid
collection, actual entry and oral sugar events. The result remained
byte-identical after partitioning the advance and reloading a save
before the movement. The matching compact input from a separate
Physics 151 case at day 324 reached day 330. Its queen absorbed
1,755 µg of sugar and retained 449 µg of water after the switch.
One worker emerged. The Physics 151 control had died of energy
depletion on day 326.80445.

The full rebuilt Windows Release suite passed 293/293. Two
archived-cut live regressions passed on release. The Debug
ASan/UBSan build passed the same route recovery regression and
all ten native ecological closure tests. All five fresh trials
used the original seed-specific terrain, population, reserves and
initial stocks. The compact and SQLite saves resumed the exact
14-fact suffix around the first feeder approach. All ten daily
state and canonical suffix hashes for the original 109 and 110
terminal windows matched under the new executable.

The no-exterior-supply Physics 154 seed-2 case completed day 730.
Its queen absorbed zero sugar, retained 825 µg of wick water
and died of energy depletion at day 73.52361. Three workers
emerged, all in the first year. None was alive on day 730.
The terminal state occupies 404,345 bytes. The result and native
ledgers preserve the resource-limited control.

The study keeps rotating compact case boundaries and a selected
pre-death cut when needed for replay. It compacts native history after
the six-hour fact and ledger check. Obsolete probe executables,
temporary alternate and sanitizer builds, and the redundant final
checkpoints of 39 completed superseded controls were removed.
Their receipts and snapshot identities remain in
`retired-superseded-terminal-cuts.json`.

## A sensed wick with no complete approach

In the fresh Physics 154 seed-3 case, the queen died of dehydration
on day 90.95. The day-90 cut held 57 µg of body water and no crop
water. The wick held about 1.5 g. The queen could sense it and the
current full-route check found no usable first leg. The final
22.8 hours included 23 queen autonomy decisions, 80 worker wick
sips, and a 2 µg sugar transfer to the queen. She did not move
and received no water in that window.

The first position search was behind the older Physics 94-only
detour guard and did not execute in this input. Its replay reproduced
the control. A native geometry probe then confirmed two legal short
steps from the day-90 pose. The better of the two reduced the actual
mouth gap to the sensed wick from 5.65 to 5.50 mm. Neither predicted
stance independently established an entire drinking route at that
instant.

Physics 155 (`wick-approach-prefix`, schema 148) keeps the ordinary
complete route when it is available. If it fails, the foundress can
take a checked local stride that strictly reduces the gap from her
mouth to the sensed wick. Every proposed stride must keep the cue
visible and pass anatomy, terrain and traffic checks. It tells the
foundress nothing about future clearance or stock. She can then sense
the new arrangement and drink or accept a genuine local offer.

In the enabled paired replay, the first funded water reached the
queen from worker 18 at 7,781,869,191 ms, a 12 µg oral dose. She
also made two 25 µg withdrawals from the real wick before the old
death timestamp. By day 92 she was alive with 143 µg of body water.
The water credited to her came from the wick or the paying workers'
crops. The original uptake, loss and death rules executed in both
comparisons.

The archived day-90 input is `evidence/SEED3_WICK_PREFIX_CUT.awstate.gz`,
uncompressed SHA-256
`e6e112ea420763112cc7768ee8846d9e4afb1ad684d9cc4276ef5e936f356a7e`.
The production Windows Release executable is
`antworld_m0_live_v101.exe`, SHA-256
`c2750766b32f8797c341da1501ddd4c05e8e64c671b5e77f3b69b0a0864cdda9`.
The seed-2 food-path continuation remains on Physics 154. The seed-3
water experiment has separate fresh and day-90 continuation receipts.

## Verified day-730 seed-2 outcome

A single seed-2 world was followed from founding to day 730 with the
original finite external supply and wetted wick. Its Physics 142
prefix reached day 180. The matched continuations switched to
Physics 143 at day 180, Physics 146 at day 264, Physics 150 at day
521, Physics 153 at day 596, and Physics 154 at day 635. Each
switch preserved the world identity, existing ants, reserves,
geometry, sources and queued transfers. The separate runs allowed
the earlier rules to reach their actual outcomes.

| Seed-2 continuation | Reached day | Queen outcome | Year-two worker emergences after the switch |
| --- | ---: | --- | ---: |
| Physics 146 from day 264 | 730 | Energy depletion on day 526.29358 | 4 |
| Physics 150 from day 521 | 730 | Energy depletion on day 597.39335 | 3 |
| Physics 153 from day 596 | 730 | Energy depletion on day 636.41630 | 2 |
| Physics 154 from day 635 | 730 | Alive, with 9 living workers | 2 |

In the last 95 days of the surviving path the queen absorbed
28,258 µg of carbohydrate and retained 6,477 µg of water. That
portion of the run includes 2,360 positive sugar receipts and
1,639 water receipts. The longest completed interval between
positive sugar receipts was 66,223,161 ms (18.40 hours).
The last sugar arrived roughly 25 minutes before day 730.
The last water arrived roughly 84 minutes before day 730.
The queen was alive with 201 µg of body water, 177 µg of crop
sugar and 1,997,444,656 nJ of body energy.

The final compact state occupies 517,866 bytes. It reloads in the
Physics 155 executable with the original Physics 154 semantics.
The exact native frame and the next 36,819 canonical facts agreed
after one continuous advance and two equal sub-advances. The
queen received a further 38 µg of sugar and 10 µg of water in
the three-hour verification suffix. Ledger balances passed.

| Day-730 witness | SHA-256 |
| --- | --- |
| Compact snapshot | `ead7f76954d932603aa6e9820a7ff3ea123c635b7309618a504b0f1dcbac03f6` |
| Reloaded terminal frame | `aca5bc2641911681bb615ace041db55d6f40b2d8759a61a4ed62873712a6c9e3` |
| Three-hour canonical suffix | `7ebeb4443199a1f92c90a5f492ecbbed162cab0660bc98fdea4aa9c0e804c224` |

The independent receipt is
`out/supply-gap-study/forked-154/seed-2-from-635/verified-day-730.json`.
A day-zero trial under one fixed rule has its own receipt and
outcomes. The adaptive continuation establishes a two-year
trajectory with the same initial seed and budgets.

## A blocked hydration path in Physics 150 and 155

The separately initialized Physics 150 seed-17 world produced a
second-year worker. The queen died of dehydration on day 377.90.
In the final 0.90 days the workers made 37 real collections, including
water, and 26 wick sips. The queen received sugar but no water.
At the last live cut she still had about 1.99 J of body energy.
There was no admissible first stride to the sensed wick at the
day-377 cut. The visible sugar donor held no water and several
water-bearing workers had occluded mouths.

The matched Physics 155 replay decided and executed through day
380 from exactly that cut. The queen received 268 µg of oral sugar
and zero water and still died. The partial approach helps when
there is a safe first stride. This cut had no such stride or a
reachable worker able to pay water. The native boundary and the
failed matched replay are recorded in
`seed17-150-second-year-terminal/audit.json` and
`seed17-155-day377-water/receipt.json`.

## A return proposal that could not yield

The seed-3 Physics 155 continuation from day 90 survived the first
hydration interruption. It died of dehydration on day 133.96667 with
about 1.99 J of body energy. The replay from day 132 recorded 84 sugar
receipts, 28 real worker wick sips and zero water receipts by the queen.
A further 100 µg entered worker 9's crop from an exterior water source.
The nearest sugar donor, worker 10, had no water in its crop at the
day-132 cut.

Worker 17 had 66 µg of crop water and was waiting one level below the
surface raster. Its next 0.25 mm horizontal ingress leg was blocked by
worker 18, who occupied the source at (5, 1, 0) mm and owned 67 µg of crop
water. Worker 18 had already collected on this trip. Its own return
proposal crossed worker 17 and would be rejected at action submission.
Each worker recorded 5,664 waits with no legal step in the replay. The
existing surface yield search admitted the shift to (6, 1, 0) mm for
worker 18. The yield eligibility test ran before the blocked Move had
been classified as a wait, so this worker never considered the shift.

Physics 156 (`paid-return-yield`, schema 149) recognizes the blocked
return proposal for a worker with a paid liquid trip. The existing
local yield search still requires a sensed peer using the entrance,
an unoccupied sidestep and a sweep that actually clears the peer's route.
The sidestep retains the actor's trace and paid crop. Arrival, intake
and oral transfer keep their existing transaction checks.

In the paired replay worker 18 shifted at 11,404,813,397 ms. Worker 17
crossed underground at 11,404,835,695 ms and worker 18 followed. At
11,410,963,729 ms worker 18 transferred 15 µg of carbohydrate and 50 µg
of water to the queen. The exploratory replay retained 96 µg of water
in the queen by the old death time, when she was alive with 98 µg of body
water. The independent production continuation from day 132 reached
day 135 alive with 877 µg of carbohydrate absorbed and 265 µg of water
retained. The shorter paired test checks the committed crossings,
mouthful, native balances, and exact outcomes after splitting time and
restarting mid-action.

The cutoff is stored as `evidence/SEED3_PAID_RETURN_YIELD_CUT.awstate.gz`.
The native input SHA-256 is
`24bb970089bccd668a554b5e537c30762e447c39c5d8efc2502ac78eb5e5efc8`.
The resulting Windows Release executable is
`antworld_m0_live_v102.exe`, SHA-256
`14f23e1948c8b116cac91ef6af6e5ca1432ac2c65162144738ac1956f5b5902a`.

The same traffic arrangement was observed in the independent Physics
154 seed-1 world before the queen's energy death on day 198.43499.
Workers 16 and 25 occupied the two positions. The final five days
contained 359 exits and returns by worker 9, one exterior protein
pickup and 6 µg of carbohydrate delivered to the queen. There was no
sugar pickup even though the exterior mixed feeder retained
252,474 µg of carbohydrate at the last live cut. The seed-1 audit and
paired run have independent receipts.

At the paired seed-1 cut on day 193.43499, worker 25 made the
checked sidestep to (6, 1, 0) mm at 16,712,785,514 ms. Worker 16
then went below the surface at 16,712,806,684 ms. Over the following
three days the queen absorbed 1,068 µg of carbohydrate and retained
319 µg of water. She remained alive through day 199.43499, one
day after the reference death, with cumulative receipts of
2,007 µg of absorbed carbohydrate and 568 µg of retained water.

| Production Physics 156 case | Observed interval | Queen outcome at cutoff | Sugar absorbed (µg) | Water retained (µg) | New workers |
| --- | --- | --- | ---: | ---: | ---: |
| Seed 1 from the terminal sugar cutoff | Day 193.43499 to 210 | Alive with 8 living workers | 5,151 | 1,267 | 0 |
| Seed 2 from the late sugar cutoff | Day 635 to 637 | Alive with 11 living workers | 585 | 204 | 0 |
| Seed 3 from the second drinking cutoff | Day 132 to 150 | Alive with 10 living workers | 5,317 | 1,231 | 1 |
| Seed 17 from the blocked drinking cutoff | Day 377 to 378 | Dehydration on day 377.90 | 264 | 0 | 0 |
| Seed 2 without exterior supply | Day 0 to 730 | Energy depletion on day 73.52361 | 0 | 825 | 3, zero in year two |

The no-exterior-supply world retained its original finite wick and
had zero surviving workers by day 730. Its death timestamp and
resource totals matched Physics 154. The separate fixed-rule Physics
154 experiments from founding include death on day 198.43499 for
seed 1 and on day 90.95 for seed 3. The seed-1 run reached day 730
with no second-year emergence. This outcome is retained alongside
the paired repair.

A seed-2 run using Physics 156 from founding crossed both original
Physics 109 and 110 death times. At its day-102 boundary the queen
was alive with six living workers. She had absorbed 16,406 µg of
carbohydrate and retained 3,114 µg of water. The longest complete
sugar interval to this cutoff was 212,992,987 ms, about 2.47 days.
The separate Physics 154 run using seed 2 from founding recorded
dehydration on day 226.43333. It has its own pre-death compact input.

## An occupied departure that suppressed local drinking

The day-226 seed-2 dehydration occurred even with 42 actual exits
and returns, 37 exterior collections and 98 worker wick sips in the
final five days. The queen's last paid sugar arrived on day 223.07358.
The matched Physics 156 run from day 216 reached the same death
timestamp. At day 225 the queen had 86 µg of body water and zero
crop water. She sensed the wick but had no admissible initial stride.

Worker 20 remained assigned to foraging and had accumulated 9,617
blocked reviews in the final five days of the Physics 154 run. At the
day-225 cut it owned 777 µg of crop carbohydrate and was stationary
on the underground departure connector. Its next 0.25 mm step was
clear of soil. The queen's body blocked the sweep. The worker had a
legal first step towards the sensed wick. The wick action excluded
the worker because its current program still owned the blocked trip.

Physics 157 (`blocked-departure-drink`, schema 150) lets a stationary
worker reconsider this blocked departure during an existing review.
The worker must still be underground, free of a carried load and
active work, and blocked on the next step. The same local wick query,
mouth reach and physical route checks apply. A selected approach
uses the existing transaction to release the old departure and
supply the normal paid drinking action.

The first exploratory replay brought worker 20 to the original wick
at 19,440,875,433 ms. It withdrew 25 µg from source 3. In the first
three hours it withdrew 147 µg, transferred 311 µg of sugar and
54 µg of water to the queen, and her body water reached 127 µg.
The queen was alive at the old death time with 202 µg body water
and about 1.99 J of body energy. A native state and canonical facts
check exercises the worker's sip, the two-component delivery,
conservation and a checkpoint just before the first withdrawal.

The replay input is `evidence/SEED2_BLOCKED_DEPARTURE_DRINK_CUT.awstate.gz`.
Uncompressed SHA-256
`1dcdb9aa772473057fdcb410b0e911009623ac428d4a1fa45d6d09f4062e1ed2`.
The Physics 154 terminal audit, unchanged Physics 156 continuation,
and trial receipt are `seed2-154-fresh-terminal-water/audit.json`,
`forked-156/seed-2-from-216/receipt.json`, and
`seed2-interrupted-wick-pilot/audit.json` under the study directory.

The production build is `antworld_m0_live_v103.exe`, SHA-256
`ecee357bcfda9fa4f5648e11672c14edec802b91da1ff9bbd73d4f499f063738`.
The continuation from day 225 reached day 235 with a living queen
and ten workers. The queen absorbed 3,018 µg of carbohydrate and
retained 655 µg of water over the ten days. Each compact restore
and material ledger check passed.

The same rule was tested with the separate seed-17 day-377 input.
Worker 14 made an actual wick withdrawal before the old death
time. Workers 10 and 11 made oral transfers that supplied 97 µg
and 92 µg of water to the queen by that time. At day 384 the
queen remained alive with ten workers. Since the switch she
had absorbed 2,100 µg of carbohydrate and retained 634 µg of
water. The intervening paid transfers are recorded in
`seed17-157-terminal-drink/audit.json`. For the no-exterior-supply
seed-2 control, the queen still died of energy depletion on day
73.52361, with zero sugar and 825 µg of retained wick water.
That control reached day 730 with zero living workers.

The separate Physics 157 seed-2 run from founding reached the
day-102 checkpoint with the queen alive and six living workers.
She had absorbed 16,406 µg of carbohydrate and retained 3,114 µg
of water, taking her past both original death times.

The fixed-rule run subsequently completed day 730. The queen died
of dehydration on day 152.46667, at 13,173,120,000 ms in canonical
fact 4,310,182. Her last sugar and water receipts were on days
145.30331 and 150.06958. She absorbed 27,173 µg of carbohydrate
and retained 6,247 µg of water over her life. Eight workers emerged
in total, with zero emergences in year two and one living worker
at day 730. This run establishes continued failure of two-year
foundress survival under the fixed rule and original seed-2 supply.
The day-730 surviving world followed the matched sequence of
rule changes described above.

The fixed-rule receipt is
`out/supply-gap-study/panel-157/seed-2/receipt.json`.
The day-150 pre-death compact state has SHA-256
`c93f1c7eebef8b5b7c1204e098f80303b9c42a0c10ad2fe86d3ede46ddc5e604`.
The terminal compact state has SHA-256
`967f844e9687160ca77f9bfe0d545324dfe5ad0f5fccc6772492bc599cce30c5`.

## Verification and storage

All 293 Windows Release CTests passed. The three focused Release tests
passed for the late seed-2 sugar case and both seed-3 water cases.
The Windows Debug build with ASan and UBSan passed all 10 ecological
CTests and the new ordered sidestep, return, oral transfer and restart
regression. Local test receipts include `ctest-release-156.txt` and
`ctest-sanitized-156.txt` under the study output directory.

The subsequent Physics 157 build passed 293 of 293 Windows Release
CTests, the two focused live regressions for blocked departure and
surface yielding, and ten Debug ecological tests with ASan and UBSan.
The sanitizer build also passed the archived blocked departure replay.
`ctest-release-157.txt` and `ctest-sanitized-157.txt` record the native
test commands and results.

Both executables with Physics 156 and 157 support independently
reopened the day-730 Physics 154 snapshot. The native frame and
the next 36,819 canonical facts matched the day-730 audit. See
`out/supply-gap-study/verified-legacy-day-730-on-v102.json` and
`out/supply-gap-study/verified-legacy-day-730-on-v103.json`.

The positive day-730 evidence uses the matched continuation schedule
listed above. The fixed-rule run from founding and the matched repairs
have separate outcomes. Every cut uses an explicit version and
source identity. Nest geometry, water and nutrition stocks,
prices paid in transfers, death timestamps and emergence conclusions
come from native state and facts. The study retained compact states
and aggregate receipts. Temporary builds and exploratory binaries
were retired after their tests and hashes were captured.

## Local reproduction commands

```powershell
py -3 -B -m tools.build_m0_live
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_local_route_clearance_restores_collection_return_and_queen_sugar
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_blocked_crop_return_can_yield_then_feed_the_foundress
py -3 -B -m unittest op0.tests.test_live.LiveTests.test_blocked_departure_allows_paid_wick_intake_and_oral_gift
py -3 -B -m tools.measure_supply_cycle --model 157 --seed 2 --supply nearby --days 730 --step-hours 6 --segment-days 3 --seconds 1200 --retain-death-cut --resume-dir out/supply-gap-study/reproduce-157-2
```

The segmented command uses two alternating compact save names. After
each successful segment the native restore, frame identity and the
material ledgers are checked. The receipt is published before the old
alternate slot is removed. The optional retained boundary immediately
before a queen death supports a targeted replay.
