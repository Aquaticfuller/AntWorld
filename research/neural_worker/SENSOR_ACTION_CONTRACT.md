# Worker Pilot v1 sensor and action contract

Status: experimental, NWP-0–2. Reviewed starting point: `ef2b20580f2b14dffebc462adc995b22deb77244`.

The unit under test is one pre-seeded adult worker on a finite physical surface with a familiar starting depot, static barriers and at most one finite liquid source. This engineering assay isolates paid carrying and depositing. The native liquid mixture is cargo in this assay. Physics 157 founding workers can instead use crop intake and oral exchange. The pilot does not model that transport mode, excavated connectors, wall climbing, or a growing colony.

## Authority and entry points

* `WorldRuntime::resolve_autonomy_wakes` offers an idle, pilot-enrolled worker a review. A valid Depart chooses the existing Forage program through `change_behavior` and native scheduling. Wait keeps the worker paused and the existing autonomy schedule in force. A review during a trip cannot start or interrupt the trip.
* `WorldRuntime::resolve_wakes` offers egocentric step, collect, deliver and wait intents using its bounded `sense` result. Intent mapping precedes the ordinary action scheduler and `resolve_actions`. A positive native delivery is followed by the ordinary transition to Paused for the pilot worker. The next outing requires a new Depart at a real autonomy wake. A review on the exact delivery tick is queued one millisecond later so the transaction commits before the next choice is offered.
* Policy decisions and their legal masks are host records. Native facts have native validation, identities and ordering. No policy can edit the ledger, position, life stage, clock, queue, or world RNG. Wait during a trip schedules the ordinary finite Rest action. Every scheduled movement uses native distance, speed, work, contact and collision validation. Spatial resolution for these fixtures has no 3D body enclosure or worker-to-worker traffic.
* The host scopes active pilot dispatch to a `WorkerPilot` advance. It obtains a decision boundary by rolling back the current timestamp, then applies one admitted response to exactly the same observation, source and position. The C++ policy receives only `WorkerPilotObservation`. An out-of-range or masked intent fails before entering the native transaction. A boundary in a copied continuation envelope is reconstructed from native queued work.
* The pilot envelope is an in-process v1 snapshot for the isolated headless assay. Rule PRNG and training threads belong to the host. Replaying a session needs the same externally supplied actions or fixed policy and policy RNG state. No checkpoint, SQLite, Core physics or canonical fact format changes. Pilot continuation is separate from ordinary world loading.

## Observation layout

The 26 input scalars are ordered as review, depot contact, source contact, own cargo fraction, projected own body energy fraction, own hydration fraction, and five scalars in each of forward, right, back, left order. A direction's five scalars are: admitted edge, reciprocal locally observed food distance (zero if no cue), current return-trace predecessor, previous successful food-path successor, and visited on the current trace. All scalars are in [0,1]. At task review there are no directional cues. Native contact and reachable perception, rather than a Euclidean vector to an unseen source, determine observations.

The return predecessor and a recent route edge are **personal experience** formed from actual committed moves. One edge can be read only when the current cell is on that trace and the neighbor is presently sensed. The learned-route ablation suppresses the previous-success edge, retaining the current trace for both policies. Route coordinates and source IDs remain in the Core. The observation has no absolute axes or coordinates, scene ID or group, seed, global map, off-camera food or stock amounts. A pose, schedule ID, or fact ID is host evidence only. Social and trail signals are absent from this single-worker assay.

The separate eight-bit action mask is ordered Wait, Depart, Forward, Right, Back, Left, Collect, Deliver. It enforces phase and immediate physical admissibility, local contact with positive stock, unloaded pickup and loaded depot release. Locally clear new steps are omitted at the native bounded trace capacity. Backtracking within the trace remains possible. No action requires following the return cue or picking up food. Blocked, Capacity, and other eventual native outcomes remain authoritative if a submitted action cannot finish.

## Evidence levels

Every simulation parameter in this assay is `ENGINEERING_FIXTURE`. Native motion, transfer and physiology are engineering facts. The experiment does not estimate *Lasius niger* survival, prove improved biological realism, or qualify a default controller.
