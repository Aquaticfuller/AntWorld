# Repeated hydration and return to care

## Scope and controls

This is a single-worker engineering assay based on `0115aa311f1848536e6adce35bfb6b0191dc3425`. It uses the same native rule, bodies, resource amounts, water loss, absorption, action durations, transfer limits, and original layout families as the coupled task assay. The observation window is 56,000 ms with a 256-decision limit. The original 24-second assay, weights, and histories keep their original meaning. No production controller or Core contract changes.

All arms use an identical 49-feature input, eight legal actions, and motor. A new optional local route cue is learned by the motor from successfully traversed edges and the last cell of an actual water pickup. A return action follows one remembered edge, checked against current local exits. Neither the controller nor the motor receives undiscovered locations or permission to cross unknown edges. It can still explore without the cue. Touch and collection keep their existing checks. The network learns whether to ask for water. Any benefit from the supplied route cannot be credited to learned spatial navigation.

Train on seeds 64000–64127, develop on 65000–65063 and assess on 66000–66127, with different layouts across splits as in the original task assay. All seeds occur under mixed, closed water, absent brood, and hydrated conditions. Baseline and candidate use identical scenario draws, random initialization, and per-episode random streams. No rule executes training decisions or supplies labels. The held-out assessment compares the old reward, new reward, and unchanged Local Rule under each seed and condition.

## Frozen outcomes

The mixed primary endpoint requires all of the following for the same focal worker:

1. First recovery follows at least 25 µg of actual water absorption and reaches at least 72 µg body water.
2. A later decision, after a committed social transfer and out of contact with water, finds at most 80 µg combined body, crop, and carried water, with at most 8 µg in crop and cargo combined. This marks renewed demand in this fixture.
3. Subsequent committed facts show another positive water pickup and ingestion. At least 20 µg beyond the maximum residual water at the demand cut is then absorbed, and body water again reaches 72 µg.
4. After the second recovery cut, the queen receives at least 12 µg carbohydrate and the larva receives at least 8 µg protein from the focal worker. The worker remains alive through 56 seconds and meets the original total intake and transfer thresholds (30 µg own carbohydrate ingestion, 18 µg queen carbohydrate, and 12 µg larval protein).

These are engineering thresholds. Record first recovery, renewed demand, reachable water choices, first subsequent choice and pickup, repeat recovery, post-recovery recipient doses, outcome time, and all failures. A decision-limit cutoff fails the full-chain endpoint and is reported separately from death. A safe episode without an observed renewed-demand sequence is also reported separately.

The scale-up gate is at least 90% end-to-end success in the 128 mixed blind cases and each of their two predeclared layout groups. Report observed rates and 95% Wilson intervals with seed as the software unit. This gate also requires zero paid access to the sealed source or transfer to absent brood. Closed and absent controls do not enter the mixed denominator. Compare against Rule and old reward with seed-paired differences, and retain both favorable and unfavorable trials. Only the selected final weights are used for the gate. This is a screen before a more realistic duration and setting, rather than a species validation.

## Return-choice intervention

Each final arm also runs a paired mixed trial in which the host withholds its remembered-route action after the first decision with renewed demand, no direct water cue, and a legal remembered first step. Before that cut the interventions are identical. Record the matching native prefix hash, time and first decision. The withheld arm keeps free exploration, actual local sensing and collection. If the trigger never occurs, report it as unprobed. Measure the number of eligible cases that select a legal water proposal at the probe, then separately compare committed pickup and recovery with the route present and withheld. A missed pickup alone does not identify a motivation failure.

## Training budget and freeze

The baseline reward is the original capped acquisition, ingestion and transfer objective with its unchanged coefficients and terminal conditions evaluated at the extended horizon. The new objective measures time at low body water and energy, restoration by native absorption, paid feeding before and after a second recovery, and survival. Decision intervals supply trapezoidal deficit estimates from the two read-only state cuts. Reward parameters and optimizer settings are part of the versioned training source.

Use the same 20-unit recurrent architecture and native actor-critic updater for both arms. Fit for a fixed 6,000 updates of 32 episodes, with eight per condition, and log every update. Retain checkpoints at zero and every 500 updates. Evaluate these on the separate development split. Select for each arm the checkpoint at or after update 3,000 with the highest worst-layout full-chain completion rate, then pooled success count, then survivor count, then lowest update number. The initial and intermediate replays use update zero and the saved checkpoint at or immediately below half the selected update. Preserve the final scheduled update even if an earlier checkpoint is selected. Record training and selected weight hashes before opening any held-out result. If development reveals a bottleneck and a follow-up is warranted, freeze its change and budget in an appended development record before training and keep this attempt. No reward or architecture changes based on held-out outcomes may be scored on this same blind split.

Keep the complete blind CSV, all update summaries, checkpoint identities, replay witnesses for the first mixed blind seed, one blocked control, and the first probed mixed seed. Save additional first failures when needed to explain a result. Work in one bounded workspace directory and save short native witnesses rather than every training event.
