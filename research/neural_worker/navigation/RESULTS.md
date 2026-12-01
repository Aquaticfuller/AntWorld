# Single-worker navigation follow-up

**Decision.** Shared physical contract `PASS`. Neural navigation `NO_GO` under the preregistered criteria. Local Rule is the reference controller for this single-worker assay. Recruitment and colony integration remain outside the tested scope.

## What changed

Both controllers see the same local food cues, route memory, legal directions, and the existing decaying trail field. Returning with a paid load deposits signal through the native movement transaction. The forward sample is available at a regular choice, and a 180 ms stationary action exposes side samples and a cell-face barrier contact proxy. Native movement includes an additional 80 ms for a quarter turn or 160 ms for a reversal. The turn interval is part of the scheduled movement and its energy charge. The replay shows that leading interval from the request and its committed result.

The fork intervention uses a paid familiarization round trip. The worker learns the outbound branch, then marks either that branch or the opposite branch on the loaded return. The unmarked opposing-return control uses the same return, tracks the same heading and disables chemical deposition. The closure fixture blocks one cell only after the first committed depot credit. The pilot envelope holds this gate configuration and reproduces the same choice after continuation. The public Core checkpoint format is the historical format. The pilot reader recognizes a trip-ending pause only with its immediately preceding paid credit, and a 1 ms deferral only when the regular wake coincides with the credit.

The assay is a flat cardinal lattice. Probe geometry, trail strength, speed and turn timings are `ENGINEERING_FIXTURE`. The control policies operate through the same legal action mask. The scripted familiarization is excluded from policy scores and consumes physical time, ingredients and part of the common episode budget.

## Why the original worker changed sides

At 30.840 s in archived seed 30000, the worker had a remembered east edge and no food cue at the next departure. For each counterfactual, directional inputs and their legal bits were rotated together while the remembered world edge, terrain, cargo and internal state were held fixed. The primary frozen v1 MLP preferred south at 99.85% facing south and west at 99.70% facing west. In the actual west-facing frame, it assigned the remembered east edge about 0.00048%. Rule chose the remembered east edge in all four frames. This is a single-frame orientation intervention on the original network. Probability, recorded choice and bearing are available in [orientation.json](evidence/orientation.json).

## Frozen blind comparison

The [protocol](PROTOCOL.md) was committed at `b32bef116fecc80a14c410b5ad547dd79d42eb23`. Each MLP trained for 160 updates and 3,840 episodes. The three trained weights were frozen at `920d2db8ad263d25d1131ee3460e18487b3c52b4` before running the held-out cases. Scored cases consist of seven conditions, 16 trials each and four arms. Each table cell shows at least one paid delivery / three paid deliveries out of 16 trials. The setup delivery is omitted.

| Condition | Local Rule | Primary MLP | MLP 2 | MLP 3 |
|---|---:|---:|---:|---:|
| Fresh fork | 16 / 16 | 16 / 16 | 16 / 16 | 16 / 16 |
| Familiar route, trail disabled | 16 / 16 | 16 / 16 | 16 / 16 | 16 / 16 |
| Familiar route and aligned trail | 16 / 16 | 16 / 16 | 16 / 16 | 16 / 16 |
| Opposing return, trail disabled | 16 / 16 | 16 / 16 | 16 / 16 | 16 / 16 |
| Opposing return with trail | 16 / 16 | 16 / 16 | 16 / 16 | 16 / 16 |
| Familiar passage closes | 16 / 16 | 16 / 16 | 16 / 15 | 16 / 16 |
| Unfamiliar narrow opening | 10 / 8 | 4 / 0 | 2 / 0 | 4 / 0 |

- At a narrow opening, the paired primary-minus-Rule difference for three trips was −50 percentage points. The seed-pair percentile bootstrap interval was [−75, −25] points. It describes variability across the sampled software seeds in this layout. The Rule also failed to deliver once in six narrow cases. In the preselected seed 56200 both fail. Rule gets through the opening and keeps searching. The primary MLP makes 239 movements and remains on the depot side.
- After closure, both primary MLP and Rule completed three trips in all 16 trials. The median first-trip path ratios to the shortest legal round trip were 1.79 and 1.08, respectively. In the four narrow cases in which both delivered, the corresponding ratios were 2.83 and 2.59. All 448 runs showed zero closed-cell visits and zero rejected actions.
- With a familiar route and no trail, Rule chose the remembered opening first in 16/16 trials. All three networks did so in 0/16. With the return via the opposite branch, all four controllers chose the remembered opening in 16/16 trials regardless of trail deposition. The unmarked control supports an explanation involving the return heading. The evidence does not identify the primary network as responding to the opposing trail. In the aligned condition the Rule selected the positive sampled edge in 16/16 trials and all three MLPs selected the other edge first.
- On the fresh fork the primary reached its first credit in a median 21.762 s, versus 24.411 s for Rule. It took fewer recorded reversals and fewer probes. In narrow layouts it also probed far less often and completed fewer trips. Differences in probe and reversal counts combine choice, route and termination effects. They cannot establish a species activity rate or a biological mechanism.

