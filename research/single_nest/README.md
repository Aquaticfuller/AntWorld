# Sealed Single-Nest Preview

## Open the protected founding nest

For a fresh Windows checkout, the build requires Python 3.13 or later,
CMake 3.24 or later and a C++20 compiler. The build script also recognizes
the workspace's portable Clang, CMake and Ninja tools when present.

From Windows PowerShell at the repository root:

~~~powershell
git fetch origin codex/single-nest-exit-and-oral-access
git switch codex/single-nest-exit-and-oral-access
git pull --ff-only
py -3 -B -m tools.build_m0_live --jobs 4
.\tools\start_m0.cmd
~~~

With the standalone Python installer and no `py` launcher, use
`& "$env:LOCALAPPDATA\Python\bin\python.exe" -B -m tools.build_m0_live --jobs 4`.
The batch entry point works with the normal PowerShell script policy.
The observer opens locally at `http://127.0.0.1:8765/`.

Select **New sealed nest** to start a Physics 48 colony with a nearby feeder.
For a death investigation choose **Next occurrence** with a larval or worker
death target, then inspect the stopped individual's body, crop, available wick
and mixed nest stock. The resource panel locates deposited soil above and
below ground. In **Colony setup**, **New worker hydration trial · Physics 50**
uses paid larval provisioning for a larger water reserve at emergence.
**Brood-site wick trial** moves the same finite water source in Physics 48.
The [paired two-year results](PROTECTED_HABITAT_RESULTS.md) distinguish
first-brood survival, sustained reproduction and late orphan workers.

To follow a digger's first liquid meal, choose **Worked exit and mouth alignment · Physics 63**,
a nearby feeder, a wet wick and seed 17 or 29. Advance to soil placement, then to food collection.
For the founder and a donor approaching each other on separate occasions, use seed 2.
The [worked-exit results](WORKED_EXIT_RESULTS.md) list the paid events and the 730-day outcomes.

For the earlier first external meal, open **Colony setup**, choose **First forage and nest
feeding · Physics 62**, select the nearby feeder and wet wick, enter seed 1
and start a sealed nest. Follow worker 10 opening the nest and worker 8
collecting food. Founder 2 and worker 8 both approach before the worker's
crop pays the founder. Seed 2 includes a founder death despite sugar in
nearby workers. The [first-meal report](FIRST_MEAL_RESULTS.md) gives the
input settings, exact event IDs and two-year comparison.

For an identified feeder-to-mouth replay, select **Chamber food sharing · Physics 54**,
nearby feeder, wet wick and seed 2. The oral receipts and the subsequent
starvation episode can be inspected in the same live world.
[Paired two-year food sharing results](SOCIAL_CROP_RESULTS.md)

Choose **Colony setup → Sealed nest model → Variable conditions · Physics 45**
before selecting **New sealed nest** to try the seeded activity rhythm, the
feeding patch and the four external sources. The same setup supplies the
temperature, humidity, trail reference time, ventilation and substrate.
**Extended supply · 730 days** extends the finite release reserve. See
[the experiment and survival results](VARIABLE_CONDITIONS.md).
The [colony life-cycle reference](COLONY_LIFECYCLE_REFERENCE.md) compares
the preview with measured founding, overwintering and mature colony counts.

1. Select **New sealed nest** for Physics 48. The starting view contains one queen in one rounded, sealed pocket. The default is seed 3, a finite 1.5 mL water wick and exterior supply budgeted through day 730. **Colony setup** can reproduce the anatomical Physics 39 world with seed 3, the small wick and finite supply. The separate Physics 49 treatment tests local excavation in smaller bites. The nearby surface feeder moves the food without changing the resource budget. [Founding and delivery measurements](PROTECTED_HABITAT_RESULTS.md)
2. Keep **1× real time** for close observation. Use **Next occurrence** on
   the target menu to reach an egg, brood movement, the first worker,
   excavation or food delivery. The simulation pauses at the committed event.
   Use **Configure event group** to select and save several targets. The
   browser remembers the group across reloads. Each click on **Fast-forward to
   next in group** immediately searches for the next matching event, pauses
   the clock and opens its details. Use **Resume** to observe at 1×.
