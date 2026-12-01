#include "worker_task_assay.hpp"
#include "antworld/core/rng.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>

namespace antworld::worker_task {
namespace {

// ENGINEERING_FIXTURE. Integer grid addresses are local to the scenario host.
constexpr std::int32_t width = 9;
constexpr double cell_m = .005;
constexpr double contact_m = .0052;
constexpr double social_radius_m = .019;
constexpr SimTime movement{350}, handling{460}, rest{1250};
constexpr std::uint64_t sample_ug = 80, gift_ug = 35;
constexpr std::uint64_t recovered_water_ug = 72, renewed_reserve_ug = 80, maximum_residual_ug = 8;
constexpr std::array families{Condition::Mixed, Condition::WaterClosed, Condition::BroodAbsent, Condition::Hydrated};
constexpr std::array recipients{Task::Queen, Task::Brood, Task::Peer};
constexpr std::array<Cell, 4> neighbors{{{0, 1}, {1, 0}, {0, -1}, {-1, 0}}};

void require(bool test, std::string_view message) {
    if (!test) throw std::logic_error(std::string(message));
}

template<class E> constexpr std::size_t index(E value) { return static_cast<std::size_t>(value); }

PositionM position(Cell c) { return {c.x * cell_m, 0, c.z * cell_m}; }
Cell cell(PositionM p) {
    return {static_cast<std::int32_t>(std::lround(p.x/cell_m)), static_cast<std::int32_t>(std::lround(p.z/cell_m))};
}
std::size_t grid_index(Cell c) { return static_cast<std::size_t>(c.z * width + c.x); }
double distance_squared(PositionM a, PositionM b) {
    const auto dx = a.x-b.x, dz = a.z-b.z;
    return dx*dx + dz*dz;
}

double fraction(std::uint64_t value, std::uint64_t capacity) {
    return static_cast<double>(std::min(value, capacity)) / static_cast<double>(capacity);
}

Fixture fixture(Split split, Condition family, std::uint64_t seed, LayoutSet layouts = LayoutSet::Archived) {
    const bool variety = ((seed/8) & 1U) != 0;
    Fixture result{split, family, seed, {{{4,4}, {5,4}, {4,6}, {6,5}}}, {4,1}, {2,5},
        {{3,1}, {5,1}, {4,0}}};
    result.interior_search = layouts == LayoutSet::FoodSearch;
    switch (split) {
    case Split::Train:
        if (layouts != LayoutSet::Archived) {
            constexpr std::array queens{Cell{5,4}, Cell{5,5}, Cell{6,4}, Cell{5,3}};
            constexpr std::array brood{Cell{3,6}, Cell{4,6}, Cell{5,6}, Cell{6,3}, Cell{5,7}, Cell{6,5}};
            constexpr std::array workers{Cell{6,6}, Cell{7,5}, Cell{7,4}, Cell{7,6}, Cell{6,2}};
            constexpr std::array food{Cell{1,4}, Cell{2,3}, Cell{2,4}, Cell{2,5}, Cell{3,2}, Cell{3,7},
                                      Cell{2,6}, Cell{1,5}, Cell{2,2}, Cell{2,7}};
            constexpr std::array stones{Cell{2,3}, Cell{5,2}, Cell{4,7}, Cell{3,5}, Cell{2,5}, Cell{3,3}, Cell{6,7}};
            Rng rng(seed ^ 0x766172696564ULL);
            const auto draw = [&](const auto& cells) { return cells[rng.next()%cells.size()]; };
            result.ants[1] = draw(queens);
            result.ants[2] = draw(brood);
            result.ants[3] = draw(workers);
            result.food = draw(food);
            for (const auto stone : stones) {
                if (rng.next()%3 == 0 && stone != result.food) result.walls.push_back(stone);
            }
            break;
        }
        result.food = variety ? Cell{2,4} : Cell{2,5};
        result.ants[2] = variety ? Cell{3,6} : Cell{4,6};
        result.walls.push_back({2, 3});
        break;
    case Split::Development:
        if (result.interior_search) {
            result.food = variety ? Cell{5,7} : Cell{1,3};
            result.ants[1] = {5,5};
            result.ants[2] = {4,6};
            result.ants[3] = {6,4};
            result.walls.insert(result.walls.end(), {{2,4}, {6,6}});
            break;
        }
        result.food = variety ? Cell{2,3} : Cell{1,4};
        result.ants[1] = {5,5};
        result.ants[3] = {6,4};
        result.walls.push_back({5, 2});
        break;
    case Split::Blind:
        if (result.interior_search) {
            result.food = variety ? Cell{1,5} : Cell{2,7};
            result.ants[1] = variety ? Cell{6,4} : Cell{5,5};
            result.ants[2] = variety ? Cell{4,6} : Cell{5,6};
            result.ants[3] = {6,5};
            result.walls.insert(result.walls.end(), {{2,3}, {4,7}, {6,7}});
            break;
        }
        result.food = variety ? Cell{3,2} : Cell{3,7};
        result.ants[1] = variety ? Cell{5,5} : Cell{6,4};
        result.ants[2] = variety ? Cell{6,3} : Cell{5,6};
        result.ants[3] = variety ? Cell{6,6} : Cell{7,5};
        result.walls.insert(result.walls.end(), {{2, 3}, {4, 7}});
        break;
    }
    if (family == Condition::WaterClosed) result.walls.push_back({4,2});
    const auto transform = [flags = seed & 7U](Cell c) {
        if (flags & 1U) std::swap(c.x, c.z);
        if (flags & 2U) c.x = width-1-c.x;
        if (flags & 4U) c.z = width-1-c.z;
        return c;
    };
    for (auto& ant : result.ants) ant = transform(ant);
    for (auto& wall : result.walls) wall = transform(wall);
    result.water = transform(result.water);
    result.food = transform(result.food);
    return result;
}

struct Motor {
    std::array<unsigned, width*width> visits{};
    std::array<std::uint8_t, width*width> traversed{};
    std::optional<Cell> water_contact;
    Direction heading{Direction::North};
    Task previous{Task::Rest};
    Feedback feedback{Feedback::Start};

