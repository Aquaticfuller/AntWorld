# Repeated hydration and return to care

The experimental worker chooses among the existing eight local actions. The common native arena provides an optional water-return motor built only from the worker's previously committed moves and paid pickup location. The physics, physiology, supplies, and legacy task semantics are retained. All movement, uptake, social doses and deaths come from native Core facts or settled read-only state cuts. No production policy is selected in this assay.

## Reward change

The baseline keeps the original cumulative caps and the original terminal nutrition targets. The new reward estimates time below body-water and energy ranges from the settled decision cuts. Each new dose can earn restoration credit for native absorption, scaled by the initial deficit of the decision interval. Pickup and ingestion are recorded separately and receive no direct restoration reward. Actual queen carbohydrate and larval protein payments after a second verified recovery receive their own progress rewards. The ordinary terminal survival and death terms remain. These weights and physiological thresholds are engineering assumptions, as is the 56-second time window.

The first study trained each reward from the same random starting weights for 6,000 updates of 32 episodes. The final 100 updates of the new reward completed 1,458 of 1,600 eligible sampled training episodes. The best eligible greedy checkpoint on the independent development layouts completed 46/64 mixed cases and survived in all 64. The sampled-inference comparator had a best worst-layout score of 15/32, against 23/32 for the greedy checkpoint. The original [development evidence](evidence/development.csv) and [sampling check](evidence/development-sampled.csv) preserve these failures.

The next [preregistered study](DIVERSE_TRAINING_PROTOCOL.md) broadens the training layouts while retaining the physical inputs and fixed development and blind layouts. Both rewards retrained from scratch for 8,000 updates of 32 episodes. Development alone selects checkpoints and action selection before opening the blind split. The same per-episode random streams and scenario draws are prescribed for both fits. Fixed Local Rule uses the shared inputs and motor without training.

## Independent evaluation

The full chain requires a separate paid water pickup, ingestion and absorption after renewed demand, followed by positive threshold doses to both the queen and larva and survival through the horizon. The 90% gate applies to the mixed condition and to each of its two layout groups. Sealed water and absent brood remain independently checked negative controls. The [full trial table](varied/paired.csv) and [recomputed analysis](varied/analysis.json) retain all runs, including decision cutoffs and deaths.

| Mixed held-out endpoint | Local Rule | Old reward | New reward |
|---|---:|---:|---:|
| Second recovery | 128/128 | 81/128 | 126/128 |
| Survived the horizon | 128/128 | 128/128 | 99/128 |
| Complete chain | 94/128 | 67/128 | 96/128 |

**NO_GO.** The mixed full chain reached 75.0%, with 32/64 and 64/64 in the two layouts. The 29 deaths in the new arm were all energy deaths in the layout where the food was initially farther from the worker. Across the 128 matched route cuts, the new arm chose to seek water as its first action in 16. All 128 eventually chose to seek water and made a second pickup. Withholding the remembered route at those identical cuts reduced second pickups to 122 and recoveries to 122. The new arm completed 99 rather than 96 full chains when the remembered route was withheld. This shows an interaction with exploration and the eventual energy budget. The selection at the first decision alone does not classify a worker as unwilling to drink.

In replay seed 66000, the random worker made no pickup and died dehydrated at 5.750 s. The intermediate worker first sensed food at 25.250 s, successfully collected it and finished the chain. The selected final worker recovered at 8.120 s, took 43 exploration decisions without sensing food, and died of energy depletion at 35.264 s. Withholding the route on the shared prefix delayed the second recovery but changed the exploration trajectory. That worker discovered food at 16.170 s and finished the chain. The regularity across the failed layout warrants a separate test of the exploration motor with fresh blind seeds.

## Play and reproduce

Run the read-only viewer from the repository root with Python 3.11 or newer, then open [the repeated hydration replay](http://127.0.0.1:8765/renewal/replay.html).

```powershell
python -B -m http.server 8765 --bind 127.0.0.1 --directory research/neural_worker
```

The replay menu contains initial, intermediate, and selected weights on the same blind seed, alongside the fixed Rule, the matched route intervention, and the sealed-source control. The timeline exposes decision cuts and committed resource and physiology facts. Select **Renewed demand** to advance to the first measured recurrence in the displayed recordings, or **End** for the complete post-return feeding doses. The same-source unavailability replay uses the same world history up to the defined intervention, then falls back to direct sensing and free exploration.

The native C++ target and verification commands use no extra training runtime. The verifier checks hashes, recomputes the complete outcome table and pair comparisons, independently totals witness facts, and checks the shared pre-intervention trace. With the exact recorded assessment executable it also reruns all published replays. Use an unused scratch destination for a fresh fit and freeze its development assessment in a separate commit before collecting blind outcomes.

```powershell
cmake --build build/m0-live --target antworld_worker_task
$worker = 'build/m0-live/antworld_worker_task.exe'
& $worker renewal-gate
python -B -m tools.neural_worker_renewal verify --binary $worker --target research/neural_worker/renewal/varied

$fit = 'out/renewal-reproduction/fit'
$assay = 'out/renewal-reproduction/assessment'
python -B -m tools.neural_worker_renewal train --binary $worker --target $fit --suite varied --reward old
python -B -m tools.neural_worker_renewal train --binary $worker --target $fit --suite varied --reward new
python -B -m tools.neural_worker_renewal develop --binary $worker --target $assay --training $fit
python -B -m tools.neural_worker_renewal sample-checks --binary $worker --target $assay
python -B -m tools.neural_worker_renewal collect --binary $worker --target $assay
```
