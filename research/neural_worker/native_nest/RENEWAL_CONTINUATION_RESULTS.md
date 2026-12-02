# Native worker renewal continuation

## Interactive review

On Windows, double-click [`start_native_renewal_view.cmd`](../../../tools/start_native_renewal_view.cmd). The [local comparison](http://127.0.0.1:8767/) uses the checked-in recordings and does not start the Core. If the broad Neural Worker server is already running, use [its native viewer path](http://127.0.0.1:8766/native_nest/viewer/).

Both panels share the same simulation clock. The **First larval feeding** button opens the first east-nest transfer, fact 20258 at `05:20:07.593` relative to enrollment. The Rule arm gives 76 µg carbohydrate to larva 14 while the Native arm has yet to feed a larva. The Rule arm subsequently gives 50 µg to larva 13. The eight-hour Native arm eventually gives 76 µg to larva 14. The overall two-arm playback uses continuous Native versus same-interface Rule policies. The separate single-choice rewind changes just wake 7559. Its first simulated hour has zero versus two payments. [Independent paired evidence](renewal_continued_east.json)

The north recording covers four days. **First wick payment** and **First uptake** select two distinct physiological facts. The focal worker draws 25 µg from the wick first. Both arms repeat the measured own-recovery chain four times and pay no larvae in the captured interval. The north Native terminal state and trace match the previously published authority receipt. [North evidence](renewal_final_north.json)

The [hydration and care recording](http://127.0.0.1:8767/?case=cycle) shows the newly found complete native path in east seed 11. The viewer has three linked jumps for the first recovery's uptake, the larval meal, and the second recovery's uptake. Worker 10 reaches the first settled recovery about 3 days and 8.5 hours after eclosion, then gives larva 18 **65 µg protein** through fact 165158, 13 minutes 57.194 seconds after that settled review. Its next own recovery is about 25 hours later, and it completes a third before the six-day cutoff. The same-interface Rule likewise recovers three times but records no qualifying larval meal after its first recovery. Both terminal trace/state pairs and all displayed paid outcome witnesses agree with the independently evaluated receipt. [East seed 11 receipt](renewal_nursery_east_11_onset.json)

Click an individual to follow its recorded position. Switch to the complete map to see distant sources. An event selects both views at the same time. A confirmed movement with a native clock can be played separately at 1×. States of other individuals and their physiology are sampled every 15 simulated minutes in the first two recordings and every 30 minutes in the six-day recording. Terrain is sampled from the initial Core floor slice and is labelled as such. The vertical plot is a projection of recorded positions. Only an actual committed movement interval supports interpolation. Resource markers show recorded source locations and do not imply that the source can be reached.

Browser acceptance on the actual local recordings verified scenario switch, the feeding and hydration jumps, the synchronized clocks, close-up and whole-map framing, and the 1× movement control. The three recordings cover eight hours, four days and six days and use about 5.4 MB combined. Browser playback needs no build or ongoing simulation.

## Engineering changes and checks

- The opt-in arbitration now recognizes the native weighted care, forage and excavation choices as well as the earlier named local branches. A mouth-visible approach must also meet the actual care motor's body position and clearance checks. An explicitly selected alternative can start a native `FeedBrood` bout for its already contact-ready, payable larva. The timed action still revalidates reach, lock, recipient and material during execution. In-angle contacts outside ordinary perception are not assumed sufficient for movement.
- A paid brood witness can retain the parent choice ID when the real selected bout and completion share actor, larva, dose and payment action. Wick approaches now link each recorded native motor leg to the original selected Drink action only through exact action ownership. A new dedicated rewind captures the first actual joint Drink/BroodCare decision if present. Admission credits a paired outcome only if its payment belongs to the forced choice. It excludes coincidental later native actions and retains separate founding ancestry.
- The trial runner advances ordinary, Echo and Rule lanes at the same observation boundaries and emits a small verified common prefix while they run. In a forced five-second host timeout, the runner retained a verified prefix from 19,440,000,000 to 19,440,900,000 ms. The full end was 19,612,800,000 ms. The preserved prefix was marked censored and the training integrity check rejected it. The host controls replay time and does not change simulated time or mortality.
- The complete Windows incremental Release build passed 298/298 CTest cases. The view verifier matched both eight-hour east state/trace hashes and all three visible larval dose witnesses to the independent paired scorer. It also matched the historical north Native hashes and all four own-recovery witnesses.

## Additional independent environments

The `nursery-wick` scenario moves the same finite wick from the laying area to the nursery by using the existing native initialization path. The prior layout, seed and resource receipts are preserved. A same-identity frame comparison confirmed the wick position was the only altered initial value.

| Development case | Verified result |
| --- | --- |
| North seed 4, open, nursery wick, eclosion +13 to +17 days | Both arms had 23 wick draws, zero paired with the worker's own deficit, and no paid larval ration. The worker had 1,594 µg body water at the late cut. No live larvae were present at the start of the scored interval. [Receipt](renewal_nursery_north_4.json) |
| East seed 3, barrier, nursery wick, first 48 hours | Both arms paid two larval rations with three brood choices and no debit from the physically blocked surface pool. [Receipt](renewal_nursery_east_3_barrier.json) |
| East seed 11, open, nursery wick, first six days | Native completed the ordered recovery–feeding–recovery chain. Its three verified hydrations were singleton situations. Rule had one multi-answer Drink review but no paid larval ration after recovery. [Receipt](renewal_nursery_east_11_onset.json) |
| North seed 12, open, nursery wick, first six days | Focal worker died of dehydration in both arms. First observed thirst occurred with the wick unsensed and no route or occupied motor. Its distance from the wick was about 11 mm. No native or Rule recovery or paid larval provision was found. [Receipt](renewal_nursery_north_12_onset.json) |
| North seed 12, open, eclosion-area wick, first six days | Same seed, initial focal balances, first measured thirst time and position. Changing only the finite wick's placement made it detectable and reachable. Both arms transferred and absorbed 25 µg, raised worker 8's body water from 23 to 48 µg and survived the interval. The worker encountered a single legal Drink response and paid no larval rations. [Placement contrast](renewal_eclosion_wick_north_12.json) |

The [eclosion-only screen](renewal_nursery_eclosion_screen.json) records eight naturally born workers before any scored follow-up outcomes were inspected. The untouched seeds 11 and 12 were registered for a fixed six-day development window based on low initial held water and living larvae at eclosion. These are exploratory environments and never substitute for the historical 26-day qualification panel or for independent blind assessment. The original [north 26-day replay](renewal_continued_north_full.json) now reached the full endpoint in 525 seconds with exact Echo and valid ledgers. Native and Rule recovered four and nine times respectively. All paid larval rations took place before the first settled recovery, and both focal workers later died of dehydration. Training admission remains unfulfilled.

## Reproduce or inspect the view data

The bundled records can be audited without running the Core:

```powershell
python -B -m tools.verify_native_renewal_view --proof research/neural_worker/native_nest/renewal_continued_east.json --proof research/neural_worker/native_nest/renewal_nursery_east_11_onset.json
```

To regenerate them from source, use `tools.export_native_renewal_view` with the current native `--core` and `--worker` executable paths and `--case east`, `--case north` or `--case cycle`. The north capture prepares the native eclosion +13-day compact, then advances four days in each of the two policy arms. The cycle capture verifies its state and trace hashes against its six-day authority receipt before publishing. They use temporary files below `out/` and retain world, worker, seed, input compact, and executable hashes. Exact result attribution belongs to the separately auditable [protocol](RENEWAL_PROTOCOL.md).