    [[nodiscard]] std::optional<std::pair<Cell, unsigned>> remembered_step(
        Cell start, const std::array<std::optional<Cell>, 4>& clear) const {
        if (!water_contact || *water_contact == start) return {};
        struct Node { Cell cell, first; unsigned hops; };
        std::array<Node, width*width> queue{};
        std::array<bool, width*width> seen{};
        queue[0] = {start, start, 0};
        seen[grid_index(start)] = true;
        std::size_t end = 1;
        for (std::size_t cursor = 0; cursor < end; ++cursor) {
            const auto node = queue[cursor];
            if (node.cell == *water_contact) return std::pair{node.first, node.hops};
            const auto edges = traversed[grid_index(node.cell)];
            for (std::size_t offset = 0; offset < clear.size(); ++offset) {
                const auto direction = (index(heading) + offset)%clear.size();
                if (!(edges & (1U << direction)) || (!node.hops && !clear[direction])) continue;
                const auto d = neighbors[direction];
                const Cell next{node.cell.x+d.x, node.cell.z+d.z};
                if (seen[grid_index(next)]) continue;
                seen[grid_index(next)] = true;
                queue[end++] = {next, node.hops ? node.first : next, node.hops+1};
            }
        }
        return {};
    }
};

enum class Operation { Rest, Move, Collect, Ingest, Transfer };
struct Plan {
    Operation operation{};
    Cell step{};
    FoodRef source{};
    AntRef recipient{};
};
struct Decision {
    Observation observation;
    std::array<Plan, task_count> plans{};
    WaterCue water_cue{};
    std::uint64_t body_water{}, residual_water{};

    void allow(Task task, Plan plan) {
        plans[index(task)] = plan;
        observation.legal |= static_cast<std::uint8_t>(1U << index(task));
    }

