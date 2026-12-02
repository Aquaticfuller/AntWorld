# Developmental wick placement comparison

The [eclosion screen](renewal_nursery_eclosion_screen.json) followed the first committed eclosion in eight queen-only worlds. East seed 11 and north seed 12 had the lowest held water among the screened worlds and both still had live larvae. The first workers held 87 and 134 µg of water. At both eclosion boundaries the workers were at `(0.001875, -0.0045, -0.00525)` m. The designated nursery wick at `(-0.005, -0.004, 0)` m was about 8.7 mm away from those observed positions. Those cuts do not establish later access or feeding ability.

The `eclosion-wick` fixture places the existing 1,500,000 µg wick at `(0.001, -0.004, -0.005)` m at world initialization. The matched `laying-wick` and `nursery-wick` starting positions remain available for each of the two seeds. Each trial begins with one founder, native Physics 157 rates and the same finite food and surface water stocks. All water debit, movement, absorption and nutrient transfer rules remain those of the supplied build. The positions are `ENGINEERING_FIXTURE` inputs. The placement used only first-eclosion balances and coordinates, before observing the treatment's response.

## Evaluation window and outcomes

The frozen `onset` window runs from the first natural worker eclosion to six simulated days later. East 11 and North 12 are the predeclared ancestries. The initial treatment order was East 11 first. The North 12 nursery control then showed a directly measured unsensed-wick failure. North 12 was brought forward for the `eclosion-wick` treatment before any treatment outcome was observed. The runner uses a finite 600-second wall budget per trial and keeps any budget exit separate from a completed interval.

- Confirm the initial source position, native lineage, digest match, exact Native/Echo continuation and valid balances.
- Record all positive source debits. Own water recovery requires pre-payment own deficit, a qualified debit and a later cleared deficit with measured water absorption. Social or incidental water remains a separate outcome.
- Joint development success requires two nonoverlapping own recoveries plus a positive larval nutrient transfer after the first measured recovery. Record contact and action ownership for any candidate decision. A world that finishes without the joint endpoint still supplies a completed negative or partial result.
- The early pressure screen and this developmental comparison are excluded from holdout. The existing [formal training admission](RENEWAL_PROTOCOL.md) uses its own fixed panel and linked-choice requirements.

```powershell
$core = 'build/m0-live/antworld_m0_live.exe'
$worker = 'build/m0-live/antworld_native_worker.exe'
python -B -m tools.run_native_worker_nursery --core $core --worker $worker --case north-eclosion-wick --window onset
```

## Results for the earlier nursery placement

| Case | Native result | Same-interface Rule result |
| --- | --- | --- |
| [East 11, first six days](renewal_nursery_east_11_onset.json) | Three own recoveries, five larval payments. One 65 µg protein payment to larva 18 followed the first recovery and preceded the second. | Three own recoveries, four larval payments before recovery and no qualifying later payment. |
| [North 12, first six days](renewal_nursery_north_12_onset.json) | Zero recoveries and larval payments. At first measured thirst the worker did not sense the nursery wick. It died of dehydration. | Same result. |
| [North 4, days 13–17 after eclosion](renewal_nursery_north_4.json) | Twenty-three social wick draws, zero draws during a positive own deficit and zero larval payments. | Same result. |
| [East 3, blocked surface water, first 48 hours](renewal_nursery_east_3_barrier.json) | Two larval payments and zero debits from the blocked surface pool. | Same result. |

The East 11 and North 12 runs used the same executable digests. Both passed exact Native/Echo comparison and ledger verification. The six-day East result establishes a complete physical sequence in one founding ancestry. The four qualified action-linked decisions and the independent-world admission criteria remain separate checks. The `eclosion-wick` option was verified at initialization in both layouts.

## North 12 source relocation

The [North 12 treatment](renewal_eclosion_wick_north_12.json) completed the same six-day horizon. Repeating the original nursery configuration with the treatment's Core app returned the original initial frame and eclosion cut byte for byte. In the treatment and the earlier nursery control, the first worker was #8 with an initial 134 µg body water. Its first sampled thirst came at `4772114329` ms at `(0.0045625, -0.0045, -0.0053125)` m in both cases. The nursery source was unsensed and the worker died of dehydration. With the eclosion-area source, the worker sensed the wick and had a legal approach. Native and Rule both debited 25 µg from source 3 at `4772450508` ms (fact 213241), registered uptake (fact 214575) and restored measured body water from 23 to 48 µg. The worker survived the observed interval. Both policies recorded one own recovery, zero paid larval outcomes and zero multi-option decisions. Exact Native/Echo comparison and ledger verification passed. The raw receipts identify the executable digests for the earlier control and the newer treatment.