3. Drag to rotate the view and scroll to zoom. **Cut depth** reveals a
   horizontal layer. **Underground** and **Surface** provide the section
   and ground views. Select an individual and use **Follow**. **Research**
   exposes the section, body and stock controls.
4. **Save and load** defaults to a compact continuation. A full SQLite
   archive is an explicit choice while the history prefix is present.
   **Reference model** creates the earlier Physics 38 comparison.

## Watch food reach the queen

To watch a real obstructed delivery, choose **Wall-side food delivery · Physics 43**, software seed **2**, and **Finite food and water**. Open a new sealed nest. Set the event selector to **Worker unloads from a wall** and use **Next occurrence**. Worker 13 completes its first wall delivery on day 106. The event card shows what it added to the nest and the exact fact number. Compact saving is still the default. **Return to a familiar berth · Physics 44** exposes the follow-up comparison. Its late same-worker activity criterion failed. [Measured outcomes and failures](FOUNDER_ACCESS_RESULTS.md)

In **Colony setup**, select **Worker food offers · Physics 41**, **Finite food and water** and software seed **3**. Select **New sealed nest**. In the event menu select **Worker feeds the queen** and **Next occurrence**. The scene pauses at a water transfer. Select **Next occurrence** again to see worker #23 transfer carbohydrate and water to queen #2. Select **Queen absorbs carbohydrate** and **Next occurrence** to follow the queen until the next positive absorption. Each stop shows the committed timestamp, individuals and amounts. **Resume** runs at 1×. The individual's life panel includes crop carbohydrate, body energy, water, lipid and mobilizable protein at the displayed sampling time.

**Food access experiment · Physics 40** plays the comparison with anatomical access to nest stores. In seed 3, select **Food delivered**, **Queen eats from nest stores** and **Queen absorbs carbohydrate** in that order. The three events have separate IDs. The ordinary new-nest choice remains Physics 39. Saved worlds retain their own model version. An absent resource feeder and software seeds 1 and 2 are available from the same controls. See [the paired worlds, failure diagnoses and evidence](FOUNDER_ACCESS_RESULTS.md).

At a paused oral exchange, the filled gold point marks the donor's mouth and the green ring marks the recipient's mouth. For depot transactions the ring marks the storage point. The distance uses the simulation's 3D coordinates and stays the same when you rotate the view. Resume at 1× to release the markers and follow the selected individual. [Actual exchange](evidence/founder-access/oral-contact-zh.webp)

See [the anatomical model and assay](OVERHAUL.md) and the
[review results](OVERHAUL_RESULTS.md). The following sections record the
history and results of the earlier preview.

## Reference preview launch

From Windows PowerShell at the repository root, build the native executable and open the viewer.

~~~powershell
py -3 -B -m tools.build_m0_live --jobs 4
.\tools\start_m0.cmd
~~~

If Python is installed without the `py` launcher, run `python -B -m tools.build_m0_live --jobs 4`. The launcher works without a PowerShell execution-policy change. The live host uses loopback only. Use `--port 8770` to open a separate window while an older session occupies port 8765.

1. Choose **New sealed nest**. Use **Colony setup** to set the software seed before creating a colony. The default is seed 2.
2. Choose **Egg laid**, **Brood moved** or **Brood cleaned** under **Target event**. Choose **Fast-forward to next** to stop at the next committed occurrence. **Resume** returns to 1×.
3. Try **Worker emergence**, **Excavation** and **Food delivered** in order. The same native world advances, with no seeded workers.
4. Use **3D nest**, **Surface** and **Underground** to change the view. Select a body or enter its Ant ID to inspect it. Rotate by dragging in 3D and use Shift-drag to pan. The language picker switches between English and Simplified Chinese.
5. Choose **Save and load**, enter a name and save. The default is **Compact save**. **Open save folder** opens the containing folder. Loading a save resumes paused at the saved state. Select **Full replay archive** to keep a replayable SQLite file when the whole fact stream is available.

## Physics and evidence

