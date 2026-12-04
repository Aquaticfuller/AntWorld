# AntWorld Neural Worker Pilot

The [repeated hydration replay](http://127.0.0.1:8765/renewal/replay.html?study=search&view=learning) compares a randomly initialized worker, intermediate and selected weights, and the fixed Local Rule. It includes a matched route-withholding intervention and the sealed water control. The [first assessment](http://127.0.0.1:8765/renewal/replay.html?view=learning), [protocol](renewal/PROTOCOL.md), and [results](renewal/RESULTS.md) retain the exploratory failure and the held-out outcomes.

The [local task choice replay](http://127.0.0.1:8765/tasks/replay.html) compares decisions between drinking, feeding and sharing in one native world. The [task protocol](tasks/PROTOCOL.md) defines the paired interventions and scored transfers.

The [native single-nest study](native_nest/RESULTS.md) follows the first naturally emerged worker in Physics 157. Its [protocol](native_nest/PROTOCOL.md) and [frozen scenarios](native_nest/SCENARIOS.md) cover the decision bridge, native histories, compact recovery and the supply negative control.

The [hydration and provisioning follow-up](native_nest/COUPLED_RESULTS.md) expands those native decisions and links source collection, physiological uptake and oral provisioning. The [follow-up protocol](native_nest/COUPLED_PROTOCOL.md) fixes the observation windows, paired microscopy and eligibility for later training.

The [native renewal results](native_nest/RENEWAL_RESULTS.md) test recurrent own thirst and paid brood care in naturally founded single nests. The [renewal protocol](native_nest/RENEWAL_PROTOCOL.md) defines what counts as a recovery, a nutrient payment and a trainable decision.

The [local water search assessment](native_nest/LOCAL_WATER_SEARCH_RESULTS.md) follows paired workers through a successful early wick approach and a failed series of short probes. It includes both browser replays, the directional follow-up and the admission decision.

## Watch the native nest comparison

On Windows, open [`tools/start_native_renewal_view.cmd`](../../tools/start_native_renewal_view.cmd) from the repository. It opens the [local replay viewer](http://127.0.0.1:8767/) with three small, bundled C++ Core recordings. The viewer also works at [the native nest viewer path](http://127.0.0.1:8766/native_nest/viewer/) when the broader Neural Worker file server is already running there. No Core process is required for this playback.

Choose [Hydration and care](http://127.0.0.1:8767/?case=cycle) to jump from the first recovery's uptake to the meal and then the second recovery's uptake. **Watch the worker walk** plays a short clip with a stationary camera. The view uses historical facts and state cuts from the C++ Core. The [continuation results](native_nest/RENEWAL_CONTINUATION_RESULTS.md) provide the exact inputs, limitations and comparison.

The [short-step steering replay](http://127.0.0.1:8767/steering.html?study=ranked&seed=32) shows a worker's response to food placed during a committed surface leg. **Watch the first 12 s** plays the common leg and the first steering decision at simulation speed. Use **First collection** and **Depot credit** to see the later outcomes. Seed 33 shows a missed left-side cue. The distant equal-stock condition and both failed model variants remain selectable. The [steering results](native_nest/STEERING_RESULTS.md) distinguish the verified motion from the failed policy qualification.

The [shared short-step replay](http://127.0.0.1:8767/steering.html?study=shared&seed=69&condition=competition) compares the fixed Rule and one trained scorer used for all directions. **First decision** shows scores and local food and trail inputs. **First crop intake** and **Depot credit** distinguish self-feeding from a nest delivery. The [held-out results](native_nest/SHARED_STEERING_RESULTS.md) retain the full panel, failed integration gate and first-edge diagnostic rewinds.

The [nutrition relay results](native_nest/NUTRITION_RELAY_RESULTS.md) follow collected crop food to its actual recipients and compare single choices from the same saved request. Watch [seed 63 feed the queen](http://127.0.0.1:8767/?case=relay63&arm=native&event=20910), [seed 87 take water](http://127.0.0.1:8767/?case=relay-choice&arm=native&event=56890), or [seed 85 feed a larva](http://127.0.0.1:8767/?case=relay-brood&arm=rule&event=13295). **First recorded choice** and **Watch the worker walk** return to the recorded decision and motion. The eight new founded worlds were insufficient to admit high-level policy training.

The [nutrition switching study](native_nest/NUTRITION_SWITCH_RESULTS.md) adds the actual eligibility checks to the [seed 11 cycle](http://127.0.0.1:8767/?case=cycle). Use **First decision while thirsty** and **Next decision while thirsty** to inspect the legal response, local wick access and payable larvae. In the [seed 21001 same-cut pair](http://127.0.0.1:8767/?case=switch-pair&arm=native&event=27366), a changed first response alters later larval payments. The [early feeding](http://127.0.0.1:8767/?case=switch-early&arm=native&event=13993) and [late uptake](http://127.0.0.1:8767/?case=switch-late&arm=native&event=414173) excerpts retain the same seed 21007 worker and its actual age since eclosion. The fresh panel leaves high-level training gated.

## Watch the same world under two policies

From the repository root with Python 3.11 or later, start the local read-only file server:

```powershell
python -B -m http.server 8765 --bind 127.0.0.1 --directory research/neural_worker
```

Open the [local navigation replay](http://127.0.0.1:8765/replay.html?case=closure) to compare the controllers after a known passage closes. The scenario menu offers trail and route memory in conflict, a same-heading unmarked control, and a narrow opening. The cue table shows the trail sample, remembered edge and contact after a paid scan. See the [follow-up protocol](navigation/PROTOCOL.md) and [results](navigation/RESULTS.md).

The score cards show committed deliveries, elapsed time to the first delivery and the first trip's movement count. The displayed scores start after the shared setup when it is present. The [original narrow replay](http://127.0.0.1:8765/replay.html?case=narrow) shows two zero-delivery outcomes. The [additional narrow replay](http://127.0.0.1:8765/replay.html?case=narrow-example) illustrates seed 56203, selected after assessment as the first narrow-opening seed where Rule completed three deliveries. Its native state and trace hashes match the existing blind rows. Use **Jump to end** to compare the final positions. The viewer links to the complete [paired data](navigation/evidence/paired.csv).

The [original replay](http://127.0.0.1:8765/replay.html?case=original) shows the two initial policies at seed 30000. Local Rule delivers twice, and the original primary MLP delivers three times. The original blocked control has zero deliveries. The [preview](evidence/replay-pair.png) shows the original comparison.

For offline use, open `replay.html` as a local file and select one or both `evidence/trace-blind-0-*.json` files. Reload with `evidence/trace-control-0-mlp-1.json` to observe the blocked source. No Unity, package installation, network service outside localhost, or weight loading in OP0 is required.

## Build, inspect and reproduce

Use CMake 3.24 or later and the repository's C++20 compiler. An existing compatible CMake build can be reused. In a new build, the NWP target does not require SQLite:

```powershell
cmake -S cpp -B out/neural-worker-check -DANTWORLD_STORAGE=OFF
cmake --build out/neural-worker-check --config Release --target antworld_neural_worker
$pilot = @('out/neural-worker-check/Release/antworld_neural_worker.exe',
          'out/neural-worker-check/antworld_neural_worker.exe',
          'out/neural-worker-check/antworld_neural_worker') |
          Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
$pilot = (Resolve-Path -LiteralPath $pilot).Path
& $pilot gate
python -B -m tools.neural_worker_pilot verify --binary $pilot
& $pilot eval blind rule full
& $pilot eval blind research/neural_worker/evidence/mlp-1.weights full
```

The verifier checks hashes, denominators, manifests, trip causality and the complete paired analysis from the archived raw evidence. Supplying an executable also reruns each published witness and compares ordered event IDs, event types, times, transfers and trip links. The assessment producer's `collect` mode requires the exact executable recorded in the freeze. For independent runs from other compilers, the native `eval` command emits each arm's unaggregated rows. Stdout is the default output. The included files are sufficient to recompute the decision without rebuilding or retraining.

Generate a new fixed weight file or trace under `out/`. The sample seed below is the frozen main comparison.

```powershell
& $pilot train 1 out/neural-worker-check/mlp-1.weights
& $pilot trace blind 0 out/neural-worker-check/mlp-1.weights |
    Set-Content -Encoding ascii out/neural-worker-check/trace.json
```

To replicate the historical byte comparison, give the verifier a pre-pilot v103 live binary and the separately rebuilt live binary. The tracked compressed cut starts at Physics 156. The verifier uses the existing test-fixture fork for the distinct Physics 157 comparison, preserves the original file, and removes its temporary snapshots automatically.

```powershell
python -B -m tools.neural_worker_pilot legacy --baseline path/to/reviewed/antworld_m0_live.exe --binary path/to/new/antworld_m0_live.exe
```

See the [protocol](PILOT_PROTOCOL.md), [sensor and action contract](SENSOR_ACTION_CONTRACT.md), [training freeze](TRAINING_FREEZE.md) and [results](RESULTS.md). The surface assay uses a single adult, stationary obstacles and a finite food mixture. The weights remain experimental.