    void clear(Task task) {
        observation.legal &= static_cast<std::uint8_t>(~(1U << index(task)));
    }
};

double request_level(const AntState& ant, const PhysiologyState& p) {
    const auto hunger = 1.0 - fraction(p.body_energy_nj + p.crop.carbs_ug*p.config.carbohydrate_yield_nj_per_ug,
                                      p.config.energy_capacity_nj);
    const auto thirst = 1.0 - fraction(p.hydration_ug + p.crop.water_ug, p.config.hydration_capacity_ug);
    const auto protein = ant.stage == LifeStage::Larva ?
        1.0 - fraction(p.tissue_protein_ug + p.crop.protein_ug, p.config.larval_protein_requirement_ug) : 0.0;
    return std::round(4.0 * std::max({hunger, thirst, protein})) * .25;
}

class Arena {
public:
    explicit Arena(const Fixture& input, bool seed_water = true, AssayMode type = AssayMode::Original,
                   bool record_probe = false)
        : world({0x20265441534bULL, input.seed*4 + index(input.condition)}, input.seed,
                {{-.003, -.003, -.003}, {.043, .003, .043}, .02, contact_m, true}),
          mode(type), hash_probe(record_probe), interior_search(input.interior_search), origin(input.ants[0]) {
        if (renewal_mode()) score.deadline = renewal_horizon;
        BehaviorConfig surface;
        surface.sensing_radius_cells = 3;
        world.configure_surface({{}, width, width, cell_m}, input.walls, surface);
        world.configure_social();
        const auto colony = world.seed_colony(position(input.ants[0]));
        ants[0] = world.seed_ant(colony, {position(input.ants[0]), LifeStage::Adult, Caste::Worker, sample_ug});
        ants[1] = world.seed_ant(colony, {position(input.ants[1]), LifeStage::Adult, Caste::Queen, sample_ug});
        if (input.has_brood()) ants[2] = world.seed_ant(colony, {position(input.ants[2]), LifeStage::Larva, Caste::Worker, sample_ug});
        ants[3] = world.seed_ant(colony, {position(input.ants[3]), LifeStage::Adult, Caste::Worker, sample_ug});
        if (seed_water) world.seed_food(position(input.water), {0,0,480,0});
        world.seed_food(position(input.food), {480,160,0,0});
        PhysiologyConfig p;
        p.absorption_period = {800};
        p.larva_duration = {90000};
        p.crop_capacity_ug = 170;
        p.hydration_capacity_ug = 120;
        p.energy_capacity_nj = 5000000;
        p.carbohydrate_yield_nj_per_ug = 50000;
        p.basal_nj_per_ms = p.active_nj_per_ms = 95;
        p.water_loss_ug_per_period = 4;
        p.carb_absorption_ug_per_s = 8;
        p.water_absorption_ug_per_s = 70;
        p.protein_absorption_ug_per_s = 15;
        p.transfer_limit_ug = gift_ug;
        const auto hydration = input.condition == Condition::Hydrated ? 112U : 20U + input.seed%9;
        world.enable_physiology(ants[0], {{32, 31, 0, 0}, 2400000 + 80000*(input.seed%5), hydration, 0}, p);
        p.basal_nj_per_ms = p.active_nj_per_ms = 48;
        p.water_loss_ug_per_period = 1;
        world.enable_physiology(ants[1], {{}, 1750000, 107, 0}, p);
        if (input.has_brood()) world.enable_physiology(ants[2], {{}, 1900000, 104, 18 + input.seed%5}, p);
        world.enable_physiology(ants[3], {{}, 2200000, 109, 0}, p);
        motor.visits[grid_index(input.ants[0])] = 1;
    }