Physics 38 and ecological schema 31 identify the opt-in layout. It starts with one enclosed 12 × 7 mm founding chamber and one reproductive queen. A brood area and a handoff position are located within the same chamber. The initial bed and the ordered excavation edits remain authoritative. The local soil quantum is 0.25 mm, with a 0.125 mm search increment for deposition behind the queen. A common 0.75 mm brood envelope reserves room for subsequent stages. These dimensions, reach distances, gait timing, placement policy and reserves are ENGINEERING_FIXTURE values.

An egg is deposited near the current foundress position, in the posterior sector of the laying model. Deposition checks floor support, geometry and nearby brood occupancy. Finite capacity can defer an attempt without payment. A queen or worker can approach, pick up, transport and place a brood individual through the existing timed care transaction. The carrier and held individual both need a clear route to a locally available placement. Inspection, cleaning and feeding use a shorter 1.25 mm handling reach. Larval access to a real maternal ration can take precedence over relocation. A cue at hatch requires a local, unblocked observation. The model retains physiological payments, competing deaths and failures to place or reach a target.

Workers seeking external food can find a reachable soil cap and physically excavate it after emergence. Their first viable entrance route follows the actual resulting geometry. The renderer shows loose soil from deposited parcels with remaining mass. Visual motion uses the native event clock. A brood displacement shares a carrier clock only when both moves belong to the same committing action. Adult glyphs are scaled by caste for readability. The optional body-envelope overlay shows the current collision proxy.

A returning loaded worker can hand off at a clear floor position already inside the local depot contact radius when another body obstructs the next route segment. The scheduled delivery and resource debit still use the ordinary transaction. The worker retains the remaining route from the occupied berth. In seed 2, a pre-change worker held 4,000 µg of water within 0.8 mm of the depot and repeated no-legal-step decisions. The paired run produced 10 deliveries by day 150 before the change and 21 after it, with eight workers alive at day 150 after the change.

Local unloaded worker steps can use a wall or the underside of a roof when the body sweep is clear and the same adjacent support face is present along the segment. This is a limited attachment model with axis-aligned envelopes. A whole-colony ceiling route, calibrated attachment forces and body rotation against a surface remain unverified.

