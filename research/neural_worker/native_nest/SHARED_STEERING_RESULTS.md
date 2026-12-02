# Shared short-step steering results

**NO_GO for higher-level learned worker integration.** The shared scorer is exactly reflection-equivariant and the trained candidate collected from 19 of 20 eligible lateral sources. The fixed same-interface Rule collected from all 20. The prospective conditions for independent enrollment and reliable depot delivery failed. The evidence supports a narrow improvement over the previous separate-output experiments.

## Prespecified panel

The [protocol](SHARED_STEERING_PROTOCOL.md) was committed at `902718bd`. The seed roster, checkpoint selection and success definitions preceded the held-out runs. The [training receipt](steering_evidence/shared/training.json) and weights were committed at `f65483fcff70c7c4c55c736261cdcc62e94894e9`. Eight development ancestries and 16 separate assessment ancestries had no overlap. East and north are the layout families from the previous project. This is a held-out-seed comparison within those families.

| Endpoint | Eligible | Native | Fixed Rule | Initial MLP | Trained shared MLP | Frozen endpoint |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Left bearing and pickup from the introduced stock | 10 | 10 | 10 | 0 | 9 | PASS |
| Right bearing and pickup from the introduced stock | 10 | 10 | 10 | 0 | 10 | PASS |
| Opposing local cues, pickup and later depot credit | 10 | 3 | 3 | 0 | 3 | FAIL |
| No new nearby cue, pickup and depot credit | 10 | 0 | 2 | 0 | 1 | FAIL |

Ten of 16 naturally founded worlds produced eligible short-step cuts, five in each layout. Seeds 61, 62, 65, 66, 67 and 76 eclosed but did not present a qualifying cut in the following eight hours. The registration table retains all 64 assignments. Forty completed conditions furnished 160 controller continuations. All assessed windows ran to the registered limit. In the completed arms the focal worker survived, source and organism ledgers checked out, selected edges were legal, passive Native reproduced the uninstrumented continuation, and all fixed policies reproduced exactly across midpoint compact restore. The small panels give Wilson 95% intervals of [0.596, 0.982] for the left bearing and [0.723, 1.000] for the right. Replaying several conditions from one ancestry does not create extra independent worlds. The observed lateral rates do not establish a 90% general success probability.

The network started from random weights. Four development worlds yielded 12 usable condition cuts and 48 paid-or-unpaid first-edge branches. Three worlds had no native cut. Seed 56 produced a cut which had no physically clear opposite lateral release site. Its three unavailable development assignments are retained. The 71 derived pair comparisons reduced mean weighted logistic loss from 0.6691 at initialization to 0.0921 at update 128 and 0.0233 at update 256. No training branch earned the 120-second depot term. The training results therefore primarily describe early pickup preference. Assessment followed the separately frozen 480-second window.

## What changed in the worker's choice

The single shared scorer receives an unsigned turn magnitude and actual local per-direction inputs. The test swaps right and left feature rows and legality for all 16 masks, including the empty mask, and checks exact score permutation, unique choices and ties. No ordinal or left/right parameter is supplied to the MLP. A tied maximum leaves the current native direction in effect. Core still sets movement timing, applies energy and resource debits, and commits events.

In seed 71's near-source arm, the worker sensed the introduced source to its left with a food input of 1.0 and an existing source to its right with a food input of 0.5. Other input values for those two edges matched. The learned scores were 3.229 and 3.260, respectively. The trained worker turned right and took 1,000 micrograms from the existing source into its crop. Rule turned left and transferred 612 micrograms from the introduced source into its crop. Both had zero depot credit. The missed target is a learned preference for the weaker cue at those inputs. This is evidence of a nonmonotonic fitted signal response, with exact left-right symmetry intact. The 0.5 and 1.0 inputs represent bounded sensing distance, without source stock quantity or food composition.

In all 10 competition starts, the new opposite cues produced equal feature rows at the two best lateral steps. The trained model tied in all 10 and kept Native's choice. At seed 69 the fixed Rule's older tie order chose right and the shared scorer left the original left choice in place. Both collected 912 micrograms, with 612 entering the worker's crop and 300 credited to the nest depot. Different chosen directions in this witness demonstrate the distinct tie behavior. This competition assay supplies no evidence that the trained scorer discriminates between different competing options. A competing-cue test with independently different measured strengths would be needed to test that ability. There was no physical intervention on a learned route and no causal test of pheromone trail use.

## Depot diagnostic

