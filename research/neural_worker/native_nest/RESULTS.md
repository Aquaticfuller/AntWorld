# Native single-nest decision bridge qualification

The engineering integration passed on the four [frozen development cases](SCENARIOS.md). Training coverage was insufficient. Learned policy training, a standalone same-interface Rule, unseen-seed assessment and recruitment were left unrun. Physics 157 remains the ordinary controller's model. These results concern a single focal worker, in an intact colony, from the first natural worker eclosion through 48 simulated hours.

## Paired native continuations

Each case starts from the same compact cut in all arms. Native Rule runs directly. Echo replays the native proposal at every exposed decision. The technical intervention supplies one different admitted proposal at the first request, then echoes native choices on its own resulting trajectory. An admitted proposal still faces native arbitration, geometry, action scheduling, payment and execution. Zero offered decisions are reported as zero exposure, including when the executable and continuity tests succeed.

| Supply | Seed | Focal worker | Native facts | Focal autonomy facts | Echo opportunities | Ordered start, collection and delivery sequences (native / alternate) | Alternate final state changed |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Nearby | 1 | 8 | 28042 | 302 | 3 | 5 / 4 | Yes |
| Nearby | 2 | 9 | 54205 | 383 | 1 | 2 / 3 | Yes |
| Absent external supply | 1 | 4 | 619866 | 270 | 1 | 0 / 0 | Yes |
| Absent external supply | 2 | 5 | 153160 | 306 | 0 | 0 / 0 | No offer |

The app compares every committed post-cut fact between Native Rule and Echo. It checks byte equality of the terminal checkpoint frame and compact save, equality of the native state and trace hashes, and equality after an independent midpoint save and restore. The midpoint uses the same stateless policy and a different advance partition. All four cases match. At the three exercised cuts, both out-of-range and masked-in-range replies left compact bytes and the pending request unchanged. The post-probe check is inside the Core transaction, so a missing or changed response boundary cannot commit a partial advance. The ordinary path has no attached controller. The test compares new-binary paths and compact continuity, with historical regressions checked separately.

The C++ ledger checks passed for nutrients (including water), energy, founding lipid and soil. Across both absent-supply worlds and all three arms there were zero positive food collection or delivery facts in the entire post-cut history. An underground wick was still present. All enrolled workers and their queens were alive at the endpoints; these are right-censored survival observations.

Ordered event sequences require a focal `ForagingStarted`, then positive `FoodCollected`, then positive `FoodDelivered`. Native program activation can occur without a surface crossing, and crop-only liquid return can occur without a depot credit. These counts do not establish physical round trips or source attribution for later transfers. The two nearby native continuations recorded 29 and 12 focal `NutritionTransferred` facts. Nestmate transfer, recipient uptake and recovery require distinct links. The focal workers had zero direct-wick ingestion and zero `FoundingRation` facts over these four Echo windows. The absence of a direct sip does not rule out water acquired in collected food.

## Decision coverage and training admission

The general native work boundary exposes positive-weight candidates. In the nearby cases the only observed mask was Rest with BroodCare. The first absent case also offered Excavate. The separate refill-versus-share boundary checks coexistence of a native refill plan and a local food offer in a non-urgent state. It produced zero requests. Across 1261 focal `AutonomyDecision` facts, only five multi-choice requests reached the bridge. Three one-proposal interventions changed the final state, with opposite directions of change in the nearby sequence counts. This demonstrates influence within the native lifecycle and insufficient exposure for learning the intended nutrition and care tradeoffs.

The next training gate needs independent collection of local, payable candidate plans for self-intake, nestmate exchange, brood feeding and resource acquisition. Candidate eligibility must retain reachability, traffic, owned work and urgency. Some existing native branches compute an option only after an earlier one has been excluded. A later assay can qualify simultaneous parents of a decision using actual local signals, distinguish proposals from committed action outcomes, and look for repeated deprivation and recovery in natural post-eclosion histories. Split qualifying scenarios by founding ancestry, seed and geometry before training. The original isolated-assay learning curve supplies no native coverage or performance credit.

## Reproduction and storage

Use Python 3.11 or later and a CMake build with SQLite enabled. From the repository root, for a single-configuration Windows build:

```powershell
cmake --build build/m0-live --config Release --target antworld_m0_live antworld_native_worker
python -B -m tools.run_native_worker_nest --core build/m0-live/antworld_m0_live.exe --worker build/m0-live/antworld_native_worker.exe
```

The driver validates natural birth and eclosion from native facts, checks the physics, writes one temporary compact cut, rereads it, and removes the temporary directory after the case. No full historical journal is written to disk. The first run's [receipt](qualification_v1.json) retains the two host-budget failures. The second run's [receipt](qualification_v2.json) includes native aggregate counts, first event witnesses, input and program hashes, and its confirmation of compact continuity. The receipt SHA-256 is `78318c3dd9c871ad406e234d3d95075b84e046a3a295de99d7bd8500617a14cf`. The two receipts total 178515 bytes and the largest temporary starting cut was under 354 KB. One absent case emitted 619866 facts in memory even with zero food transactions. The app's 1000000-fact cap bounds this study and applies only to the experimental host. Measure exploration-event throughput and memory before scaling enrollment. Runner wall times of 2.10–62.03 seconds for all arms per case are diagnostic observations from a local Windows session.

The Windows Release build passed 297/297 existing CTests. A separate `--seed 1 --supply nearby --require-exercise` driver run passed, including a state-changing alternative and both invalid-reply tests. It reproduced the first case's runner stdout digest. The Release CI matrix includes this bounded scenario for Windows and Linux. No biological validation or policy promotion was performed.
