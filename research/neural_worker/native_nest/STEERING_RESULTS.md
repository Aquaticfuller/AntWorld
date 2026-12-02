# Native short-step steering results

**Engineering mechanism PASS. Learned controller qualification NO_GO.** A naturally emerged worker can receive a new locally reachable food cue while completing a committed leg. At its next ordinary surface review, the experimental controller can redirect a single checked neighbor step. The new policy obtained measured cue responses in two unseen nests and missed others. The fixed and Native policies remain the appropriate reference for the measured behavior.

## Watch the actual worlds

Run the existing local server or open the link from the hydration replay. The [seed 32 comparison](http://127.0.0.1:8767/steering.html?study=ranked&seed=32) starts with the paired-outcome policy and fixed Rule. Select **Watch the first 12 s** to see the common step, release and response. At +1.000 s the Core places the finite resource. The shared 10 mm leg ends at +2.001 s. Both arms first sample the new reachable cue at +2.002 s, choose right relative to their heading and complete the turn and move at +4.082 s. At +34.083 s the chosen network collects 912 µg. At +289.321 s the Core records an actual 300 µg depot credit. The depot mass is separately displayed from source collection.

In [seed 33](http://127.0.0.1:8767/steering.html?study=ranked&seed=33), both arms see the left cue after the same pending leg. Rule turns left, contacts the source and collects 612 µg. The network turns right and records zero mass from the new source during the score window. Switch **Change during the walk** to the distant placement to see the equal-stock control. All three studies and the initial weights are selectable in the viewer. Turning and translation are interpolated only from timed recorded moves. The source shown at release is a committed food placement.

## Frozen comparisons

| Study | Complete native cuts | Native | Same-input Rule | Initial network | Trained network | Same trained weights without reflection |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [End-to-end gradient](STEERING_PROTOCOL.md) | 3/4 | 3/4 | 2/4 | 0/4 | 0/4 | — |
| [Paired branch credit](STEERING_RANK_PROTOCOL.md) | 4/4 | 4/4 | 4/4 | 0/4 | 2/4 | — |
| [Reflected inference](STEERING_MIRROR_PROTOCOL.md) | 4/4 | 4/4 | 3/4 | 0/4 | 0/4 | 2/4 |

The endpoint is the first sampled reachable bearing, committed movement toward that bearing, and positive collection from the introduced source within the fixed window. It is distinct from getting any food or depositing it. In the first and reflection panels, Rule sometimes successfully collected and returned food from the original source while missing this specific new source. The first study's seed 22 never entered an eligible cut within eight hours. There was no replacement. All three population denominators stay at four. In the distant controls the new source was unsensed at the first review for every captured arm, and the focal workers took zero mass from that distant source within these windows.

The first fit ran 24 updates with 192 sampled episodes on four development nests. Its changed weights produce the same greedy state and trace as the random initialization in all six completed blind cases. Long courses included many repeated backward steps. For example, the first model selected Back on all 190 offered reviews in seed 24 with the local cue. The long-window reward did not resolve which individual direction caused a later payment.

The second fit reran all four legal first edges for each of eight paired snapshots and scored their actual collection times. The directional cue edge produced the earliest collection in all eight development snapshots. The 256 optimizer updates use those outcomes with no Rule labels. Restrict both compared policies to reviews with a direction-specific food cue, so the ordinary search policy handles no-cue steps. The final network paid the new source in seeds 32 and 34 and failed on the left cue in seeds 31 and 33. It returned a paid depot dose in seed 32 and no other local-cue case in that panel.

The reflection ablation uses byte-identical weights. The new held-out comparison preserves the preference failure. The unreflected controller reaches the two right-side cues. Mean scoring under reflection sends the worker the opposite way with either available side cue in these four cases. Initial and trained reflected decisions also agree at the relevant first review. This isolates failure of the measured inference variant and gives no basis for a general behavioral or species claim.

## Scope and preserved guarantees

The 15 mm upper limit is an engineering cap for the existing adjacent surface waypoints. The experiment exercises re-evaluation between native legs, not an interruption inside a physical movement. The local stimulus is a Core food cue. No chemical plume, new hazard, underground steering or social task policy was exercised here. The model receives egocentric candidates, with IDs, intervention placement, decision time and coordinates kept in host evidence. Native physics evaluates the requested edge and can subsequently reject it as conditions change. Original task ownership, movement power and material transactions remain with its existing runtime.

Every completed pair passed the native mass, water, energy and soil checks. Passive review reproduced ordinary native snapshots and state/trace hashes. An out-of-mask choice rolled back exactly. Fixed policies passed compact restore and split-advance comparison. The Windows Release build passed all 298 inherited CTests. The browser test exercised the actual feed release, continuous motion, same-clock collection and depot jumps, the missed-left case, distant control, and both languages.

The Windows Debug worker built with ASan and UBSan passed the masked policy check and both placements on a new seed 32 cut. The isolated check used the Release live executable to produce the starting compact and the instrumented worker to verify ordinary equality, invalid-choice rollback, and restore of the fixed policies. The temporary sanitizer build was removed after verifying the results.

## Recompute or repeat

`python -B -m tools.verify_native_worker_steering` checks all published event-linked moves, material sums, registered seeds, weights and comparison receipts. The three browser recordings occupy about 4.3 MB in total. The original, ranked and reflection receipts are in [steering_evidence](steering_evidence/). Training retains weights and summary receipts. Isolated native cuts and sampled histories are discarded after use.

The Windows viewer uses `tools/start_native_renewal_view.cmd --steering`. Regenerate with the Release `antworld_m0_live` and `antworld_native_worker` targets:

```powershell
python -B -m tools.run_native_worker_steering fit --core build/m0-live/antworld_m0_live.exe --output out/steering-first-fit
python -B -m tools.run_native_worker_steering assess --core build/m0-live/antworld_m0_live.exe --weights out/steering-first-fit --output out/steering-first-report
python -B -m tools.run_native_worker_steering rank --core build/m0-live/antworld_m0_live.exe --output out/steering-ranked-fit
python -B -m tools.run_native_worker_steering rank-assess --core build/m0-live/antworld_m0_live.exe --weights out/steering-ranked-fit --output out/steering-ranked-report
python -B -m tools.run_native_worker_steering mirror-assess --core build/m0-live/antworld_m0_live.exe --weights out/steering-ranked-fit --output out/steering-mirror-report
```

The three studies have separate source commits and original binary identities. Reruns against newer builds expose any identity differences. Reproducing exact archived process identities requires the original source revision and compiler. The results remain separate from the native hydration and brood-care training gate.