The [post-assessment rewind](steering_evidence/shared/diagnosis.json) regenerated the exact cut SHA-256 for all seven competition misses shared by Native, fixed Rule and the trained MLP. It also rewound the first successful competition cut and the lateral miss above. It exercised all four legal first edges at each cut, with Native continuing thereafter. All 28 alternative first edges in the seven shared misses produced zero depot credit. A positive collected ration was credited entirely to the worker's crop, including the 1,000-microgram existing-food branch in seed 68. In the three successful paired competition worlds, 612 micrograms of liquid entered the crop and a separate 300-microgram protein remainder reached the depot. In seed 69 all four diagnostic first edges eventually produced depot credit, although only the two original lateral choices met the registered competition success definition.

The [collection transaction](../../../cpp/src/world_runtime.cpp) restricts a private sampling trip to liquid the worker can take up and leaves dry ingredients in the source. The [eligibility predicate](../../../cpp/src/spatial_navigation.hpp) uses the actual exit-side connector and worker history. The [crop transaction](../../../cpp/src/physiology.cpp) debits carried food and credits the crop. These paths explain why a worker can navigate home after a paid meal with no carried remainder for a depot transaction. The endpoint measures depot credit. Later mouth-to-mouth nutrition transfers from the crop were outside this short-step receipt. No conclusion about absence of subsequent social feeding follows.

Lower-level metrics are in the [assessment receipt](steering_evidence/shared/assessment.json). For the trained network the median first-response movement duration was about 2.08 seconds and the median first pickup was 33.10 seconds after release in competition. Its three depot credits appeared around 287.4–288.4 seconds after release. Rule and the trained model each travelled 573.68 mm and logged 24 immediate position reversals across the ten competition windows. The trained worker's aggregate recorded dissipation was 7,422,452 nJ versus 7,422,450 nJ for Rule. Diagnostic distances include the shared commitment from its initial cut. Full per-arm positions, latencies, material components and motion witnesses are in the compressed replay. Timing refers to simulation time. No host real-time performance limit was evaluated.

The short-step scorer cannot determine whether this native trip permits dry cargo, override self-intake or create a brood transfer. Those are separate authorities. The next discriminating substrate evidence would be a native source debit followed by an independently verified cargo remainder or a linked crop-to-recipient payment, from naturally eclosed workers in both layouts. This gate supplies no basis to enable the learned controller for Drink, Forage intent selection, BroodCare, or recruitment. The independent [native renewal eligibility](RENEWAL_PROTOCOL.md) also remains applicable.

## Watch and reproduce

Open the existing Windows launcher [`start_native_renewal_view.cmd`](../../../tools/start_native_renewal_view.cmd). The C++ model is not started for recorded playback.

- [Seed 69, a verified depot credit](http://127.0.0.1:8767/steering.html?study=shared&seed=69&condition=competition). Start with **First decision** and then **Decision step completed**. Each side displays its four observed inputs and scores. **Depot credit** shows the same 300-microgram payment for both policies.
- [Seed 63, picked up and consumed](http://127.0.0.1:8767/steering.html?study=shared&seed=63&condition=competition). **Window ended** shows 612 micrograms in crop credits and 0 micrograms in depot credits.
- [Seed 71, a remaining steering miss](http://127.0.0.1:8767/steering.html?study=shared&seed=71&condition=paired-cue). **First decision** shows why the trained network preferred right with the weaker food input. Use **Play** or **Watch the first 12 s** for committed motion.

With the existing Windows Release build, reproduce using new output directories:

```powershell
python -B -m tools.verify_native_shared_steering --core build/m0-live/antworld_m0_live.exe
python -B -m tools.run_native_shared_steering train --core build/m0-live/antworld_m0_live.exe --output out/shared-training-repeat
python -B -m tools.run_native_shared_steering assess --core build/m0-live/antworld_m0_live.exe --weights research/neural_worker/native_nest/steering_evidence/shared --output out/shared-blind-repeat
python -B -m tools.run_native_shared_steering diagnose --core build/m0-live/antworld_m0_live.exe --panel out/shared-blind-repeat --output out/shared-probes-repeat
```

The Release build passed 299/299 CTests. The structural check and the three representative placement replays passed with a Debug Clang AddressSanitizer and UndefinedBehaviorSanitizer worker executable. Historical native steering receipts and a fresh prior witness verified. The browser was exercised with both languages, real-clock playback, decision steps, a positive depot payment and a real no-payment example. The trial verifier recomputes score and endpoints from the compact evidence and runs a live native short-step witness on both Release CI runners.

[Baseline Core CI #282](https://github.com/Aquaticfuller/AntWorld/actions/runs/46987150335) retained its Windows Debug and Release failures. Both compiled with MSVC and rejected the old renewal reader's `string_view` iterators at the `std::from_chars` pointer boundary. This branch passes the same byte range as pointers and preserves the format and numerical parse. The historical and new local witness checks passed after rebuilding. The assessment records the exact binaries that generated its original data.

The results are limited to this experimental host harness. No production policy, physiology, pheromone dynamics or checkpoint version was changed.
