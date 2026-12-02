# Native renewal engineering qualification

**Joint training admission: `TRAINING_NO_GO`.** The assay verifies repeated own-water recovery and a causal local brood-payment decision. The qualifying interface has yet to show both on a trainable path in two independently founded worlds. The native policy and original Physics 157 remain the production behavior.

## What was built

- Two finite-source, queen-only Physics 157 nests with different shaft orientations and an open or audited barrier condition. Natural eclosion supplies the focal worker. Food and dedicated surface water have separate native source identities. The original in-nest wick remains available.
- A prepayment observation of the focal worker's own water deficit and its body and crop water immediately before positive native uptake into the crop. The assay links this to committed source payment, subsequent absorption and a measured recovery. The water moved by an actual credit may mix in the crop. This assay does not track molecular provenance through mixing.
- A stage-aware brood scorer. Positive `NutritionTransferred` transactions by a worker can feed larvae, as can a qualifying `FoundingRation`. Adult gifts, water-only brood transactions and attempts without payment are reported separately. This corrects the narrower recognition in earlier instrumentation without rewriting its published results.
- Same-cut Native, exact Echo and same-interface Rule replays. A local paired rewind changes one legal response, then returns to the native projection. An assay-only model seam follows its native action and transaction paths. World, event and checkpoint formats remain unchanged.
- A masked 32-input, 12-hidden-unit MLP, seeded initialization and bounded REINFORCE updater. The driver requires a digested admissible panel, frozen budgets and ancestry-disjoint holdout. The [untrained inference receipt](renewal_untrained_inference.json) records five decisions, one native larval payment and no qualifying own deficit. The Windows weight-file round trip and ledgers checked out. No scored weight fitting, model ranking, holdout or 90 percent success claim is reported for this assay.

## Observed traces

| Development comparison | Recorded result | Evidentiary scope |
| --- | --- | --- |
| Seed 1, east barrier, first 48 hours after eclosion | Native and Rule each paid two larval nutrient doses. Neither debited the blocked surface water ID. Neither demonstrated own-water recovery. | Local provisioning and physical control. Wick or mixed food water elsewhere is a separate source. [Paired receipt](renewal_brood_control.json) |
| Seed 2, north open, day 13 to day 17 after eclosion | Both arms recovered four times and paid zero larval rations. All four observed hydration reviews had just one legal answer. | Verified repeated physiology and no learnable hydration choice in this window. [Initial scoped receipt](renewal_focused_initial.json) and [final-build reproduction](renewal_final_north.json) |
| Seed 2, north barrier, same planned late window | Focal worker died during warmup before the specified cut. | Registered negative outcome. No late-window arm or debit was inferred. [Initial scoped receipt](renewal_focused_initial.json) |
| Historical day-225 wick window | Ten direct draws in each arm and zero draws paired with a positive own deficit. | Social cue control from exposed archival ancestry. [Receipt](renewal_social_wick_control.json) |

In the seed 1 east barrier rewind, scheduled wake **7559** at `3933326612 ms` offered local Exchange or BroodCare. Native Exchange led to one adult gift and no focal larval dose within a simulated hour. Choosing only the legal BroodCare alternative led to the native transfer of **76 µg carbohydrate** to larva 14 (fact 20258) and **50 µg carbohydrate** to larva 13 (fact 20357). Neither arm rejected an action in that hour. The causal intervention is the one permitted intent. Different later identities, events, task schedules and resource costs are part of its consequences.

An earlier, broader Rule iteration followed a real path with four recoveries and two larval doses. It also altered unrelated arbitration. The [selected exploratory witness](renewal_rule_broad_witness.json) is from the same seed 2 founding ancestry. It preserves the temporal ordering of retained facts but lacks a matching executable hash and does not qualify the final schema or count as an independent world.

### What interrupted the late provisioning path

In the ordinary seed 2 trajectory, the focal worker retained **735 µg carbohydrate** in its crop during an hour after the first water recovery and did not pay a larva. The recorded wick payment raised settled body water from **23 to 48 µg**. The three live larvae had empty crops at sampled cuts. Nearness and an empty crop do not establish that the available carbohydrate can pay the larva's actual mixture of deficits. The samples do not establish lock state, exact payable demand or every possible offer. [Microscopic state and distances](renewal_north2_micro.json)