Direct black garden ant studies support claustral founding, active maternal care, and retrieval by queens and workers under the studied conditions. The preview adopts that qualitative scope and uses explicit engineering values for the rest. [Colony co-founding in ants is an active process by queens](https://pmc.ncbi.nlm.nih.gov/articles/PMC7419493/), [Ontogeny of superorganisms](https://doi.org/10.1111/1365-2435.14536), [Queen and worker brood retrieval](https://doi.org/10.1002/ece3.4475).

## Test sustained supply

**Reachable meal offers · Physics 142** applies the same two-body route
check at selection and execution. A worker can choose another local
action when the first leg belongs to its intended recipient. A paired
seed-2 replay restored some sugar intake. Dehydration remained in that
replay. [Supply recovery and limits](SURFACE_SUPPLY_RECOVERY.md)

**Chamber return step-aside · Physics 141** admits a supported downward
step by an idle blocker when the existing horizontal yield cannot clear
the next leg. In the paired cut the sugar carrier descended two more
checked steps. The first six hours recorded no oral delivery from that
carrier. [Supply recovery and limits](SURFACE_SUPPLY_RECOVERY.md)

**Yield at a blocked entrance · Physics 140** lets a waiting worker make
room when its proposed move is blocked and a locally visible loaded
worker is already on the upper return route. The witnessed carrier
descended and paid a 100 µg mouth-to-mouth sugar transfer to the queen.
This is an opt-in experiment. The same-state replay and the independent
day-zero experiments are reported separately.
[Supply recovery and limits](SURFACE_SUPPLY_RECOVERY.md)

**Yield while waiting to dig · Physics 132** lets a worker that has no paid
digging action, no soil parcel and no other physical work make room for a
locally sensed loaded return. Actual soil work and transport retain their
normal action ownership.

**Finish the refill approach · Physics 131** gives a completed local refill
move its own follow-up review. A standing recruitment cue cannot send the
worker straight back to the handoff during that review. A new cue and
other local needs can still be checked by their own wake.

**Clear a feeding passage · Physics 130** gives a worker stalled on a local
return a chance to make a checked sidestep for a nearby meal. The donor and
foundress must still walk, meet at the mouth, and pay for the actual
transfer. Start a new world with this model to compare it against earlier
versions. Existing saves retain their own model.

**Drinking after a blocked departure · Physics 157** lets an idle
worker abandon a physically blocked underground departure when it can
reach a sensed wick. A paid drink and ordinary oral contact can bring
water to the foundress. The seed-2 terminal replay is documented in
[Surface traffic and founding supply recovery](SURFACE_SUPPLY_RECOVERY.md).

**Crop-loaded entrance yielding · Physics 156** also lets a worker
with a paid liquid crop yield at the surface when a proposed return
step is occupied. The sidestep must clear the existing inward sweep
of a locally sensed worker. Both workers retain their own route and
food. The paired replay, including actual oral water receipt, is in
[Surface traffic and founding supply recovery](SURFACE_SUPPLY_RECOVERY.md).

**Find room near the wick · Physics 155** adds a checked short step
when the foundress senses the wet wick and the complete mouth route
is blocked. She can recheck access after moving. Drinking and worker
feeding still debit their real sources.

**Local food and return paths · Physics 154** lets a sensed food cue
use a collision-checked landing within its next local step. On a
blocked return, a worker that collected food can reach an earlier,
currently accessible bend of its own trace. The connector and actual
oral transfer still run through the ordinary checks. See
[the two-part replay](SURFACE_SUPPLY_RECOVERY.md#food-approach-and-a-reachable-return-trace).

**Local clearance at food contact · Physics 153** checks room for the
loaded body when a worker reaches the food. A blocked worker can take a
local collision-checked step and try collection from the new stance.
Ordinary approaches to food still use the previous route checks.
[The paired controls](SURFACE_SUPPLY_RECOVERY.md#room-to-pick-up-food)
include the broader Physics 152 experiment and its failed first trip.

**Cross-level sugar handoff · Physics 151** also checks a supported
change of height when a worker at another level can pay a real sugar
request from the foundress. The contact and crop debit remain required.
[The matched replay](SURFACE_SUPPLY_RECOVERY.md#sugar-delivery-across-a-supported-change-of-height)
records the half-millimeter step and the first paid dose.

**Entrance queue clearance · Physics 150** also handles a blocked
returner that has reached the connector's exact entrance. A marked
surface sidestep keeps the connector cursor in place. A nearby body
segment can provide a cue when the terrain obscures the worker's mouth.
[The paired replays](SURFACE_SUPPLY_RECOVERY.md#local-entrance-clearance-at-and-below-the-raster)
follow two seed-2 entrance queues through real return and feeding.

**Loaded entrance clearance · Physics 149** lets a loaded returner
step aside before its first committed inward leg when its body blocks
the next visible worker on the connector. The same collision checks
apply, and it keeps its cargo and route. The paired seed-3 replay in
[the supply study](SURFACE_SUPPLY_RECOVERY.md#loaded-worker-waiting-at-an-uncommitted-entrance)
records the resumed descent and the sugar gift to the foundress.

**Shaft lip clearance · Physics 148** lets a surface returner yield
to the checked level step of a worker near the top of the shaft.
The matched seed-2 replay records a real sidestep, an underground
return and a paid sugar transfer. Select this candidate under
**Colony setup**. [Supply recovery replays and limits](SURFACE_SUPPLY_RECOVERY.md)

**Return passage clearance · Physics 147** lets a returner with no
external cargo backtrack along its own connector after a blocked
review. The move must pass the normal terrain, support and body checks.
The paired replay shows resumed exterior pickup, an actual return
and water delivered by mouth. Select this candidate under **Colony setup**.
[Supply recovery replays and limits](SURFACE_SUPPLY_RECOVERY.md)

**Reachable surface food · Physics 146** checks actual clearance when a
forager senses a resource in its current raster cell. The matched
experiment records a new pickup, intake from cargo, return and a
positive sugar-and-water transfer to the queen. Select this opt-in model
under **Colony setup**. [Supply recovery replays and limits](SURFACE_SUPPLY_RECOVERY.md)

**Return with owned sugar · Physics 145** lets a feeder-blocked worker
return with sugar it already holds in its crop, even if its latest
pickup was plain water. The seed-2 matched replay confirms a real return
and 288 µg of oral sugar delivered by that worker. This model is an
opt-in candidate under **Colony setup**.
[Supply recovery replays and limits](SURFACE_SUPPLY_RECOVERY.md)

**Chamber passage clearance · Physics 143** lets an idle worker clear a
horizontal return leg with a supported upward motion when no lateral
berth is open. The matched seed-2 replay shows food delivery followed by
actual mouth contact and absorption. **Checked climb for refill · Physics
144** additionally checks for an executable departure before a worker
with a partial sugar crop climbs toward its remembered berth. Select
either model under **Colony setup**. Use seed **2**, **Nearby food and
water** and the wetted wick for the supply study. The existing default
and earlier saved worlds keep their own physics.
[Supply recovery replays and limits](SURFACE_SUPPLY_RECOVERY.md)

**Cross-level water handoff · Physics 138** lets a worker with a payable
water offer find a supported route to a thirsty foundress when the planar
approach is blocked. It keeps the ordinary contact and resource checks.
The matched seed-2 experiment records the initial 12 µg gift after the
real 0.25 mm lift. [Supply recovery and limits](SURFACE_SUPPLY_RECOVERY.md)

**Checked refill departure · Physics 137** checks an alternative wall
stance during an actual refill continuation. At the seed-2 conflict it
replaces repeated floor returns with a legal step to a usable departure
position. This is an opt-in engineering experiment. The same-state
replay and day-zero runs have separate evidence.
[Supply recovery and limits](SURFACE_SUPPLY_RECOVERY.md)

**Checked route to the wick · Physics 135** uses a bounded, body-checked
route to the wick for a worker responding to a local water need. It can
reach and debit the finite wick where the original approach kept reversing.
[Replay and longer observations](SURFACE_SUPPLY_RECOVERY.md)

**Adjust the unloading stance · Physics 134** lets a worker with paid dry
food try a short body-checked approach to the same depot when its last
step is blocked. A seed-2 replay shows actual placement of 126 µg of dry
protein, followed by 276 µg of crop sugar transferred to the foundress.
[Replay and longer observations](SURFACE_SUPPLY_RECOVERY.md)

**Clear an opposing shaft queue · Physics 133** adds a supported retreat
when two workers are stopped in opposite directions on a shaft and the
climbing worker cannot yield sideways. It uses the existing paid movement
and mouth-to-mouth transfer. In the matched replay a worker descended and
transferred 287 µg of carbohydrate after the other worker retreated.
[Replay and longer observations](SURFACE_SUPPLY_RECOVERY.md)

**Yield inside the chamber · Physics 129** lets an incoming worker near
its own berth yield when it blocks another paid return and has no active
move or external load.

**Clear the route to the wick · Physics 128** allows the foundress to sense
the wick near her head. A worker stalled close to its own chamber berth can
make a checked sidestep when it opens a drinking route. The foundress still
walks to the wick and debits its finite water at contact.

**Approach a blocked entrance · Physics 127** tests the clear prefix of a
return leg to a known entrance when the full segment is blocked by another
body. The worker keeps the actual cargo and connector until arrival.

**Yield across the entrance · Physics 126** lets a returning worker sidestep
when its body blocks a visible worker climbing into the surface entrance.
The move preserves both workers' known routes, uses the existing collision
and time checks, and may still leave other legs of the delivery blocked.

**Back away from a blocked passage · Physics 125** tests a short, body-checked
retreat along a worker's own passage. The worker can finish that retreat
before choosing new local work when the ordinary forward and reverse
steps both fail. The model includes the Physics 124 traffic yield rule.

**Yield in the nest passage · Physics 124** is an opt-in test of a local
traffic conflict. A worker that has stopped on its outward passage can use
the existing body-checked sidestep to make room for a nearby loaded return.
A paired replay follows the departing worker, the loaded return, the protein
delivery and the subsequent mouth-to-mouth carbohydrate transfer.
[Supply replays and continuation results](SURFACE_SUPPLY_RECOVERY.md)

**Turn toward the wick · Physics 123** tests a separate occlusion. If the
usual approach fails, the foundress can take a short legal step that turns
her mouth toward the existing finite wick. The ordinary source ledger
records any water she actually takes.

**Wet wick access · Physics 122** is an opt-in treatment for tested local
water blockages. A worker can clear a reachable drinking stance for a
nearby dehydrating foundress. A matched replay records the worker
sidestepping, the queen walking to the wick and the actual water debit.
The long-run supply experiment is separate from that replay.

**Return lane yielding · Physics 121** allows a blocked returning carrier
to make a short local sidestep without losing its return trace.
**Blocked entrance return ·
Physics 120** separately tests an existing paid crop returning down a
usable entrance when all surface steps from that entrance are blocked.
The two treatments retain separate compact and SQLite model identities.
Use the same nearby feeder and wet wick when comparing them with
Physics 119. [Matched replays and long-run evidence](SURFACE_SUPPLY_RECOVERY.md)

**Local water cue · Physics 119** is an opt-in treatment for interrupted
foundress supply. **Stable chamber floor route · Physics 117** gives a
descending worker a stable floor target. **Complete mouth-to-mouth feeding
· Physics 118** lets an adult donor finish a scheduled gift while contact
holds. Physics 119 also lets a worker seek a payable wick sip when it
senses the foundress's water need from a nearby part of her body. Review
both the successful local replays and the remaining long-run results in
the [supply recovery report](SURFACE_SUPPLY_RECOVERY.md).

**Chamber floor delivery · Physics 116** includes the checked liquid-return
routes, wick access and refill changes. A returning worker that reaches the
chamber floor can leave a blocked connector from a checked feeding berth.
It still needs to reach mouth contact before transferring any liquid.
**Reachable wick intake · Physics 115** isolates the queen's wick priority.

**Verified refill departure · Physics 114** is an opt-in version of the
seed-2 supply recovery experiment. A worker can continue a refill when a
checked local step reaches a usable departure instead of repeatedly climbing
up and down the same wall. Choose **Nearby feeder · 1.5 mg carbohydrate/day
for 730 days** and **Protected wick · 1.5 mL of water** to use the trial
fixture.
[Matched replays and continuation evidence](SURFACE_SUPPLY_RECOVERY.md)

**Liquid crop entrance clearance · Physics 113** extends local yielding at
the entrance to workers carrying paid liquid in their crops.
**Shaft to chamber food return · Physics 112** allows a checked chamber
handoff and a paid local wick sip for an observable water shortage.

**Surface traffic and food return · Physics 111** adds locally checked
alternate approaches for blocked surface traffic and body-scale clearance for
inbound carriers. The [supply recovery report](SURFACE_SUPPLY_RECOVERY.md)
records the seed-2 starvation replays and matched controls.

**Chamber descent and feeding · Physics 109** continues the supply trial
with a supported route from the chamber ceiling to the floor. The
[chamber return report](CHAMBER_FLOOR_RETURN.md) records the paired
seed-2 replay and the segmented 730-day procedure.

**Chamber descent and refill routing · Physics 110** also resolves
conflicting approaches to a familiar refill berth and a depleted depot.

**Local feeding approach and food supply · Physics 108** is the opt-in
continuation experiment for seed 2. It connects paid liquid intake,
local recruitment, a physically reachable food choice and an approach to
the queen's mouth. In **Save and load**, the `physics-108-seed-2-day-0`
compact save starts with one queen. The `physics-108-seed-2-matched-cut-day-45`
save starts after the first worker has collected food. It is a matched
experimental continuation from a Physics 107 state. Choose **Worker feeds
the queen** and **Next occurrence** to inspect the next real transfer.
The [supply-cycle report](FOUNDING_SUPPLY_CYCLE.md) gives the matched
results, control runs and reproduction commands.

The **Local water and repeat foraging · Physics 47** option under **Colony
setup** opens a separate model for testing sustained supply. Select **Extended
supply · 730 days** and **Protected wick · 1.5 mL of water** to reproduce the
paired experiment. The smaller wick remains available as a water-limited
condition. The water is an explicit finite inventory and needs mouth contact
before it can enter a crop. Existing worlds retain their original physics.
The [paired lifecycle results](SUSTAINED_FOUNDING_RESULTS.md) give the
matched seeds, resource balances and 730-day observations.

## Compact continuation

`AWRESUM1` stores the current authoritative state, including the queue, RNG, identities, reserves, custody, geometry and local recruitment memory. Up to 2,048 existing canonical facts are retained in the default file. Event IDs stay absolute and the omitted prefix is declared. The native reader checks the checksum and validates state and the retained fact window before installing it. A compact continuation can advance with the same future canonical facts. Earlier history and its full replay audit require the original archive.

In the browser the **Next** action remains available after a compact restore. **First** is disabled when an older prefix is missing. Full SQLite saves and archive replay use the original formats. Compact files can still grow with actual world state, such as more ant identities, pieces of excavated terrain or active resources. The preview writes a persistent file on explicit save, using an atomic replacement in the save directory. The live session can still retain a fuller history in memory.

## Verify locally

~~~powershell
py -3 -B -m unittest op0.tests.test_live
py -3 -B -m tools.test_m1_browser --mode m2 --browser 'C:\Program Files\Google\Chrome\Application\chrome.exe' --output out/m2-preview
~~~

The native integration tests check the single enclosed initial space, posterior deposition, paid maternal transport, worker emergence followed by excavation, soil deposition and food delivery. The continuation test compares an uninterrupted checkpoint frame and every newly committed fact over the same subsequent interval. It also verifies full archive loading, the bounded window, rejection of an altered snapshot and preservation of the active world on failed load.

## Observed cases

Windows Release, seeded native worlds at 25 °C and 80% relative humidity. Worker counts are living adults. The finite arm has separate external food and water inventories. The absent arm retains the same founding queen and her sheltered water site. Seeds are simulation inputs.

| Seed | External supply | Workers at day 60 | Workers at day 90 | Queen at day 150 | Workers at day 150 | Committed facts at day 150 | Eclosed / excavated / delivered |
| --- | --- | ---: | ---: | --- | ---: | ---: | --- |
| 1 | Finite | 1 | 5 | Dead | 6 | 2,331,713 | Yes / Yes / Yes |
| 2 | Finite | 1 | 4 | Dead | 8 | 940,999 | Yes / Yes / Yes |
| 3 | Finite | 3 | 3 | Dead | 7 | 1,193,123 | Yes / Yes / Yes |
| 2 | Absent | 0 | 1 | Dead | 0 | 286,994 | Yes / Yes / No |

The 150-day cases ran in memory with no world archive writes. The Chrome acceptance path used seed 2 and committed events for laying, brood movement, emergence, excavation and delivery. Its compact save at the first delivery was approximately 370 KiB. The stock and worker gains leave maternal survival and continuous late supply unresolved.

The preview is ENGINEERING_ONLY. The B06 INSUFFICIENT result, nine BIOLOGICAL_BLOCKED findings and historical application performance FAIL remain in force.


## Experience-overhaul review branch

The independent experience revision is based on physics 38 without changing its simulation rules. The new optional `experience.css` and `experience.js` provide a calmer, larger local observatory and a focus mode for the existing native C++ world. The 2D/3D adult glyphs now use **illustrative** caste lengths instead of pretending the shared collision cube is an anatomical body. This is a visualization correction, **not** a physical-morphology fix.

From a full repository checkout on Windows:

~~~powershell
git fetch origin codex/single-nest-experience-overhaul
git switch --track origin/codex/single-nest-experience-overhaul
py -3 -B -m tools.build_m0_live --jobs 4
.\tools\start_m0.cmd
~~~

Choose the reference model and select **New sealed nest**. Once the world is visible, press `F` or select **Focus on colony** to expand the scene. Press `Esc` to restore the analytic panels. Compact state snapshots are the default and the save dialog offers full replay archives.

See [the physical and biological realism review](REALISM_REFOUNDATION.md) for the uncorrected queen/worker collision geometry, head-contact care, deterministic brood-site lattice, wall/ceiling transitions, spoil morphology and biological validation. Do **not** classify those issues as closed merely because the viewing layout has improved.