The paired rows include every held-out case, including choice limits and incomplete trips. Each native rollout checks source balance, carried and delivered ingredients, water and dissipated energy. The replay verifier also recomputes the trip credits and gate boundary directly from the ordered native facts. See [paired.csv](evidence/paired.csv), [analysis.json](evidence/analysis.json) and the [SHA-256 receipt](evidence/receipt.json).

## Biological interpretation and limits

In a black garden ant T-fork experiment, experienced foragers often preferred the learned branch when trail and memory disagreed. This supports testing the two inputs independently. The simulated fork does not estimate the published proportion. [Grüter et al., 2011](https://link.springer.com/article/10.1007/s00265-010-1020-2).

In a separate black garden ant walkway experiment, trail and memory together affected speed and path straightness. The present assay fixes translation speed by whether the worker is loaded. A future test of changes in speed or checking frequency would need measured trajectories and an independently specified policy test. [Czaczkes et al., 2011](https://pmc.ncbi.nlm.nih.gov/articles/PMC3130237/).

The remaining engineering question for single-worker navigation is how to recover when the worker has walked along a long wall without finding a passage. The 56200 witness localizes this before the first crossing. A test of a bounded local search memory would need unfamiliar wall and gap positions plus controls showing that the policy still chooses familiar routes when they remain available. The current evidence qualifies the shared harness and records specific failures of each controller.

## Replay and reproduction

From the root of the checkout, start the local file server.

```powershell
python -B -m http.server 8765 --bind 127.0.0.1 --directory research/neural_worker
```

Open the [closure comparison](http://127.0.0.1:8765/replay.html?case=closure), click **Skip familiarization**, then **Next decision or fact**. The gate turns red at its native credit. The panels display the chosen move, sensed trail and probe contact at the actual choice boundary. The path joins committed positions. Use the interpolation checkbox to show simulated elapsed time within each completed straight segment. The scenario selector also provides the opposing-trail pair, its same-heading unmarked control, the narrow failure pair and the original pilot. For offline use, choose the paired trace JSON files manually in `replay.html`.

Use the existing build or build `antworld_neural_worker` using the [pilot instructions](../README.md). The following Windows example uses the existing Ninja build. The training and collection commands target a fresh, small output directory.

```powershell
$pilot = 'build/m0-live/antworld_neural_worker.exe'
& $pilot navigation-gate
python -B -m tools.neural_worker_navigation orientation
python -B -m tools.neural_worker_navigation verify --binary $pilot
python -B -m tools.neural_worker_navigation train --binary $pilot --evidence out/navigation-reproduction
python -B -m tools.neural_worker_navigation collect --binary $pilot --evidence out/navigation-reproduction
python -B -m tools.neural_worker_navigation verify --binary $pilot --evidence out/navigation-reproduction
```

An exact binary replays the eight witnesses field for field. Other builds compare ordered event identities, move cells, choice times, charged energy, delivered ingredients and positive deposition decisions. Run `navigation-eval <rule|weights>` for the full paired rows of each arm. The archived weights, raw rows and witnesses total 1.84 MB.

## Verification

| Check | Result |
|---|---|
| Windows Release CTest with SQLite | 295/295 |
| Windows Debug with ASan and UBSan, pilot gates | 2/2 |
| Original frozen pilot replay and analysis | Passed |
| New blind analysis and native witness replay | 448 case rows and eight exact native witnesses checked |
| Physics 156 and 157 paired continuation | 2,906 and 5,603 new facts, respectively, with identical fact, frame and compact resume bytes in both builds |
| Chrome playback, step, gate, touch cue and field controls | Passed |

The browser check runs with `node op0/tests/browser_smoke.mjs <chromium-path> 'http://127.0.0.1:8765/replay.html?case=closure' out/navigation-browser pilot-navigation`. The [browser receipt](navigation-browser.json), [screenshot](navigation-closure.png) and [legacy byte comparison](physics-legacy.json) provide compact supporting records. These are single-worker engineering results. Existing ecological and biological qualification decisions retain their prior scope.