    [[nodiscard]] Decision observe() const {
        const auto me = *world.query_ant(ants[0]);
        const auto body = *world.query_physiology(ants[0]);
        const auto local = world.sense(ants[0]);
        const auto nearby = world.query_neighborhood(ants[0], social_radius_m);
        Decision cut;
        auto& o = cut.observation;
        o.energy = fraction(body.body_energy_nj, body.config.energy_capacity_nj);
        o.hydration = fraction(body.hydration_ug, body.config.hydration_capacity_ug);
        o.crop_room = 1.0 - fraction(body.crop.total_ug(), body.config.crop_capacity_ug);
        o.cargo_room = 1.0 - fraction(me.carried_food.total_ug(), me.carrying_capacity_ug);
        for (std::size_t i=0; i<o.crop.size(); ++i) {
            o.crop[i] = fraction(body.crop.components()[i], body.config.crop_capacity_ug);
            o.cargo[i] = fraction(me.carried_food.components()[i], me.carrying_capacity_ug);
        }
        o.previous = motor.previous;
        o.feedback = motor.feedback;
        cut.body_water = body.hydration_ug;
        cut.residual_water = body.crop.water_ug + me.carried_food.water_ug;
        cut.allow(Task::Rest, {});
        if (o.crop_room > 0.0 && me.carried_food.total_ug()) cut.allow(Task::Ingest, {Operation::Ingest});

        const auto crowd = [&](Cell candidate) {
            return std::any_of(nearby.ants.begin(), nearby.ants.end(), [&](AntRef ref) {
                const auto ant = *world.query_ant(ref);
                return ant.alive() && cell(ant.position) == candidate;
            });
        };
        std::array<std::optional<Cell>, 4> clear{};
        std::optional<Cell> explore;
        auto best = std::tuple{~0U, 0, std::size_t{5}};
        for (std::size_t i=0; i<local.step_count; ++i) {
            const auto& edge = local.steps[i];
            const auto relative = (index(edge.direction) + 4 - index(motor.heading))%4;
            o.trail[relative] = std::clamp(edge.trail_units/16.0, 0.0, 1.0);
            if (crowd(edge.cell)) continue;
            o.exits[relative] = 1.0;
            clear[index(edge.direction)] = edge.cell;
            const auto dx = edge.cell.x-origin.x, dz = edge.cell.z-origin.z;
            // Position is known from the worker's own discrete movement. Only currently clear exits are ranked.
            const auto cost = std::tuple{motor.visits[grid_index(edge.cell)], interior_search ? dx*dx+dz*dz : 0, relative};
            if (cost < best) { best = cost; explore = edge.cell; }
        }
        if (explore) cut.allow(Task::Explore, {Operation::Move, *explore});

        for (std::size_t i=0; i<local.food_count; ++i) {
            const auto& scent = local.food[i];
            const FoodRef ref{ants[0].world, scent.resource};
            const auto found = *world.query_food(ref);
            const auto role = found.initial.water_ug == found.initial.total_ug() ? Task::Water : Task::Food;
            auto& cue = o.cues[index(role)];
            const bool contact = distance_squared(me.position, found.position) <= contact_m*contact_m &&
                world.spatially_clear(me.position, found.position);
            const auto proximity = 1.0/(1.0+scent.distance_cells);
            if (proximity <= cue.proximity) continue;
            cue = {proximity, contact, 0.0};
            if (role == Task::Water) cut.water_cue = WaterCue::Direct;
            cut.clear(role);
            if (o.cargo_room <= 0.0) continue;
            if (contact) cut.allow(role, {Operation::Collect, {}, ref});
            else if (scent.first_step != Direction::None && clear[index(scent.first_step)]) {
                cut.allow(role, {Operation::Move, *clear[index(scent.first_step)]});
            }
        }

        if (renewal_mode() && cut.water_cue == WaterCue::None && o.cargo_room > 0.0) {
            if (const auto known = motor.remembered_step(cell(me.position), clear)) {
                o.cues[index(Task::Water)] = {1.0/(1.0+known->second), false, .5};
                cut.water_cue = WaterCue::Remembered;
                cut.allow(Task::Water, {Operation::Move, known->first});
            }
        }

        for (const auto ref : nearby.ants) {
            const auto peer = *world.query_ant(ref);
            if (peer.colony != me.colony || (peer.stage != LifeStage::Larva && peer.stage != LifeStage::Adult)) continue;
            const auto role = peer.stage == LifeStage::Larva ? Task::Brood : peer.caste == Caste::Queen ? Task::Queen : Task::Peer;
            const bool supply = body.crop.carbs_ug || body.crop.water_ug || (role == Task::Brood && body.crop.protein_ug);
            const auto range_sq = distance_squared(me.position, peer.position);
            auto& cue = o.cues[index(role)];
            const auto proximity = 1.0/(1.0+std::sqrt(range_sq)/cell_m);
            if (proximity <= cue.proximity) continue;
            const auto donor_contact = range_sq <= contact_m*contact_m;
            const auto receiver = *world.query_physiology(ref);
            cue = {proximity, donor_contact, request_level(peer, receiver)};
            cut.clear(role);
            if (!supply) continue;
            if (donor_contact) cut.allow(role, {Operation::Transfer, {}, {}, ref});
            else {
                auto closest = range_sq;
                for (std::size_t i=0; i<clear.size(); ++i) {
                    const auto direction = (i + index(motor.heading))%4;
                    if (!clear[direction]) continue;
                    const auto range = distance_squared(position(*clear[direction]), peer.position);
                    if (range + 1.e-12 < closest) {
                        closest = range;
                        cut.allow(role, {Operation::Move, *clear[direction]});
                    }
                }
            }
        }
        return cut;
    }

    [[nodiscard]] Decision prepare() {
        auto cut = observe();
        if (!renewal_mode()) return cut;
        auto& recurrence = score.renewal;
        if (!recurrence.demand && recurrence.first_recovery && score.end > *recurrence.first_recovery && score.first_social &&
            !cut.observation.cues[index(Task::Water)].contact && cut.residual_water <= maximum_residual_ug &&
            cut.body_water + cut.residual_water <= renewed_reserve_ug) {
            recurrence.demand = score.end;
            recurrence.residual_ug = cut.residual_water;
        }
        if (cut.water_cue == WaterCue::Remembered && recurrence.demand && !recurrence.pickup && !recurrence.probe &&
            cut.body_water + cut.residual_water <= renewed_reserve_ug) {
            recurrence.probe = score.end;
            if (hash_probe) recurrence.probe_hash = world.snapshot().trace_hash;
        }
        if (mode == AssayMode::RouteWithheld && recurrence.probe && cut.water_cue == WaterCue::Remembered) {
            cut.water_cue = WaterCue::Withheld;
            cut.observation.cues[index(Task::Water)] = {};
            cut.clear(Task::Water);
        }
        if (recurrence.demand && !recurrence.recovery && !recurrence.offer && cut.observation.allows(Task::Water))
            recurrence.offer = score.end;
        return cut;
    }

    [[nodiscard]] bool finished() const {
        const auto limit = renewal_mode() ? renewal_decision_limit : decision_limit;
        return score.end >= score.deadline || score.death != DeathCause::None || score.decisions >= limit;
    }

