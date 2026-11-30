#include "worker_pilot_assay.hpp"

#include <algorithm>
#include <stdexcept>

namespace antworld::neural_worker {
namespace {
constexpr std::array<Cell,4> edges{{{0,1},{1,0},{0,-1},{-1,0}}};

void require(bool condition, const char* message) {
    if (!condition) throw std::logic_error(message);
}

bool open(const Case& input, Cell cell) {
    return cell.x>=0 && cell.z>=0 && static_cast<std::uint32_t>(cell.x)<input.surface.width &&
        static_cast<std::uint32_t>(cell.z)<input.surface.height &&
        std::find(input.blocked.begin(),input.blocked.end(),cell)==input.blocked.end();
}

FoodMass mixture(std::uint64_t amount) {
    return {amount/2,0,amount-amount/2,0};
}

Case fixture(Split split, std::string_view family, std::uint32_t index, std::uint64_t seed) {
    Case input{split,family,index,seed,{{0,0,0},9,9,.01},{},{1,4},{7,4},mixture(4*load_ug)};
    if (split==Split::Gate || split==Split::Control) {
        input.food={4,4};
        if (family=="blocked") for (int z=0;z<9;++z) input.blocked.push_back({3,z});
        if (family=="depleted") input.stock={};
        if (family=="short") input.stock=mixture(load_ug+load_ug/2);
        if (family=="energy") input.energy_nj=80000;
        return input;
    }

    Rng variation(seed^UINT64_C(0xd6f6f9bee6b5107c));
    const auto dice=[&](std::uint64_t n) { return static_cast<std::int32_t>(variation.next()%n); };
    const auto y=2+dice(5);
    input.depot={1,y};
    input.food={6+dice(2),2+dice(5)};
    input.stock=mixture(3*load_ug+static_cast<std::uint64_t>(dice(8))*40);
    if (family=="open") {
        input.food={3+dice(4),std::clamp(y-2+dice(5),0,8)};
    } else if (family=="offset-wall") {
        const auto gap=2+dice(5);
        for (int z=1;z<8;++z) if (z!=gap && z!=gap+1) input.blocked.push_back({4,z});
    } else if (family=="hook") {
        for (int z=2;z<7;++z) input.blocked.push_back({4,z});
        for (int x=2;x<4;++x) input.blocked.push_back({x,6});
    } else if (family=="gate") {
        const auto gap=1+dice(6);
        for (int z=0;z<9;++z) if (z!=gap && z!=gap+1) input.blocked.push_back({4,z});
    } else if (family=="staggered") {
        const auto lower=dice(3);
        for (int z=lower;z<lower+4;++z) input.blocked.push_back({3,z});
        for (int z=lower+3;z<lower+7;++z) input.blocked.push_back({5,z});
    } else if (family=="islands") {
        const auto offset=dice(2);
        for (int z=1+offset;z<=2+offset;++z)
            for (int x=3;x<=4;++x) input.blocked.push_back({x,z});
        for (int z=5+offset;z<=6+offset;++z)
            for (int x=4;x<=5;++x) input.blocked.push_back({x,z});
    } else throw std::invalid_argument("unknown worker pilot family");

    const auto flips=dice(8);
    const auto transform=[&](Cell cell) {
        if (flips&1) std::swap(cell.x,cell.z);
        if (flips&2) cell.x=8-cell.x;
        if (flips&4) cell.z=8-cell.z;
        return cell;
    };
    input.depot=transform(input.depot);
    input.food=transform(input.food);
    for (auto& cell:input.blocked) cell=transform(cell);
    input.surface.origin_m={.01*dice(9),0,-.01*dice(9)};
    return input;
}

std::uint64_t oracle_count(const Case& input) {
    const auto amount=input.stock.total_ug();
    return amount/load_ug+(amount%load_ug!=0);
}

void add(FoodMass& into, const FoodMass& mass) {
    into.carbs_ug+=mass.carbs_ug;
    into.protein_ug+=mass.protein_ug;
    into.water_ug+=mass.water_ug;
    into.other_ug+=mass.other_ug;
}

WorkerIntent movement(std::size_t side) {
    return static_cast<WorkerIntent>(static_cast<std::size_t>(WorkerIntent::Forward)+side);
}

WorkerIntent oracle_corridor(const WorkerPilot& env, const Case& input, const WorkerPilotRequest& request) {
    const auto& local=request.local;
    if (local.at_review) return WorkerIntent::Depart;
    if (local.allows(WorkerIntent::Collect)) return WorkerIntent::Collect;
    if (local.allows(WorkerIntent::Deliver)) return WorkerIntent::Deliver;
    const auto target=input.position(local.cargo_fraction>0 ? input.depot : input.food);
    const auto point=request.position;
    const auto heading=static_cast<unsigned>(env.world().query_forager(env.worker())->heading);
    const auto absolute=target.x>point.x ? 1U : 3U;
    return movement((absolute+4-heading)%4);
}

void budgets(const Case& input, const WorldRuntime& world, const Result& result, const WorldSnapshot& state) {
    auto through=state.food_ledger.available;
    add(through,state.food_ledger.carried);
    add(through,state.food_ledger.stored);
    require(through==input.stock && state.food_ledger.introduced==input.stock &&
            state.food_ledger.stored==result.stored,"source, cargo and depot ledger disagree");
    const auto physiology=world.nutrition_snapshot();
    require(physiology.introduced==physiology.accounted &&
            physiology.body_energy_nj+physiology.dissipated_energy_nj==physiology.energy_input_nj,
            "native nutrition or energy ledger disagrees");
}
} // namespace

PositionM Case::position(Cell cell) const {
    return {surface.origin_m.x+surface.cell_size_m*cell.x,surface.origin_m.y,
            surface.origin_m.z+surface.cell_size_m*cell.z};
}

std::vector<Case> cases(Split split) {
    std::vector<Case> result;
    const auto add_family=[&](std::string_view family,std::uint32_t count,std::uint64_t start) {
        for (std::uint32_t i=0;i<count;++i)
            result.push_back(fixture(split,family,static_cast<std::uint32_t>(result.size()),start+i));
    };
    switch (split) {
    case Split::Gate: add_family("corridor",1,11); break;
    case Split::Train:
        add_family("open",96,10000);
        add_family("offset-wall",96,11000);
        add_family("hook",96,12000);
        break;
    case Split::Development: add_family("gate",32,21000); break;
    case Split::Blind:
        add_family("staggered",36,30000);
        add_family("islands",36,31000);
        break;
    case Split::Control:
        add_family("blocked",6,40000);
        add_family("depleted",6,41000);
        add_family("short",6,42000);
        add_family("energy",6,43000);
        break;
    }
    return result;
}

Feasibility feasibility(const Case& input) {
    Feasibility result;
    if (!open(input,input.depot) || !open(input,input.food) || !input.stock.total_ug()) return result;
    const auto index=[&](Cell c) {
        return static_cast<std::size_t>(c.z)*input.surface.width+static_cast<std::size_t>(c.x);
    };
    std::vector<int> distances(static_cast<std::size_t>(input.surface.width)*input.surface.height,-1);
    std::vector<Cell> queue{input.depot};
    distances[index(input.depot)]=0;
    for (std::size_t i=0;i<queue.size() && distances[index(input.food)]<0;++i) {
        const auto at=queue[i];
        for (const auto delta:edges) {
            const Cell next{at.x+delta.x,at.z+delta.z};
            if (!open(input,next) || distances[index(next)]>=0) continue;
            distances[index(next)]=distances[index(at)]+1;
            queue.push_back(next);
        }
    }
    result.path_cells=distances[index(input.food)];
    if (result.path_cells<1 || result.path_cells>=32) return result;
    // Lower bound on the energy and time of an outing in this declared assay.
    const auto minimum_time=static_cast<std::uint64_t>(result.path_cells)*1300+700;
    result.load_count=std::min({oracle_count(input),input.energy_nj/(minimum_time*300),
        static_cast<std::uint64_t>(deadline.milliseconds)/minimum_time});
    return result;
}

WorkerPilot make_world(const Case& input, RuntimeLimits limits, SimTime review_interval) {
    WorldConfig config;
    config.continuous_spatial_motion=true;
    config.max_speed_m_per_s=.025;
    WorldRuntime world({UINT64_C(0x20264e5750),input.seed},input.seed,config,limits);
    EcologicalClosureConfig ecology;
    ecology.distance_clock=ecology.activity_cost=true;
    ecology.unloaded_m_per_s=.02;
    ecology.loaded_m_per_s=.0125;
    world.configure_ecological_closure(ecology);
    BehaviorConfig behavior;
    behavior.trails_enabled=false;
    behavior.sensing_radius_cells=2;
    behavior.route_capacity=32;
    behavior.step_duration={500};
    behavior.decision_delay={40};
    behavior.memory_lifetime=deadline;
    world.configure_surface(input.surface,input.blocked,behavior);
    SocialConfig social;
    social.decision_interval=review_interval;
    social.exchange_enabled=false;
    world.configure_social(social);
    const auto depot=input.position(input.depot);
    const auto colony=world.seed_colony(depot);
    const auto worker=world.seed_ant(colony,{depot,LifeStage::Adult,Caste::Worker,load_ug});
    if (input.stock.total_ug()) world.seed_food(input.position(input.food),input.stock);
    PhysiologyConfig physiology;
    physiology.energy_capacity_nj=250000000;
    physiology.hydration_capacity_ug=1000;
    physiology.basal_nj_per_ms=40;
    physiology.active_nj_per_ms=300;
    physiology.absorption_period={17000};
    world.enable_physiology(worker,{{},input.energy_nj,760,0},physiology);
    world.set_autonomy(worker);
    return WorkerPilot(std::move(world),worker,deadline);
}

WorkerIntent random_policy(const WorkerPilotObservation& local, Rng& rng) {
    std::array<WorkerIntent,worker_intent_count> choices{};
    std::size_t count=0;
    for (std::size_t i=0;i<choices.size();++i) {
        const auto intent=static_cast<WorkerIntent>(i);
        if (local.allows(intent)) choices[count++]=intent;
    }
    return choices[rng.next()%count];
}

WorkerIntent rule(const WorkerPilotObservation& local, Rng& rng) {
    for (const auto intent:{WorkerIntent::Depart,WorkerIntent::Collect,WorkerIntent::Deliver})
        if (local.allows(intent)) return intent;
    if (local.at_review) return WorkerIntent::Wait;
    if (local.cargo_fraction>0) {
        for (std::size_t i=0;i<4;++i)
            if (local.relative[i].home_trace && local.allows(movement(i))) return movement(i);
    } else {
        float strongest=0;
        auto direction=WorkerIntent::Wait;
        for (std::size_t i=0;i<4;++i) {
            if (local.relative[i].food>strongest && local.allows(movement(i))) {
                strongest=local.relative[i].food;
                direction=movement(i);
            }
        }
        if (direction!=WorkerIntent::Wait) return direction;
        for (std::size_t i=0;i<4;++i)
            if (local.relative[i].learned_route && local.allows(movement(i))) return movement(i);
    }
    std::array<unsigned,4> weights{};
    unsigned total=0;
    for (std::size_t i=0;i<4;++i) if (local.allows(movement(i))) {
        weights[i]=local.relative[i].visited ? 2U : 20U;
        if (!i) weights[i]+=10;
        total+=weights[i];
    }
    if (!total) return WorkerIntent::Wait;
    auto draw=rng.next()%total;
    for (std::size_t i=0;i<4;++i) {
        if (draw<weights[i]) return movement(i);
        draw-=weights[i];
    }
    throw std::logic_error("worker pilot local Rule weights disagree");
}

Result run(const Case& input, const Policy& policy, Ablation ablation,
           std::vector<Decision>* choices, std::vector<WorldEvent>* facts) {
    auto env=make_world(input);
    const auto& world=env.world();
    const auto actor=env.worker().id;
    Result result;
    EventId cursor;
    auto pending=env.next();
    Trip trip{};
    auto verify=[&](Decision* decision) {
        for (;;) {
            const auto batch=world.events_after(cursor,32);
            if (batch.empty()) return;
            for (const auto& f:batch) {
                cursor=f.id;
                if (facts) facts->push_back(f);
                if (f.actor!=actor) continue;
                if (decision && (f.kind==FactKind::Moved || f.kind==FactKind::FoodCollected ||
                    f.kind==FactKind::FoodDelivered || f.kind==FactKind::Rested || f.kind==FactKind::ActionRejected ||
                    f.kind==FactKind::AntDied)) decision->result_fact=f.id;
                if (f.kind==FactKind::BehaviorChanged && f.payload==static_cast<std::uint64_t>(IndividualBehavior::Forage)) {
                    require(decision && decision->intent==WorkerIntent::Depart && f.source==decision->request.source &&
                            !trip.launch.value,"trip started without a new policy departure");
                    trip.departure=f.source;
                    trip.launch=f.id;
                    decision->result_fact=f.id;
                } else if (f.kind==FactKind::Moved) {
                    require(trip.launch.value,"movement lacks a trip");
                    ++result.moves;
                    if (trip.collection.value) ++trip.loaded_moves;
                    else ++trip.outbound_moves;
                } else if (f.kind==FactKind::FoodCollected) {
                    require(decision && decision->intent==WorkerIntent::Collect && trip.outbound_moves &&
                            !trip.collection.value && f.transferred.total_ug() && f.resource.value,
                            "collection lacks paid outward movement or a positive source debit");
                    ++result.collects;
                    trip.collection=f.id;
                    trip.source=f.resource;
                    trip.collected_at=f.time;
                    trip.amount=f.transferred;
                    decision->collected_ug=f.transferred.total_ug();
                } else if (f.kind==FactKind::FoodDelivered) {
                    require(decision && decision->intent==WorkerIntent::Deliver && trip.collection.value &&
                            trip.loaded_moves && f.transferred==trip.amount,
                            "delivery lacks a matching collected and transported load");
                    trip.delivery=f.id;
                    trip.delivered_at=f.time;
                    result.trips.push_back(trip);
                    add(result.stored,f.transferred);
                    decision->delivered_ug=f.transferred.total_ug();
                    trip={};
                } else if (f.kind==FactKind::ActionRejected) {
                    ++result.rejects;
                    if (decision) decision->rejected=true;
                } else if (f.kind==FactKind::AntDied && decision) decision->died=true;
            }
        }
    };
    verify(nullptr);
    while (pending && result.trips.size()<3 && result.choices<max_choices) {
        auto local=pending->local;
        for (auto& direction:local.relative) {
            if (ablation==Ablation::FoodCue) direction.food=0;
            if (ablation==Ablation::Memory) direction.learned_route=false;
        }
        pending->local=local;
        Decision choice;
        choice.request=*pending;
        choice.intent=policy(local);
        if (facts) choice.energy_before_nj=world.query_physiology(env.worker())->dissipated_energy_nj;
        pending=env.step(choice.intent,3);
        verify(&choice);
        ++result.choices;
        if (choices) {
            const auto end=pending ? pending->time.milliseconds : world.summary().now.milliseconds;
            choice.elapsed_ms=end-choice.request.time.milliseconds;
            if (facts) choice.energy_after_nj=world.query_physiology(env.worker())->dissipated_energy_nj;
            choices->push_back(choice);
        }
    }
    const auto state=world.summary();
    const auto physiology=*world.query_physiology(env.worker());
    result.end_ms=state.now.milliseconds;
    result.fact_count=cursor.value;
    result.trace_hash=state.trace_hash;
    result.state_hash=state.state_hash;
    result.stock_exhausted=!state.food_ledger.available.total_ug();
    result.paid_energy_nj=physiology.dissipated_energy_nj;
    result.death=physiology.death_cause;
    result.terminal=result.trips.size()==3 ? "three" : result.death!=DeathCause::None ? "death" :
        result.choices==max_choices ? "choice-limit" : "time-limit";
    budgets(input,world,result,state);
    return result;
}

void validate_gate() {
    const auto input=cases(Split::Gate).front();
    require(feasibility(input).load_count>=3,"positive gate has no feasible route");
    auto reference=make_world(input);
    const auto first=reference.next();
    require(first && first->local.at_review && first->local.allows(WorkerIntent::Depart),"missing native departure wake");
    const auto before=reference.world().checkpoint();
    for (const auto invalid:{WorkerIntent::Deliver,static_cast<WorkerIntent>(255)}) {
        bool rejected=false;
        try { static_cast<void>(reference.step(invalid)); }
        catch (const std::invalid_argument&) { rejected=true; }
        require(rejected && reference.world().checkpoint()==before && reference.next()==first,
                "invalid intent mutated native authority or the pending decision");
    }
    RuntimeLimits limits;
    limits.committed_events=static_cast<std::size_t>(reference.world().summary().committed_events)+1;
    auto limited=make_world(input,limits);
    require(limited.next()==first,"transaction cap changed the pilot observation");
    bool failed=false;
    try { static_cast<void>(limited.step(WorkerIntent::Depart)); }
    catch (const std::length_error&) { failed=true; }
    require(failed && limited.world().checkpoint()==before && limited.next()==first,
            "failed pilot authority transaction changed checkpoint or pending decision");

    auto next=reference.step(WorkerIntent::Depart);
    next=reference.step(oracle_corridor(reference,input,*next));
    const auto saved=reference.snapshot();
    WorkerPilot resumed(saved);
    require(next==resumed.next(),"restoration changed the pending sensor boundary");
    while (next) {
        const auto intent=oracle_corridor(reference,input,*next);
        next=reference.step(intent,3);
        require(next==resumed.step(intent,3),"resumed decision differs");
    }
    require(reference.world().surface_snapshot().counters.deliveries==3 &&
            reference.world().checkpoint()==resumed.world().checkpoint() &&
            reference.world().committed_events()==resumed.world().committed_events(),
            "scripted physical score or exact continuation differs");
    const auto reference_facts=reference.world().committed_events();
    const auto original=std::find_if(reference_facts.begin(),reference_facts.end(),
        [](const auto& f){return f.kind==FactKind::FoodDelivered;});
    const SimTime coincident_interval{original->time.milliseconds-first->time.milliseconds};
    auto coincident=make_world(input,{},coincident_interval);
    auto same_tick=coincident.next();
    while (same_tick) same_tick=coincident.step(oracle_corridor(coincident,input,*same_tick),1);
    const auto delivered=coincident.world().summary().now;
    require(coincident.world().surface_snapshot().counters.deliveries==1 &&
            delivered.milliseconds==2*coincident_interval.milliseconds,
            "same-tick test did not reach its paid delivery");
    const auto later_review=coincident.next();
    require(later_review && later_review->local.at_review && later_review->time.milliseconds==delivered.milliseconds+1,
            "same-tick review exposed a choice before the delivery could commit");

    Rng rng(input.seed);
    std::vector<Decision> decisions;
    const auto auto_rounds=run(input,[&](const auto& local){return rule(local,rng);},Ablation::None,&decisions);
    require(auto_rounds.trips.size()==3 && auto_rounds.rejects==0,"same-interface rule did not pay for three trips");
    require(std::count_if(decisions.begin(),decisions.end(),[](const Decision& d){return d.intent==WorkerIntent::Depart;})==3,
            "repeated trips lack three independent departures");
    rng=Rng(input.seed);
    const auto rerun=run(input,[&](const auto& local){return rule(local,rng);});
    require(auto_rounds.state_hash==rerun.state_hash && auto_rounds.trace_hash==rerun.trace_hash,"seed reset is not exact");

    auto far=input;
    far.food={7,6};
    auto other=far;
    other.food={7,1};
    other.stock=mixture(910);
    auto one=make_world(far);
    auto two=make_world(other);
    require(one.next()==two.next(),"unseen stock leaked at review");
    auto a=one.step(WorkerIntent::Depart);
    auto b=two.step(WorkerIntent::Depart);
    for (int i=0;i<3;++i) {
        require(a==b && a && !a->local.at_food &&
                std::none_of(a->local.relative.begin(),a->local.relative.end(),[](auto d){return d.food>0;}),
                "unseen source location leaked");
        const auto probe=rule(a->local,rng);
        a=one.step(probe);
        b=two.step(probe);
    }

    for (const auto& negative:cases(Split::Control)) {
        const auto built=feasibility(negative);
        rng=Rng(negative.seed);
        const auto trial=run(negative,[&](const auto& local){return rule(local,rng);});
        require(trial.trips.size()<=built.load_count,"policy exceeded physical feasibility");
        if (negative.family=="energy") require(trial.death==DeathCause::EnergyDepleted,"energy control did not die");
        if (negative.family=="short") require(trial.trips.size()==2 && trial.trips.back().amount.total_ug()==load_ug/2 &&
            trial.stock_exhausted,"finite source did not pay only a partial last load");
    }
}

std::string_view intent_name(WorkerIntent intent) {
    constexpr std::array<std::string_view,worker_intent_count> names{"wait","depart","forward","right","back","left","collect","deliver"};
    return names.at(static_cast<std::size_t>(intent));
}

std::string_view split_name(Split split) {
    constexpr std::array<std::string_view,5> names{"gate","train","development","blind","control"};
    return names.at(static_cast<std::size_t>(split));
}
} // namespace antworld::neural_worker
