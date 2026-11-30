# Neural Worker Pilot NWP-0–2 results and decision

**NWP-0 PASS. NWP-1 and NWP-2 PASS for the preregistered single-worker surface assay. GO for independent review of a possible research extension.** The candidate remains opt-in, and no recruitment or colony trial was performed. The experiment measures engineering task completion and does not establish ant behavioral realism or long-term colony survival.

## Native gate

The identical interface admits actual movements, collection and depot handoff in the native validator. The smallest fixed Rule replay (seed 11) produced three distinct choices to depart, source debits and linked loaded traversals. The three destination credits were 160 µg each at 6,322, 11,822, and 17,322 ms. Each credit was 80 µg carbohydrate and 80 µg water. The validator recomputes the chain from ordered fact IDs, worker identity, positions, durations, energy use and materials. The 240 µg control produced one 160 µg and one partial 80 µg load in the Rule, with no third credit.

The gate covers masked-intent rejection without mutation, a native committed-event budget failure without partial mutation, no observation change when hidden food is moved, seeded reset, snapshot restore during an outing, exact state and fact equality after continuation, a real energy death, and blocked and missing stock. Training found an additional same-timestamp review after delivery, recorded in [the timing incident](TRAINING_ABORT.md). Only a colliding pilot review now moves one millisecond later. The repeated-trip test proves the paid delivery commits before the next policy chooses a departure.

## Paired holdouts

Both policies receive the same local observations, memory, masks and motor. The primary trial uses initialization 1. All 72 holdouts had at least three available loads and an independent static physical path. Both rate denominators are 72. The two other independent training initializations were frozen before opening the holdout and appear without selection. The evaluation archive has 928 rows, including all development, blind, control and input-ablation runs.

| Controller | First legal delivery | Three legal deliveries | Median time to first, successful cases only |
|---|---:|---:|---:|
| Same-interface Rule | 65/72 | 43/72 | 35.022 s |
| MLP 1, primary | 72/72 | 65/72 | 28.568 s |
| MLP 2 | 71/72 | 52/72 | 30.404 s |
| MLP 3 | 72/72 | 70/72 | 27.585 s |
| Masked Random | 0/72 | 0/72 | Unobserved |

The primary paired three-trip improvement is 30.6 percentage points (95% stratified paired bootstrap interval, +18.1 to +43.1 points). First delivery improves by +9.7 points (+4.2 to +16.7). Among the 65 jointly successful worlds, the median relative reduction in time to first delivery is 18.2% (7.9% to 29.4%). Staggered completion was 30/36 versus 18/36 and Islands was 35/36 versus 25/36. Initializations 2 and 3 also improve the point estimate for three trips. Their primary-vs-Rule gain intervals are 0.0 to 25.0 and 25.0 to 50.0 points, respectively. Software seeds represent simulated repetitions.

Primary MLP delivered 462.2 µg per world on average, versus 380.0 for Rule. The median paid total energy was 26.01 mJ versus 27.36 mJ, and median movement events were 114 versus 132. The median interval between sequential successful deliveries was 27.943 s in primary MLP and 24.200 s in Rule. These intervals select the set of trips that actually finished. All seven primary blind misses reached the decision cap. Six had completed two deliveries and one had completed one.

The separate Gate development family has a full-width crosscut with only a short opening. Primary MLP completes 7/32 three-trip worlds and the Rule 13/32. Generalization to that geometry is unqualified. Removing the learned route successor lowers primary three-trip results from 65/72 to 55/72. Removing the directional food cue lowers them to 4/72. The same-interface Rule reaches 25/72 and 19/72 under those respective ablations. The current-trip return trace remains available in both ablations. These are zeroed-readout interventions on fixed policies, so their effects describe input reliance under this fixture and possible out-of-distribution observations.

Across each policy, six physically blocked and six empty-source cases deposited no mass, six low-energy cases died without depositing, and the six short-stock trials never credited a third load. Primary MLP delivered two loads in four short-stock cases and one in the other two. Source exhaustion and incomplete trials remain in the evaluation. [Raw evaluation](evidence/evaluation.csv) and [recomputed analysis](evidence/analysis.json).

## Training, cost and determinism

Three independent CPU runs completed all 160 updates and 3,840 episodes each, 1,536,033 native decisions in total. Release used llvm-mingw 23.1.5 on Windows. The parallel processes took 29.06–30.82 seconds each and reported 7.35–7.40 MiB peak working set. Each frozen model is approximately 24 kB. The pre-fit same-interface Rule check on 288 training worlds measured 57,239 choices/s on this workstation. The full PPO runs processed about 17,000 choices/s per process including optimization. These are host workload observations, separate from surviving application performance gates.

The first initialization was independently retrained with the same binary and seed after freezing. Its weights matched SHA-256 `2c67579fb79eb982705db8b05568a02b40492f9db4886e1ce9c7149fe496b462` byte for byte. Cross-compiler training-bit equivalence is outside this check. [Frozen weight and process receipt](evidence/weights.json).

## Compatibility and verification

* The Windows Release build passed 294/294 CTest, including the prior 293 tests and the new engineering gate. Commands were `cmake --build build/m0-live --parallel 5` and `ctest --test-dir build/m0-live --output-on-failure -j 5`.
* The isolated NWP test passed under Windows Debug with ASan and UBSan, configured with `-DANTWORLD_STORAGE=OFF -DANTWORLD_SANITIZERS=ON`. Full matrix coverage uses the existing GitHub workflow, which also reruns the representative evidence on Release.
* The reviewed v103 executable and the updated executable each continued the same Physics 157 cut for three hours. All 5,603 new canonical facts, terminal frame, compact snapshot and resumed suffix matched byte for byte. The original Physics 156 cut was independently tested and also matched across the binaries, with 2,906 new facts. Both runs checked the ledgers. [Legacy replay receipt](evidence/physics157.json).
* In Chrome 158 on Windows, the recorded pair loaded over localhost, play and pause switched state, stepping advanced to the next recorded action, and seeking showed two Rule deposits and three MLP deposits. Switching to the blocked control showed zero deposits. The screenshot is the same paired replay at the end of the common slider. [Paired replay screenshot](evidence/replay-pair.png).
* The first Windows MSVC run found a pre-existing C4456 shadowed local in connector decoding. The compatibility follow-up only renames that local pair. Its byte-comparison test uses the same fixed Physics 156 and 157 inputs. [Initial Windows build](https://github.com/Aquaticfuller/AntWorld/actions/runs/46536080898/job/142262262008).
* The same-interface Rule, fixed MLP and Physics 157 historical interventions are separate evidence. The pilot's two-dimensional, single-worker carrier does not exercise oral transfer, vertical navigation, role competition, trails, or founding physiology. The explicit in-process pilot envelope contains a Core continuation and interface metadata. The externally supplied action sequence or policy RNG still belongs to the runner.

## Review decision

The frozen first-trip, repeated-trip, paired improvement, and physical negative gates all passed. GO applies to this stationary surface protocol. The combination of Gate-family failures and cue dependence is reason to narrow any follow-up to local navigation transfer, including a fresh holdout for restrictive openings and the original aggregate endpoints. Any decision to add workers or deploy a controller in a founding world remains separate. The existing Physics 157 live policy, B06 and the historical biological qualification outcomes retain their original scope.