    Step execute(const Decision& decision, Task task) {
        if (finished() || !decision.observation.allows(task)) throw std::invalid_argument("unavailable worker task");
        const auto& plan = decision.plans[index(task)];
        const auto start = world.summary();
        const auto ref = ants[0];
        const auto from = world.query_ant(ref)->position;
        const auto duration = plan.operation == Operation::Rest ? rest : plan.operation == Operation::Move ? movement : handling;
        const auto due = SimTime{start.now.milliseconds + duration.milliseconds};
        const auto end = std::min(due, score.deadline);
        auto& recurrence = score.renewal;
        if (renewal_mode()) {
            if (recurrence.probe == start.now) recurrence.probe_task = task;
            if (task == Task::Water && recurrence.demand && !recurrence.recovery) {
                if (!recurrence.seek) recurrence.seek = start.now;
                ++recurrence.water_choices;
                if (decision.water_cue == WaterCue::Remembered) ++recurrence.remembered_choices;
            }
        }
        ScheduledId operation;
        if (due <= score.deadline) {
            switch (plan.operation) {
            case Operation::Rest: operation = world.submit({ref, due, ActionKind::Rest, {}, {}, 0}); break;
            case Operation::Move: operation = world.submit({ref, due, ActionKind::Move, {}, position(plan.step), 0}); break;
            case Operation::Collect: operation = world.submit({ref, due, ActionKind::CollectFood, plan.source, {}, sample_ug}); break;
            case Operation::Ingest: operation = world.submit_nutrition({ref, due, NutritionAction::IngestCargo, {}, sample_ug}); break;
            case Operation::Transfer: operation = world.submit_nutrition({ref, due, NutritionAction::Trophallaxis, plan.recipient, gift_ug}); break;
            }
        }

        EventId stimulus;
        EventId cursor{start.committed_events};
        bool died = false;
        while (const auto alarm = world.next_scheduled_time()) {
            if (*alarm >= end) break;
            world.advance_to(*alarm);
            died = !world.query_ant(ref)->alive();
            if (operation.value && task == Task::Rest) {
                for (const auto& event : world.events_after(cursor, 64)) {
                    cursor = event.id;
                    if (interesting(event, decision.observation)) stimulus = event.id;
                }
            }
            if (stimulus.value || died) {
                if (operation.value) require(world.cancel(operation), "native wake could not cancel pending action");
                if (stimulus.value) ++score.rest_interrupts;
                break;
            }
        }
        if (!stimulus.value && !died) world.advance_to(end);
        const auto now = world.summary().now;
        Step step{start.now, now, decision.observation, task, stimulus.value ? Feedback::Stimulus : Feedback::Start,
                  stimulus, from, world.query_ant(ref)->position, 0, 0, {}};
        step.water_cue = decision.water_cue;
        for (const auto& event : world.events_after({start.committed_events}, 128)) {
            if (event.actor != ref.id) continue;
            if (event.kind == FactKind::PhysiologyUpdated) {
                score.water_absorbed += event.transferred.water_ug;
                score.carbs_absorbed += event.transferred.carbs_ug;
                if (recurrence.ingestion && !recurrence.recovery) recurrence.absorbed_ug += event.transferred.water_ug;
            }
            if (event.kind == FactKind::AntDied) score.death_at = event.time;
            if (!operation.value || event.source != operation) continue;
            step.fact = event.id;
            switch (event.kind) {
            case FactKind::Rested: step.feedback = Feedback::Rested; break;
            case FactKind::Moved: step.feedback = Feedback::Moved; break;
            case FactKind::FoodCollected:
                score.water_collected += event.transferred.water_ug;
                if (renewal_mode() && event.transferred.water_ug) {
                    motor.water_contact = cell(step.to);
                    ++recurrence.water_pickups;
                    if (recurrence.demand && !recurrence.pickup) recurrence.pickup = event.time;
                }
                step.feedback = Feedback::Collected;
                break;
            case FactKind::CargoIngested:
                score.water_ingested += event.transferred.water_ug;
                score.carbs_ingested += event.transferred.carbs_ug;
                if (event.transferred.water_ug && !score.first_water) score.first_water = event.time;
                if (event.transferred.water_ug && recurrence.pickup && !recurrence.ingestion) recurrence.ingestion = event.time;
                step.feedback = Feedback::Ingested;
                break;
            case FactKind::NutritionTransferred:
                require(event.payload == plan.recipient.id.value, "transfer reached an unselected recipient");
                if (event.payload == ants[1].id.value) {
                    score.queen_carbs += event.transferred.carbs_ug;
                    if (recurrence.recovery) recurrence.queen_carbs += event.transferred.carbs_ug;
                }
                if (event.payload == ants[2].id.value) {
                    score.brood_protein += event.transferred.protein_ug;
                    if (recurrence.recovery) recurrence.brood_protein += event.transferred.protein_ug;
                }
                if (event.payload == ants[3].id.value) score.peer_carbs += event.transferred.carbs_ug;
                if (!score.first_social) score.first_social = event.time;
                step.feedback = Feedback::Transferred;
                break;
            case FactKind::ActionRejected: step.feedback = Feedback::Rejected; ++score.rejections; break;
            default: break;
            }
        }
        const auto p = *world.query_physiology(ref);
        step.energy_nj = p.body_energy_nj;
        step.hydration_ug = p.hydration_ug;
        step.crop = p.crop;
        if (renewal_mode() && p.hydration_ug >= recovered_water_ug && p.death_cause == DeathCause::None) {
            if (!recurrence.first_recovery && score.water_absorbed >= 25) recurrence.first_recovery = now;
            if (!recurrence.recovery && recurrence.absorbed_ug >= 20 + recurrence.residual_ug) recurrence.recovery = now;
        }
        score.energy_paid = p.dissipated_energy_nj;
        score.end = now;
        score.death = p.death_cause;
        ++score.decisions;
        motor.previous = task;
        motor.feedback = step.feedback;
        if (step.feedback == Feedback::Moved) {
            const auto a = cell(from), b = cell(step.to);
            const auto delta = Cell{b.x-a.x, b.z-a.z};
            const auto found = std::find(neighbors.begin(), neighbors.end(), delta);
            require(found != neighbors.end(), "choice crossed a nonlocal movement boundary");
            motor.heading = static_cast<Direction>(found-neighbors.begin());
            if (renewal_mode()) {
                const auto direction = index(motor.heading);
                motor.traversed[grid_index(a)] |= static_cast<std::uint8_t>(1U << direction);
                motor.traversed[grid_index(b)] |= static_cast<std::uint8_t>(1U << ((direction + 2)%4));
            }
            ++motor.visits[grid_index(b)];
        }
        return step;
    }

