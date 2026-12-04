# Local water search results

**Training admission remains `TRAINING_NO_GO`.** A short opt-in probe helped a naturally emerged worker drink earlier in the nursery. The same approach delayed recovery in a second foundress's world. An additional heading check reduced repeat visits but did not restore that worker's drinking within the registered six hours. Paid larval care was not maintained by the intervention. Both worlds were already inspected during development.

## Watch the paired evidence

Open [`start_native_renewal_view.cmd`](../../../tools/start_native_renewal_view.cmd) on Windows. The left lane uses Native. The right uses the experimental own-water priority rule. Choose **Watch the worker walk** at a selected event to see the recorded motor segments at one-quarter speed without a camera jump. The map is a projection of Core positions.

- [Seed 11 reaching and drinking from the nursery wick](http://127.0.0.1:8767/?case=water-directional-nursery-onset&arm=rule&event=149823). The viewer played six recorded legs spanning 8.69 mm and 0.999 s of recorded time.
- [Seed 21007 repeating the same two stances](http://127.0.0.1:8767/?case=water-eclosion-onset&arm=rule&event=391134). The eight steps took 1.614 s with 16.00 mm of total displacement along the back-and-forth path.
- [Seed 21007 with the heading check](http://127.0.0.1:8767/?case=water-directional-eclosion-onset). Select the movement events in the right lane. The entered stances changed, and the right lane has no intake from the wick in this recording.

## Actual decisions and payments

Rebuilt both eclosion checkpoints and all three registered requests in [the original protocol](LOCAL_WATER_SEARCH_PROTOCOL.md). The exact initial own-thirst requests `45560` and `113487` had Exchange alone both before and after the Renewal filter (`4` to `4`). The worker held 23 µg of body water with a 25 µg own shortfall at each early cut. Both reviews cleared the existing ownership and immediate upkeep guards. The Core produced neither a ready drink nor a wick approach at either early cut. The later seed 21007 request `119887` offered a physically payable wick approach. Blind Drink was rejected without a change to state, history or the pending request.

| Saved decision | Native response and follow-up | Scout trial | Directional trial |
| --- | --- | --- | --- |
| Seed 11, nursery onset, 14 h | 25 µg wick intake after 11 h 46 min 51.273 s. Uptake fact `164498`. Later fed larva `18` 65 µg protein in fact `165158`. | Three short probes, then legal contact. Wick debit `149823` at +1.080 s for 25 µg. Uptake `149959` at +16 min 19.934 s. First observed body water after uptake was 47 µg. No positive larval payment in this window. | Retained the same three probes, debit and uptake. No positive larval payment. |
| Seed 21007, eclosion-area onset, 6 h | 25 µg wick intake `413060` at +4 h 22 min 10.126 s. Uptake `414173`. 42 µg body water at window end. No positive larval payment. | Eight short probes across two distinct destinations. No water intake. 17 µg body water at window end. | Eight short probes across five distinct destinations. No water intake. 17 µg body water at window end. |
| Seed 21007, existing wick approach, 1 h | 25 µg wick intake `413060` at +0.307 s and uptake `414173` at +15 min 10.800 s. | Exact same state, motion and payments. No search response. | Exact same state, motion and payments. No search response. |

The first source debit is distinguished from crop water and confirmed body uptake using the committed oral payment, crop before the payment and the first settled body sample after absorption. The receipts also retain each selected and completed probe, its native motion fact, next review, individual energy dissipation and water losses. No worker died within these windows. Absence of a later payment within a registered interval does not establish its absence beyond that interval.

The [directional follow-up](LOCAL_WATER_PROBE_DIRECTION_PROTOCOL.md) rejected backward sensing moves using the proposed native motor heading. It reduced this specific failure mode at request `113487` and failed its hydration endpoint. The immediate approach restriction and an eight-probe budget alone cannot ensure that water will be sensed in this geometry. A diverted early trajectory also changes later positions and contacts. The experiment cannot assign the whole six-hour difference to a single backwards move. Added access to the early search does not establish recovery followed by renewed care, even at seed 11.

## Engineering checks

- All six registered pair captures exercised the normal Physics 157 ledgers. The exact Echo followed every native response with the experimental menu available. Its state, trace, events, positions and water ledgers matched Native. Restoring a compact cut with a selected but pending short step reproduced the subsequent reviews and committed history in all four onset trials.
- The reused east barrier control showed zero debits against blocked surface water in both 48-hour arms. Its scope is the surface barrier. The 21007 onset world also had zero remaining surface water at the cut, with no new debit from that stock. The archived wick control retained 10 focal draws and zero own-thirst recovery episodes in three hours. Crop liquid obtained for social exchange remained separate from recovery.
- Windows Release completed 299 of 299 CTests. The previous native nutrition switching witness reproduced its common cut, motion and facts. The two new replay cases above loaded and played recorded movement in the browser. Cross-platform and sanitizer results are tracked in Core CI.

The experimental mode uses the existing local scout, planned mouth and body clearance, timed motor, ordinary autonomy queue, native intake and absorption. It adds no food, water, physiology parameter or persistence field. Its new action is unavailable to the seven-output historical controller. Default Physics 157 retains the old controller and results.

## Reproduce

Build the two native targets in the same build directory. An existing `out/native-worker-water-search` scratch folder must be moved or removed before preparing new cuts. The lightweight `verify` operation does not instantiate Core or need the temporary cuts. The two checked-in receipts retain the source identities, capture hashes, run timings and endpoint recomputations.

```powershell
python -B -m tools.run_native_worker_water_search prepare --core build/m0-live/antworld_m0_live.exe
python -B -m tools.run_native_worker_water_search audit --core build/m0-live/antworld_m0_live.exe
python -B -m tools.run_native_worker_water_search capture --core build/m0-live/antworld_m0_live.exe
python -B -m tools.run_native_worker_water_search analyze
python -B -m tools.run_native_worker_water_search capture --directional --core build/m0-live/antworld_m0_live.exe
python -B -m tools.run_native_worker_water_search analyze --directional
python -B -m tools.run_native_worker_water_search verify
```

[Scout receipt](local_water_search/scout.json) · [Directional receipt](local_water_search/directional.json)
