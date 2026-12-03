# Native worker nutrition relay results

**Decision: `TRAINING_NO_GO`.** Eight independent founded worlds completed the registered observation window. None produced an observed path with both own hydration recovery and a qualifying larval payment. The frozen admission rule requires two qualified worlds, one complete hydration–feeding–hydration chain, and four linked decisions. The single-choice rewinds below demonstrate real effects on water or food flow. The high-level MLP fit remains gated by the joint evidence requirement.

The study uses Physics 157 from `14535049a9cfef069a7d469ad505a212af77029c` and the [protocol frozen before observation](NUTRITION_RELAY_PROTOCOL.md) at `6e069f22f0032a23a9fa49cc89c9cbdac5546237`. Only the experimental application, tools, and read-only replay are extended. Core source, resource amounts, old receipts, and the previous steering verdict are unchanged.

## Where the collected food went

Both original 480-second Native records matched their prepared-cut SHA-256 and reference state and trace. The 24-hour continuation starts immediately after the original, equal finite food placements. The focal worker starts with an empty crop and the program makes no further placements. The replay preserves the distinction between source debit, own crop ingestion, depot credit, and payment to another ant.

| Seed and continuation | Focal collection (µg) | Depot credit (µg) | Given to queen (µg) | Given to adult worker (µg) | Given to larvae (µg) | Peak live larvae |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 63 Native | 1280 | 0 | 121 | 2 | 0 | 0 |
| 63 same-interface Rule | 1280 | 0 | 121 | 2 | 0 | 0 |
| 69 Native | 2225 | 300 | 511 | 0 | 262 | 2 |
| 69 same-interface Rule | 3318 | 1569 | 289 | 27 | 262 | 2 |

