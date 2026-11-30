# Training and paired assessment freeze

This protocol is frozen before any learned model is fit. The initial NWP-0 gate passed. A pre-fit run of the 288 training worlds under the fixed Rule processed 34,673 choices in 0.606 s on the Windows Release build. Development and blind outcomes were not used to choose the budget.

## Fixed inputs

The committed `cases.csv` contains every geometry, start, source, quantity, software seed, and geometry/stock feasibility result. Units are explicit. The independent cell reachability check assumes the stationary assay, native centered contact, four-neighbor movement and the same allowed surface for unloaded and loaded bodies. This does not establish feasibility for a vertical route or under traffic. A trip bound of three or more defines eligibility at reset. All fixture variants and exact scheduler/sensor parameters reside in `worker_pilot_assay.cpp`.

## Training

* Masked PPO actor-critic in one 26-input, 32-tanh-unit MLP with eight intent logits and one critic output, 1,161 double-precision parameters. Parameters start from bounded independent uniform draws and a zero bias. The policies train by gradient updates from sampled Core transitions without imitation labels or a scripted trip skill.
* 160 updates of 24 episodes per initialization. Sample with replacement from the 96 Open cases during the first 24 updates and from all 288 training cases thereafter. All three budgets run in full. Return estimates use a per-choice discount of 0.99 and GAE lambda 0.95 with zero terminal bootstrap at the finite episode horizon.
* Base reward per step is collected µg / 160 plus four times delivered µg / 160, minus 0.012 per decision and 0.008 per simulated second since that decision. Death costs 1 and a native rejected action costs 0.25. Collection is paid only once per loaded leg because a second pickup while loaded is unavailable. The local approach shaping is 0.99 × successor potential − current potential. Potential is 0 when loaded and elsewhere is 0.25 × the strongest visible food cue, with source contact scoring 1.5. Terminal potential is zero.
* Three shuffled epochs per update, batch size 128, advantage normalization, PPO clip 0.2, entropy weight 0.008, half-weight critic squared-error term, Adam rate 0.00075, betas 0.9 and 0.999, epsilon 1e-8 and mean-gradient norm clipped at one. Independent SplitMix64 streams drive weight initialization, policy sampling, training-fixture selection and shuffling.
* Seeds 402101, 702203 and 902309 map to initializations 1, 2 and 3. Initialization 1 is the primary result. Weights after the last update are frozen without early stopping, checkpoint selection or blind access. Readout uses fixed temperature 0.8 and a deterministic host sampling stream; weights stay fixed. The same-interface Rule and Random arms use the same per-world policy stream initialization. The external policy streams do not advance the Core RNG.

## Analysis and stopping

Evaluate Rule, Random and all three frozen MLPs on every development, blind and control case. The development observations are disclosed separately. Compare Rule and primary MLP with each of the remembered-route or food-cue inputs suppressed on every blind case; leave physical executability and the return-trace edge fixed. This is a test of reliance on the two inputs, without refitting. Include both MLP and Rule for each ablation.

Use 20,000 within-family paired bootstrap resamples with Python seed 516157 to compute percentile 95% intervals for rate differences and the median shared-pair relative first-delivery time improvement, (Rule time − MLP time) / Rule time. Fraction estimands count all eligible cases. Negative-control success is zero mass for blocked, depleted and energy controls and no third delivery for short stock. Preserve all rows, including losses and underperformance. Report separate inference for each family and across both, with group membership held fixed in stratified inference. The qualification criteria are in `PILOT_PROTOCOL.md`.

For reproducible demonstrations archive the Gate Rule, blind case zero in Rule and primary MLP, and blocked control case zero in primary MLP. If the primary MLP completes a blind third delivery, also archive the lowest-index such case when it differs from zero. This separately selected replay illustrates capability. It never changes denominators or the qualification decision. Full multi-worker and biological validation remain outside this scope.
