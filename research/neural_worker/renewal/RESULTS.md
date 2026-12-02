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

In replay seed 66000, the random worker made no pickup and died dehydrated at 5.750 s. The intermediate worker first sensed food at 25.250 s, successfully collected it and finished the chain. The selected final worker recovered at 8.120 s, took 43 exploration decisions without sensing food, and died of energy depletion at 35.264 s. Withholding the route on the shared prefix delayed the second recovery but changed the exploration trajectory. That worker discovered food at 16.170 s and finished the chain. Of the 29 energy deaths, 24 occurred without ingesting any collected carbohydrate. The remaining five did ingest some. The 29 deaths cannot all be attributed to one observed cause beyond energy exhaustion.

## Food search follow-up

The [follow-up protocol](FOOD_SEARCH_PROTOCOL.md) changes the tie break between equally visited, currently clear neighboring cells. The motor prefers a smaller squared displacement from the worker's starting point, then applies the previous heading tie break. It uses experienced movement and local exits. The network still decides whether to explore and which task to pursue. Water sensing, remembered-route availability, motion durations, contact checks, and all physiological configuration remain the same.

A paired motor swap in the 64 new mixed development cases kept the earlier policy weights fixed. The new reward went from 63 to 56 full chains, the old reward from 33 to 32, and Rule from 32 to 36. This experiment did not support directly transplanting the motor under the trained policy. The subsequent fits start from the same random weights and share the new motor and varied training layouts in both reward arms. The new hold-out uses seeds 68000–68127. It retains the same body and nutrition rules, metrics and gate from the first blind study. Direct comparisons between the two blind cohorts mix layout and policy changes, so the paired motor swap is reported separately.

**GO_FOR_LONGER_SINGLE_WORKER_ASSAY.** In the new mixed blind set, the candidate completed 123/128 full chains (96.1%, 95% Wilson interval 91.2–98.3%). It cleared the 90% minimum in both blind layouts (62/64 and 61/64), with 128/128 second recoveries and survivors. The experimental policy was selected at update 3,500 by its predeclared development ranking (61/64). The chosen old reward policy is update 3,000. Both fits ran all 6,000 updates of 32 episodes. The three studies together cover 1,280,000 training episodes and 135,724,240 decisions. All six fits started from the same reproducible random initialization and used no rule labels or rule-selected actions.

| New mixed held-out endpoint | Local Rule | Old reward | New reward |
|---|---:|---:|---:|
| Second recovery | 128/128 | 73/128 | 128/128 |
| Survived the horizon | 128/128 | 118/128 | 128/128 |
| Complete chain | 119/128 | 57/128 | 123/128 |

The seed-paired advantage was 51.6 percentage points over the old reward (95% bootstrap interval 43.0 to 60.2 points). The 3.1-point advantage over Rule had an interval of −1.6 to +8.6 points. The data do not resolve a reliable advantage over Rule. Forty-five of the old arm's trials survived without a recorded renewed-demand cut. The sealed-water and absent-brood controls both satisfied their required zero counts. In the initially hydrated condition, the new arm survived and recovered twice in all 128 worlds, but only 59 achieved the entire chain. Mixed-case failures survived with successful second recovery. Two omitted the post-recovery queen dose, and three omitted the post-recovery larval protein. Seed 68004 is the first failure witness and shows a positive queen dose with no post-recovery larval protein.

There were 128 matched route cuts in the candidate's mixed trials. At the common cut, 10 immediately asked to seek water. All 128 eventually asked to seek water, made a paid pickup, and recovered when the remembered-route action was available. Withholding it while retaining direct sensing and exploration reduced repeat recovery to 121/128 and full chains to 112/128. In seed 68000, both branches initially chose food at 3.940 s. The route-available worker recovered again by 8.930 s and its same-prefix counterpart by 15.450 s. The supplied route accounts for part of the result. The learned controller chooses tasks, including when to ask for water, and the shared motor executes a single locally legal step toward the remembered site. The fixture does not establish learned navigation in an unknown world.

See the [paired motor swap](search/motor-check.json), [raw blind trials](search/paired.csv), [blind analysis](search/analysis.json) and [frozen checkpoints](search/assessment.json). The test has one focal policy, two blind mixed layouts, stationary recipients, and a short engineering physiology window. The scope supports a longer single-worker test with more varied spatial and physiological contexts. The weaker hydrated condition and missing after-recovery feeds remain separate endpoints for that test.

## Engineering validation

Windows Release CTest passed 297/297. The Debug ASan/UBSan build passed the native renewal gate and evaluated the new development split with Rule. The earlier 288 task-assay outcomes and eight original witnesses were reproduced exactly after the renewal implementation. Following the search-motor change, all 1,920 original renewal blind rows and ten recorded witnesses reproduced exactly. The Core source and public-header tree identities remain `6938e63807f83bef5efbbe27ea5b422cfb98b1a3` and `76525d3408f3d215b5e3901248620ee26e54a190`.

The archive verifier independently checked the 1,920 rows, 12 witness replays, and paired motor swap for the follow-up. It reran the witnesses with the frozen Windows executable and checked the same-prefix intervention. The in-app browser displayed both studies, synchronized the three checkpoints, correctly jumped to renewed demand, switched the route intervention, and displayed the surviving failure. The follow-up browser test reported zero console errors. Both sanitizer build directories and duplicate scratch outputs are removed after recording the results.

## Play and reproduce

Run the read-only viewer from the repository root with Python 3.11 or newer, then open [the new replay](http://127.0.0.1:8765/renewal/replay.html?study=search&view=learning) or [the first blind assessment](http://127.0.0.1:8765/renewal/replay.html?view=learning).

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
python -B -m tools.neural_worker_renewal verify --binary $worker --target research/neural_worker/renewal/search

$fit = 'out/renewal-reproduction/fit'
$assay = 'out/renewal-reproduction/assessment'
$suite = 'search'
python -B -m tools.neural_worker_renewal train --binary $worker --target $fit --suite $suite --reward old
python -B -m tools.neural_worker_renewal train --binary $worker --target $fit --suite $suite --reward new
python -B -m tools.neural_worker_renewal develop --binary $worker --target $assay --training $fit
python -B -m tools.neural_worker_renewal sample-checks --binary $worker --target $assay
python -B -m tools.neural_worker_renewal collect --binary $worker --target $assay
```

Use `--suite varied` with fresh paths to reproduce the first blind assessment's training. Reproduce the controlled motor swap with the frozen earlier weights:

```powershell
python -B -m tools.neural_worker_renewal motor-check --binary $worker --target out/renewal-reproduction/motor
```