- **Seed 63.** Focal worker `#6` takes 612 µg from source 24 in committed fact `#18354`, 33.124 s after release. It contains 600 µg of carbohydrate and 12 µg of water. Seven own-crop receipts account for the load by 4 min 3.131 s. The first payment to queen `#2` is 12 µg of carbohydrate in `#20910` at 5 h 28 min 19.538 s. Worker `#8` receives two 1 µg payments. An initial census plus the full ordered birth, stage-change, and death facts establish that this window contained no live larvae. The crop can combine food sources during the follow-up. The later recipient payments are verified at the worker level and cannot be assigned to a particular part of the first 612 µg. [Crop and queen replay](http://127.0.0.1:8767/?case=relay63&arm=native&event=20910)
- **Seed 69.** Focal worker `#8` feeds larvae `#14` and `#15` in both continuations. The first Native meal is 22 µg of carbohydrate at 50 min 33.760 s (`#13454`). The first Rule meal is 76 µg at 37 min 1.590 s (`#13405`). The larval total is the same across arms even though each arm collects, deposits, and shares different amounts. No individual future task is inferred from the deposition totals. [Larval meal replay](http://127.0.0.1:8767/?case=relay69&arm=native&event=13454)

## What one changed choice caused

Each pair begins at the same compact save and scheduler request. The app selects two actually offered intents, one per branch, and echoes Native for subsequent requests. The source configuration, initial resource budgets, and Core motion and physiology rules match within the pair. Clocks here measure from the decision request. The viewer clock measures from the start of the saved recording and can include the interval before that request.

| Registered case and wake | Observed contrast | Admission interpretation |
| --- | --- | --- |
| 87, `#18688` | Drink takes 25 µg at +0.400 s (`#56890`). Exchange takes the same amount at +929.888 s (`#56939`) on a later decision. Both absorb 25 µg and finish the verified recovery interval at 48 µg of body water from 23 µg. | The linked Drink effect changes the timing of hydration. This pair contains no paid larval meal. |
| 85, `#5659` | Exchange shares 42 µg of carbohydrate with the queen at +2.273 s (`#13277`). BroodCare takes the approach route and gives 76 µg to larva `#14` at +2.500 s (`#13295`) and 51 µg to larva `#13` later (`#13499`). The hourly larval totals are 0 and 127 µg. | The first-choice intervention affects the hour's recipient payments. The Core later selects the feeding bout on its own CareWake, and its strict owner field does not point to `#5659`. The saved choice has no own-water deficit. |
| 83, `#19690` | Drink and Eat both take the same 2 µg at +0.211 s. Fact IDs, state, and trace are identical. | Two legal labels can execute the same physical response. Count the request as an offer and exclude it as an alternative outcome. |
| 83, `#19844` | Drink takes 3 µg at +0.414 s. Eat precedes the same water dose at +962.514 s. States and traces diverge. | A distinct timing effect in the same founder, without a paired larval outcome. |

The published [water replay](http://127.0.0.1:8767/?case=relay-choice&arm=native&event=56890) and [brood replay](http://127.0.0.1:8767/?case=relay-brood&arm=rule&event=13295) are explanatory selections from the full registered panel. **First recorded choice** shows each response, legal options, observed own-water deficit, and number of locally payable larvae. **Watch the worker walk** animates only movements with a Core-recorded interval and endpoints. The display can jump between exact transaction times. The exported care and choice display has explicit caps and omission counters. Every published example has complete material and lifecycle facts and recorded focal movements for its window.

## Independent development panel

The listed worker is the first naturally eclosed worker in each founder. Each open world is followed for six simulated days after enrollment. Cells in the outcome columns list own recoveries and the number of real positive larval payments. Payment counts include doses that fall short of the existing qualification requirements. The last column counts Native options in the order own Drink, payable BroodCare, and joint.

| Seed and layout | Native recovery / payment | Same-interface Rule recovery / payment | Native offers Drink / BroodCare / joint |
| --- | ---: | ---: | ---: |
| 81 east | 0 / 9 | 0 / 8 | 0 / 13 / 0 |
| 82 north | 1 / 0 | 1 / 0 | 0 / 0 / 0 |
| 83 east | 8 / 0 | 8 / 0 | 5 / 0 / 0 |
| 84 north | 0 / 0 | 0 / 0 | 0 / 0 / 0 |
| 85 east | 0 / 8 | 0 / 5 | 0 / 16 / 0 |
| 86 north | 0 / 3 | 0 / 3 | 0 / 2 / 0 |
| 87 east | 7 / 0 | 7 / 0 | 1 / 0 / 0 |
| 88 north | 0 / 0 | 0 / 0 | 0 / 0 / 0 |

Six own-Drink offers and 31 payable BroodCare offers led to nine eligible captured cuts in the open worlds under the first-two-per-category rule. Four additional cuts are retained from the controls. Both barrier cases completed their 48-hour windows without debiting blocked surface stocks. The archived social-wick control had ten draws per arm and zero own-deficit recoveries. Known east seed 11 again produced three Native recoveries and five larval payments, including the ordered positive control. Its already known ancestry is excluded from fresh enrollment. Neither continuation has both a recovery and any observed larval payment on the same path in a fresh open world. The recomputed gate therefore has **0/8 qualified worlds, zero qualifying full chains, and zero distinct linked decisions in qualifying worlds**.

The result establishes two separable interventions under the existing motor and local sensing. It leaves insufficient support for learning when one naturally founded worker should switch between supplying larvae and recovering its own hydration. The staged single-choice controls remain useful for testing that future decisions have genuinely different physical outcomes. This panel measures simulated behavior over two layouts and these six-day windows. It supplies no independent animal measurements, recruitment, full-colony policy qualification, or biological validation.

## Verification and playback

- The [crop receipt](nutrition_relay/crop_followup.json) holds release identities, exact eight-minute references, and audited flow totals. The complete numerical [development receipt](nutrition_relay/development.json) holds reservations, the terminal matrix, all sampled branch outcomes, hashes, and the gate. The [water](nutrition_relay/showcase.json) and [brood](nutrition_relay/brood_showcase.json) replay receipts identify the exact saved requests and packed replay SHA-256.
- The verifier checks that the historical trace digest is intact, the gate recomputes, event IDs are ordered, and both showcased pairs match the exact legal options and native state and trace results. The live smoke test regenerates seed 63's cutoff and verifies that adding the observer preserves state and trace. C++ validates conserved inventories in the native runs. The flow audit also recomputes captured cargo balances and counts only the water component of mixed absorption facts.
- A Windows Release build and all 299 CTest cases passed. Native steering, shared steering, and nutrition-relay evidence verifiers passed with fresh witnesses. Browser verification opened seed 63's queen payment, jumped to the seed 85 saved choice and actual larval payment, and played the three recorded movement segments before seed 87's intake. Browser playback requires the local file server only.

From the repository root, start the replay with [`tools/start_native_renewal_view.cmd`](../../../tools/start_native_renewal_view.cmd) and select a case from **Recording**. Use the following commands after building `antworld_m0_live` and `antworld_native_worker` in the same CMake output directory. These commands use a Windows Ninja Release build at `build/m0-live`. Each output path must be new and under `out/`.

```powershell
$core = 'build/m0-live/antworld_m0_live.exe'
python -B -m tools.verify_native_worker_relay --core $core
python -B -m tools.run_native_worker_relay trace --core $core --output out/relay-crop-check
python -B -m tools.run_native_worker_relay panel --core $core --output out/relay-panel-check
$panel = 'out/relay-panel-check/development.json'
python -B -m tools.run_native_worker_relay branch --core $core --development $panel --show choice --output out/relay-water-check
python -B -m tools.run_native_worker_relay branch --core $core --development $panel --show brood --output out/relay-brood-check
```

The branch recorder can also use the tracked development receipt in place of a freshly regenerated panel. Trace and branch export retain compact receipts and compressed presentation data. Working snapshots are temporary. The study did not make a controlled performance measurement.
