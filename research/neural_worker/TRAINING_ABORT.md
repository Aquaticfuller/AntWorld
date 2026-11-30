# Pre-assessment timing correction

The initial training attempts on `c1f0a305768adf4d433541b5a70765ca3e4a652c` stopped after 14, 37 and 26 completed updates, respectively. Each raised the invariant error “delivery lacks a matching collected and transported load.” The partial update logs are retained under `evidence/aborted`. No checkpoint was selected, no pilot weight file was produced and no holdout was queried.

The host probes one timestamp in a rollback-capable transaction. At a rare collision, a real delivery in the Resolution phase and the next idle review in Reschedule shared that timestamp. The newly idle review requested a policy action before the delivery transaction could commit. The witness then observed the previous payment in the step for the new intent. Suppressing the witness or allowing unpaid repeat departures would obscure this interface problem.

The delivery now commits with its paid native facts. If the pilot's already-queued review is on that same tick, the native scheduler places it 1 ms later. A forced coincidence now tests the paid boundary and the exact next review. There are no changes to the frozen fixtures, reward, budgets, thresholds, estimator, or RNG initialization. All three initializations restart from zero after this isolated timing correction. Physics 157 has no pilot dispatch or change to its review schedule.