One cut showed larva 16 at **4.6964 mm from the mouth and 6.0677 mm from the body center**. The first revision searched a 6 mm body-centered index before enforcing a 6 mm mouth-centered perception check. The final opt-in query expands only the index radius by the actual mouth offset, then applies the original mouth range, line-of-sight, physical approach, lock and resource tests. At another cut, this larva was within both radii with no observed payment. The index error therefore accounts for a lost candidate in some spatial states. Its correction alone does not establish a paid-brood outcome.

The [post-fix east control](renewal_brood_control_after_fix.json) kept both larval doses and zero debits from the blocked pool in both complete arms. The first rewind now sampled an earlier legal opportunity, wake 7230. Neither response at that earlier opportunity produced a larval payment within the one-hour rewind. The earlier causal positive is tied to wake 7559 and is not treated as a result for every candidate wake.

The final-build north replay preserves the four singleton hydration reviews, exact Native/Echo agreement and no paid larval provision. The geometry fix corrects candidate indexing. This control establishes that the indexing defect was not sufficient to explain the missing complete chain.

The [native east discovery trace](renewal_discovery_east_1.json) includes early wick use while the focal animal was not measurably thirsty. The [north discovery trace](renewal_discovery_north_2.json) includes use of finite surface water followed by late dehydration and no live larvae at the terminal cut. [Seed 3](renewal_discovery_north_3.json) and [seed 4](renewal_discovery_north_4.json) exceeded their wall budgets. Seed 4 reached a verified 9.25 days after eclosion. The exposed [archival extension](renewal_archived_oral_exploration.json) recorded paid brood during two days and was censored during its longer attempt. The [initial 26-day open pairs](renewal_open_panel_initial.json) each reached 600 wall seconds without verified endpoints. Their original runner called the timeout `ERROR`. The [registered east late replay](renewal_late_development.json) reached its day-26 enrollment checkpoint and then hit the paired-process wall limit before the day-40 endpoint. The current runner spells this outcome `BUDGET_CENSORED` and includes preparation in the per-case budget. None of the censored cases is included in the independent success count.

## Reproduce

From the repository root on Windows, reuse the existing native Release build and give the runner the actual executables from this checkout. On Linux these targets have the same names without `.exe`.

```powershell
cmake --build build/m0-live --parallel 4
ctest --test-dir build/m0-live --output-on-failure -j 3
$core = 'build/m0-live/antworld_m0_live.exe'
$worker = 'build/m0-live/antworld_native_worker.exe'
python -B -m tools.run_native_worker_renewal --core $core --worker $worker --case east-barrier --discovery-hours 48 --require-controls
python -B -m tools.run_native_worker_renewal --core $core --worker $worker --case archived-wick --require-controls
python -B -m tools.run_native_worker_renewal --core $core --worker $worker --case north-open-focus --case north-barrier-focus
python -B -m tools.train_native_worker_renewal gate research/neural_worker/native_nest/renewal_open_panel_initial.json
```

The gate command exits 1 for a valid no-go receipt. The [recorded gate](renewal_gate.json) records the incomplete long panel separately from the short positive checks. Omit `--case` to run the registered full panel. Compact files are generated in a dedicated `out/` directory and cleaned on normal or censored process exit. Receipts provide executable SHA-256, input compact SHA-256, timing, source IDs and event links where available. Review exact outcome contracts in the [protocol](RENEWAL_PROTOCOL.md).

## Local engineering checks

The Windows incremental Release run passed all 298 CTest tests, including the new masked-policy mechanics check and the existing rollback, history and recovery tests. The two OP0 compact recovery tests passed with Python 3.12. The local repository and historical evidence audit (`python -B tools/ci_verify.py`) passed. Native coupled microscopy and the full-crop negative control also passed. The latest source passed the [paid-brood/barrier](renewal_final_brood.json) and [archival social-wick](renewal_final_social.json) controls. Both cases are included in Release CI. A fresh cross-platform CI result is independent of these local checks.

## Remaining qualification

The next discriminating development experiment is a fixed local overlap of genuine, recurring own thirst and an affordable larval calorie ration, in at least two independently founded nests. Use native finite supply and distinct reachable, blocked and depleted controls. Capture critical mouth pose, source and larva eligibility at the actual wake boundary and replay one committed alternative. Longer replay should use resumable measurement at the same authority boundaries when a process cap makes the current matrix impractical. Scientific validity of this engineering stimulus, robustness across unexposed nest geometries, recruitment and full-colony control remain open.
