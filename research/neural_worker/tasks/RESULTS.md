# Local task choice results

**Native execution and replay passed. The recurrent policy is `NO_GO` for a larger task assay under the frozen criteria.** The network did learn a sequence that addresses its own and other ants' needs in the same episode. It fell short on rehydration and on changing task order when initial hydration changed.

## Model and comparison

The [protocol](PROTOCOL.md) was recorded before training at `b0c424a2d970b34b01596327711331dd3916d767`. Each policy received the same 49-feature local observation and eight-action mask. The 20-unit recurrent policy has 1,589 weights and biases including its value head. At each decision the policy chooses a task. The shared motor turns that task into one bounded movement, collection, ingestion, transfer or rest proposal. C++ applies time, distance and contact checks, resource payments, physiological absorption and death. A contact with a queen or larva can result in an actual transfer with a recipient, dose and event ID. Resident state and prior action feedback belong to the focal worker.

The cold fit used native rewards for 2,880 training episodes. It completed just 2/16 mixed development trials. All 16 made a social transfer before ingesting water and four died dehydrated. The [cold weights and development trials](development/cold/) record those outcomes. Before blind access, the next fit used 320 warm-up updates from the fixed local rule, then 120 actor-critic updates from native outcomes with a rule cross-entropy term. That run took 10,560 episodes and 490,931 decisions. Only the frozen model and local mask choose actions during evaluation. Each ant owns a separate recurrent state. The reset arm clears this state before each decision and keeps the immediately preceding action feedback. The assisted weights were frozen at `fe787d7db60283310c85f89c0f35991a5891beb3` before running the blind cases. [Training receipt](evidence/training.json).

## Blind outcomes

There were 288 episodes in total, four conditions with 24 held-out seeds each under three arms. Training and evaluation used separate seed ranges and layout groups. The following counts are for the thirsty worker with an available water source and a larva present.

| Outcome by 24 simulated seconds | Local Rule | Recurrent | Same weights with memory reset |
|---|---:|---:|---:|
| All four material goals and survival | 15/24 | 12/24 | 0/24 |
| Worker survived | 24/24 | 16/24 | 24/24 |
| Worker absorbed at least 25 µg water | 24/24 | 24/24 | 24/24 |
| Worker ingested at least 30 µg carbohydrate | 20/24 | 20/24 | 0/24 |
| Queen received at least 18 µg carbohydrate | 15/24 | 20/24 | 0/24 |
| Larva received at least 12 µg protein | 24/24 | 24/24 | 0/24 |

The paired joint-outcome difference for recurrent minus Rule was −12.5 percentage points. A seed-pair percentile bootstrap interval was [−41.7, +16.7] points. The reset arm's joint result was lower by 50 points [29.2, 70.8] than its recurrent counterpart. This measures sensitivity of the trained policy to clearing its memory, including the altered internal state distribution. The reset arm kept staying hydrated and missed the food and social targets.

All 24 episodes per arm with sealed water had zero water collection and focal workers died dehydrated. All three arms produced zero larval transfers without a larva. In the hydrated condition 24/24 workers per arm survived. Recurrent workers ingested water before their first social transfer on 24/24 thirsty trials and 24/24 hydrated trials. The corresponding Rule counts were 24/24 and 0/24. This is a failed context response criterion for the network. The full data include times, causes of death and rejected attempts. [Complete paired trials](evidence/paired.csv) · [Recomputed analysis](evidence/analysis.json).

## What a failed trial shows

All eight recurrent deaths in the mixed condition followed exactly one 80 µg water collection, one ingestion of that load and absorption of 64 µg. In replay seed 63000, 16 µg went to the queen at 3.130 s. The worker also fed the larva and ingested carbohydrate. After losing local access to the water cue, it kept exploring and died at 21.000 s with zero water in its body and crop, and 2,605,000 nJ body energy. Food was still detectable at its final choice. Rule in the same scene collected and ingested two 80 µg water loads and survived the 24-second trial. The failure exposes the interaction between social allocation, departure from a sensed source, and repeated hydration. A future intervention can isolate returning to a previously sensed water source under changed body water, including a case where the remembered approach has become blocked. [Rule witness](evidence/trace-mixed-rule.json) · [Recurrent witness](evidence/trace-mixed-rnn.json).

The experiment uses stationary recipients, one focal controller, a flat arena and engineering physiology values. It covers feeding as a larval care action. Contact perception uses bounded reach and a coarse demand proxy. Colony coordination, caste-dependent reproduction, calibrated species behavior and long-run persistence of the learned policy are separate experiments. The compiled simulation Core sources and public headers are byte-identical to the preceding navigation branch.

## Replay and reproduce

Start a local file server from the checkout root and open the [paired replay](http://127.0.0.1:8765/tasks/replay.html). Choose an intervention from **Condition**. **Next decision or fact** advances through native events and task choices. The dose cards show final amounts measured in the selected recording while the cue panel shows what was available to the controller at the chosen time. **Jump to end** shows both outcomes.

```powershell
python -B -m http.server 8765 --bind 127.0.0.1 --directory research/neural_worker
```

The native executable uses the same configuration as the prior pilot and needs no additional library. A new output directory preserves the frozen receipts.

```powershell
cmake --build build/m0-live --target antworld_worker_task
$worker = 'build/m0-live/antworld_worker_task.exe'
& $worker gate research/neural_worker/tasks/evidence/model.weights
python -B -m tools.neural_worker_tasks verify --binary $worker
python -B -m tools.neural_worker_tasks train --assisted --binary $worker --evidence out/worker-task-reproduction
python -B -m tools.neural_worker_tasks collect --binary $worker --evidence out/worker-task-reproduction
```

The verifier recomputes the blind outcome from the table, tests physical constraints and recalculates doses from eight ordered raw traces. The original binary also reproduced those traces field for field. Windows Release CTest passed 296/296, and all three pilot gates passed again with the final executable. The task gate passed in a Debug build with ASan and UBSan, including continuation with the frozen recurrent weights. Chrome automation exercised all four interventions, the jump controls and the distinction between ingesting water into the crop and absorbing it. The previous navigation verifier reproduced 448 rows and eight witnesses. [Archive hashes](evidence/receipt.json) · [Browser receipt](browser-receipt.json).