    [[nodiscard]] Episode result(bool retain) const {
        const auto nutrition = world.nutrition_snapshot();
        require(nutrition.introduced == nutrition.accounted &&
                nutrition.energy_input_nj == nutrition.body_energy_nj + nutrition.dissipated_energy_nj,
                "native ingredient or energy budget differs");
        Episode result;
        result.score = score;
        for (std::size_t i=0; i<ants.size(); ++i) result.ants[i] = ants[i].id;
        if (retain) {
            const auto snapshot = world.snapshot();
            result.score.state_hash = snapshot.state_hash;
            result.score.trace_hash = snapshot.trace_hash;
            result.facts = world.committed_events();
        }
        return result;
    }

    WorldRuntime world;
    std::array<AntRef, 4> ants{};
    Motor motor;
    Score score;

private:
    AssayMode mode;
    bool hash_probe;
    bool interior_search;
    Cell origin;
    [[nodiscard]] bool renewal_mode() const { return mode != AssayMode::Original; }

    bool interesting(const WorldEvent& event, const Observation& before) const {
        if (event.kind != FactKind::PhysiologyUpdated && event.kind != FactKind::AntDied && event.kind != FactKind::StageChanged)
            return false;
        if (event.actor == ants[0].id) {
            if (event.kind == FactKind::AntDied || event.transferred.carbs_ug || event.transferred.water_ug) return true;
            const auto p = *world.query_physiology(ants[0]);
            return (before.hydration < .25) != (fraction(p.hydration_ug, p.config.hydration_capacity_ug) < .25) ||
                   (before.energy < .25) != (fraction(p.body_energy_nj, p.config.energy_capacity_nj) < .25);
        }
        for (std::size_t i=0; i<recipients.size(); ++i) {
            const auto ref = ants[i+1];
            const auto& cue = before.cues[index(recipients[i])];
            if (event.actor == ref.id && cue.proximity > 0.) {
                if (event.kind == FactKind::AntDied || event.kind == FactKind::StageChanged) return true;
                return request_level(*world.query_ant(ref), *world.query_physiology(ref)) != cue.demand;
            }
        }
        return false;
    }
};

} // namespace

std::string_view name(Task task) {
    constexpr std::array names{"rest", "explore", "seek-water", "seek-food", "ingest", "offer-queen", "feed-brood", "offer-peer"};
    return names.at(index(task));
}
std::string_view name(Condition condition) {
    constexpr std::array names{"mixed", "water-closed", "brood-absent", "hydrated"};
    return names.at(index(condition));
}
std::string_view name(Feedback feedback) {
    constexpr std::array names{"none", "rested", "moved", "collected", "ingested", "transferred", "rejected", "stimulus"};
    return names.at(index(feedback));
}
std::string_view name(WaterCue cue) {
    constexpr std::array names{"none", "direct", "remembered", "withheld"};
    return names.at(index(cue));
}

Features features(const Observation& o) {
    Features values{};
    std::size_t at=0;
    for (auto value : {o.energy, o.hydration, o.crop_room, o.cargo_room}) values[at++] = value;
    for (const auto& group : {o.crop, o.cargo}) for (auto value : group) values[at++] = value;
    for (const auto& group : {o.exits, o.trail}) for (auto value : group) values[at++] = value;
    for (const auto target : targets) {
        const auto& cue = o.cues[index(target)];
        values[at++] = cue.proximity;
        values[at++] = cue.contact ? 1.0 : 0.0;
        values[at++] = cue.demand;
    }
    values[at + index(o.previous)] = 1.0;
    at += task_count;
    values[at + index(o.feedback)] = 1.0;
    return values;
}

std::vector<Fixture> cases(Split split, AssayMode mode, LayoutSet layouts) {
    if ((mode == AssayMode::Original && layouts != LayoutSet::Archived) ||
        (layouts == LayoutSet::Varied && split != Split::Train)) throw std::invalid_argument("invalid layout split");
    const auto old_seed = split == Split::Train ? 61000U : split == Split::Development ? 62000U : 63000U;
    const auto old_count = split == Split::Train ? 64U : split == Split::Development ? 16U : 24U;
    const bool varied_training = split == Split::Train && layouts != LayoutSet::Archived;
    const auto offset = mode == AssayMode::Original ? 0U : layouts == LayoutSet::FoodSearch ? 5000U : 3000U;
    const auto seed = varied_training ? 64200U : old_seed + offset;
    const auto count = varied_training ? 512U : mode == AssayMode::Original ? old_count : split == Split::Development ? 64U : 128U;
    std::vector<Fixture> result;
    result.reserve(families.size()*count);
    for (const auto condition : families)
        for (std::uint64_t i=0; i<count; ++i) result.push_back(fixture(split, condition, seed+i, layouts));
    return result;
}

bool Score::joint() const {
    return survived() && water_absorbed >= 25 && carbs_ingested >= 30 && queen_carbs >= 18 && brood_protein >= 12;
}
bool Score::renewal_success() const {
    return joint() && renewal.recovery && renewal.queen_carbs >= 12 && renewal.brood_protein >= 8;
}
bool Score::water_before_social() const {
    return first_water && first_social && *first_water < *first_social;
}

Task rule(const Observation& o) {
    // The fixed reference acts on the same signals as the recurrent policy.
    const auto reserve = o.hydration + o.crop[2];
    if (o.allows(Task::Ingest) && (o.cargo[2] > 0.0 ? reserve < .93 : o.crop[0] < .46)) return Task::Ingest;
    if (reserve < .67 && o.allows(Task::Water) && o.cargo[2] == 0.0) return Task::Water;
    auto best = Task::Rest;
    double urgency = .22;
    for (const auto task : recipients) {
        if (!o.allows(task)) continue;
        const auto& cue = o.cues[index(task)];
        const auto priority = cue.demand * (cue.contact ? 1.0 : .78) * (task == Task::Peer ? .70 : 1.0);
        if (priority > urgency) { urgency = priority; best = task; }
    }
    if (o.allows(Task::Food) && o.crop[0] < .23 && (o.energy < .55 || best == Task::Rest)) return Task::Food;
    if (best != Task::Rest) return best;
    if (o.allows(Task::Ingest) && o.cargo[0] > 0.0) return Task::Ingest;
    if (o.allows(Task::Food) && o.crop[0] < .30) return Task::Food;
    if (o.allows(Task::Explore) && (reserve < .43 || o.energy < .42 || o.crop[0] < .16)) return Task::Explore;
    return Task::Rest;
}

Episode run(const Fixture& fixture, const Policy& policy, const Transition& transition, bool retain_facts, AssayMode mode) {
    Arena arena(fixture, true, mode, retain_facts);
    while (!arena.finished()) {
        const auto decision = arena.prepare();
        const auto step = arena.execute(decision, policy(decision.observation));
        if (transition) transition(step, arena.score);
    }
    return arena.result(retain_facts);
}

void validate_arena(Policy continuation) {
    const auto sample = fixture(Split::Train, Condition::Mixed, 61000);
    Arena a(sample), b(sample);
    const auto initial = a.observe();
    require(initial.observation.allows(Task::Water), "water must have an initial reachable local cue");
    const auto interrupted = a.execute(initial, Task::Rest);
    require(interrupted.feedback == Feedback::Stimulus && interrupted.fact.value && interrupted.end < rest,
            "rest did not reopen at a native physiology stimulus");
    for (unsigned i=0; i<3 && !a.finished(); ++i) {
        const auto cut = a.observe();
        a.execute(cut, continuation(cut.observation));
    }
    const auto checkpoint = a.world.checkpoint();
    b.world.restore(checkpoint);
    b.motor = a.motor;
    b.score = a.score;
    auto resumed_policy = continuation;
    for (unsigned i=0; i<14 && !a.finished(); ++i) {
        const auto actual = a.observe(), resumed = b.observe();
        require(actual.observation == resumed.observation, "observed task state changed after restoration");
        const auto task = continuation(actual.observation);
        require(task == resumed_policy(resumed.observation) && a.execute(actual, task) == b.execute(resumed, task),
                "resumed task execution differs");
    }
    require(a.world.checkpoint() == b.world.checkpoint(), "pilot continuation altered native checkpoint");

    const auto closed = fixture(Split::Train, Condition::WaterClosed, 61000);
    Arena sealed(closed), empty(closed, false);
    const auto blocked = sealed.observe().observation;
    require(blocked == empty.observe().observation && !blocked.allows(Task::Water), "inaccessible water leaked a cue");
    const auto negative = run(closed, rule).score;
    require(!negative.water_collected && !negative.water_ingested && !negative.water_absorbed &&
            negative.death == DeathCause::Dehydrated, "sealed water supplied a drink");
    const auto no_brood = fixture(Split::Train, Condition::BroodAbsent, 61000);
    Arena absent(no_brood);
    const auto without = absent.observe();
    const auto before = absent.world.checkpoint();
    bool rejected = false;
    try { static_cast<void>(absent.execute(without, Task::Brood)); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected && before == absent.world.checkpoint() && !run(no_brood, rule).score.brood_protein,
            "absent larva could be fed");
    Arena out_of_reach(sample);
    const auto distant = out_of_reach.world.submit_nutrition({out_of_reach.ants[0], {460}, NutritionAction::Trophallaxis,
                                                              out_of_reach.ants[2], 35});
    out_of_reach.world.advance_to({460});
    const auto facts = out_of_reach.world.committed_events();
    require(std::any_of(facts.begin(), facts.end(), [distant](const auto& event) {
        return event.source == distant && event.kind == FactKind::ActionRejected &&
            event.outcome == Outcome::OutOfReach && !event.transferred.total_ug();
    }), "native physiology did not prevent a distant transfer");

    bool worker = false, queen = false, brood = false, peer = false;
    for (const auto& input : cases(Split::Train)) {
        if (input.condition != Condition::Mixed) break;
        const auto p = run(input, rule).score;
        worker |= p.water_collected && p.water_ingested && p.water_absorbed && p.carbs_ingested;
        queen |= p.queen_carbs > 0;
        brood |= p.brood_protein > 0;
        peer |= p.peer_carbs > 0;
        if (worker && queen && brood && peer) break;
    }
    require(worker && queen && brood && peer, "native path for at least one material endpoint is missing");
}

void validate_renewal() {
    std::optional<Fixture> witness;
    bool repeated = false;
    for (const auto& input : cases(Split::Train, AssayMode::Renewal)) {
        if (input.condition != Condition::Mixed) break;
        const auto outcome = run(input, rule, {}, true, AssayMode::Renewal).score;
        repeated |= outcome.renewal.recovery.has_value();
        if (outcome.renewal.probe) {
            const auto hidden = run(input, rule, {}, true, AssayMode::RouteWithheld).score;
            require(outcome.renewal.probe == hidden.renewal.probe && outcome.renewal.probe_hash &&
                    outcome.renewal.probe_hash == hidden.renewal.probe_hash && hidden.renewal.remembered_choices == 0,
                    "route intervention changed the common native prefix or leaked the route");
            witness = input;
        }
        if (witness && repeated) break;
    }
    require(witness && repeated, "the task fixture did not expose repeated hydration and a local route intervention");

    Arena a(*witness, true, AssayMode::Renewal), b(*witness, true, AssayMode::Renewal);
    while (!a.finished() && !a.score.renewal.probe) {
        const auto decision = a.prepare();
        a.execute(decision, rule(decision.observation));
    }
    b.world.restore(a.world.checkpoint());
    b.motor = a.motor;
    b.score = a.score;
    for (unsigned i = 0; i < 12 && !a.finished(); ++i) {
        const auto lhs = a.prepare(), rhs = b.prepare();
        require(lhs.observation == rhs.observation && lhs.water_cue == rhs.water_cue, "return cue changed at restore");
        const auto task = rule(lhs.observation);
        require(a.execute(lhs, task) == b.execute(rhs, task), "resumed return differed");
    }
    require(a.world.checkpoint() == b.world.checkpoint() && a.score == b.score, "native continuation differs");

    const auto sealed = fixture(Split::Train, Condition::WaterClosed, 64000);
    const auto dry = run(sealed, rule, {}, false, AssayMode::Renewal).score;
    require(!dry.water_collected && !dry.water_absorbed && !dry.renewal.probe && dry.death == DeathCause::Dehydrated,
            "sealed water became usable");
}

} // namespace antworld::worker_task
