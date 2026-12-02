#include "native_worker_steering.hpp"
#include "native_renewal_policy.hpp"
#include "wp6b_fixture.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <limits>
#include <numeric>
#include <ostream>

namespace antworld::native_steering {
namespace {
using wp6b::require;
constexpr std::size_t tail=256;
constexpr std::int64_t probe_ms=300000;
constexpr FoodMass added_food{600,300,12,0}; // ENGINEERING_FIXTURE. Equal stock in both conditions.
constexpr double max_step_m=.015;

struct Stop { SteeringReview review; };
struct Layout {
    ScheduledEvent leg;
    PositionM near, far;
    std::optional<PositionM> mirror;
};
struct Selection {
    SteeringReview review;
    SteeringStep selected;
    ScheduledId action;
};

std::optional<Layout> layout(const WorldRuntime& world, AntRef worker) {
    const auto ant=world.query_ant(worker);
    const auto f=world.query_forager(worker);
    if (!ant || !f || !f->trip_moves || !f->action.value || ant->carried_food.total_ug()) return {};
    const auto now=world.summary().now;
    const auto pending=world.pending_events();
    const auto leg=std::find_if(pending.begin(),pending.end(),[&](const auto& event) {return event.id==f->action;});
    if (leg==pending.end() || leg->kind!=ScheduledEvent::Kind::Move || leg->issued_at!=now ||
        leg->key.time.milliseconds-now.milliseconds<16 || leg->destination.y!=ant->position.y || ant->position.y<0)
        return {};
    const auto dx=leg->destination.x-ant->position.x, dz=leg->destination.z-ant->position.z;
    if (std::hypot(dx,dz)>max_step_m) return {};
    const auto surface=world.surface_snapshot().surface;
    const auto cell=surface.cell_size_m;
    const auto x=std::round((leg->destination.x-surface.origin_m.x)/cell)*cell+surface.origin_m.x;
    const auto z=std::round((leg->destination.z-surface.origin_m.z)/cell)*cell+surface.origin_m.z;
    const auto prefer=world.summary().seed%2 ? 1 : -1;
    const auto sources=world.food_sources();
    const auto free=[&](PositionM p) {
        return world.spatially_clear(p,p) && std::none_of(sources.begin(),sources.end(),[&](const auto& source) {
            return source.position.y>=0 && std::abs(source.position.x-p.x)<cell/2 && std::abs(source.position.z-p.z)<cell/2;
        });
    };
    std::optional<Layout> result;
    for (const auto side:{prefer,-prefer}) {
        const auto lateral=std::abs(dx)>std::abs(dz)
            ? PositionM{x,0,z+(dx>0 ? side : -side)*cell}
            : PositionM{x+(dz>0 ? -side : side)*cell,0,z};
        const auto far=PositionM{lateral.x<0 ? -.12 : .12,0,lateral.z<0 ? -.12 : .12};
        if (free(lateral) && free(far) && std::hypot(far.x-x,far.z-z)>3*cell &&
            world.spatially_clear(leg->destination,{lateral.x,leg->destination.y,lateral.z},
                                  world.geometry_snapshot().config.body_half_q)) {
            if (!result) result=Layout{*leg,lateral,far,{}};
            else result->mirror=lateral;
        }
    }
    return result;
}

CommandReceipt release(WorldRuntime& world,AntRef worker,const Layout& plan,PositionM where) {
    const auto limit=plan.leg.key.time;
    auto time=SimTime{std::midpoint(world.summary().now.milliseconds,limit.milliseconds)};
    while (time<limit) {
        world.advance_to(time);
        const auto mark=world.summary().execution_watermark;
        if (!mark || mark->time<time) {
            const auto cue=world.place_food({worker.world,{2,1},where,added_food});
            require(world.query_forager(worker)->action==plan.leg.id,"released cue interrupted an active native leg");
            return cue;
        }
        ++time.milliseconds;
    }
    throw std::logic_error("no input boundary within the native leg");
}

SteeringStep rule(const SteeringObservation& local) {
    auto best=-std::numeric_limits<float>::infinity();
    SteeringStep result{};
    for (unsigned i=0;i<local.relative.size();++i) {
        const auto step=static_cast<SteeringStep>(i);
        if (!local.allows(step)) continue;
        const auto& edge=local.relative[i];
        const auto score=16*edge.food+2*edge.remembered+3*edge.trail+!edge.visited-2*edge.predecessor+(i==0 ? .25F : 0.F);
        if (score>best) { best=score; result=step; }
    }
    return result;
}

// Reuse the masked optimizer. Its first four output slots denote relative
// edges here. The steering model envelope prevents renewal weight interchange.
native_renewal::Features features(const SteeringObservation& observation) {
    native_renewal::Features result{};
    for (unsigned i=0;i<observation.relative.size();++i) {
        const auto& edge=observation.relative[i];
        const auto j=i*6;
        result[j]=observation.allows(static_cast<SteeringStep>(i));
        result[j+1]=edge.food;
        result[j+2]=edge.trail;
        result[j+3]=edge.visited;
        result[j+4]=edge.predecessor;
        result[j+5]=edge.remembered;
    }
    return result;
}

SteeringStep reflected_step(const native_renewal::Policy& policy,const SteeringReview& review) {
    const auto& local=review.local;
    constexpr std::array<unsigned,4> mirror{0,3,2,1};
    SteeringObservation reflected{};
    for (unsigned i=0;i<mirror.size();++i) {
        reflected.relative[mirror[i]]=local.relative[i];
        if (local.allows(static_cast<SteeringStep>(i)))
            reflected.legal=static_cast<std::uint8_t>(reflected.legal|(1U<<mirror[i]));
    }
    const auto direct=policy.probabilities(features(local),local.legal);
    const auto other=policy.probabilities(features(reflected),reflected.legal);
    auto best=review.original;
    auto high=direct[static_cast<unsigned>(best)]+other[mirror[static_cast<unsigned>(best)]];
    for (unsigned i=0;i<mirror.size();++i) {
        const auto score=direct[i]+other[mirror[i]];
        if (score>high && local.allows(static_cast<SteeringStep>(i))) {
            high=score;
            best=static_cast<SteeringStep>(i);
        }
    }
    return best;
}

void position(std::ostream& out, PositionM p) {out << '[' << p.x << ',' << p.y << ',' << p.z << ']';}
void mass(std::ostream& out, FoodMass m) {out << '[' << m.carbs_ug << ',' << m.protein_ug << ',' << m.water_ug << ',' << m.other_ug << ']';}

const char* kind(FactKind fact) {
    switch (fact) {
    case FactKind::Moved: return "Moved";
    case FactKind::FoodPlaced: return "FoodPlaced";
    case FactKind::FoodCollected: return "FoodCollected";
    case FactKind::FoodDelivered: return "FoodDelivered";
    case FactKind::CargoIngested: return "CargoIngested";
    case FactKind::AntDied: return "AntDied";
    case FactKind::ActionRejected: return "ActionRejected";
    default: return nullptr;
    }
}

void authority_receipts(std::ostream& out, const WorldRuntime& world, AntRef worker, EventId cursor,
                        PositionM from, const CommandReceipt& source, std::vector<Selection>& decisions,
                        bool training) {
    const auto facts=world.events_after(cursor,world.summary().committed_events-cursor.value);
    std::uint64_t collected=0, delivered=0, cue_collected=0;
    std::int64_t first_collection=-1;
    for (const auto& f:facts) {
        if (f.actor!=worker.id) continue;
        if (f.kind==FactKind::FoodCollected) {
            if (!collected) first_collection=f.time.milliseconds;
            collected+=f.transferred.total_ug();
            if (f.resource==source.resource) cue_collected+=f.transferred.total_ug();
        }
        if (f.kind==FactKind::FoodDelivered) delivered+=f.transferred.total_ug();
        if (f.kind==FactKind::BiologicalObservation && f.observation.act==CareAct::Walk) {
            const auto match=std::find_if(decisions.begin(),decisions.end(),[&](const auto& step){
                return step.review.source==f.source;
            });
            if (match!=decisions.end()) match->action=f.observation.bout;
        }
    }
    out << ",\"collected_ug\":" << collected << ",\"new_source_ug\":" << cue_collected << ",\"delivered_ug\":" << delivered
        << ",\"first_collection_ms\":" << first_collection << ",\"alive\":" << std::boolalpha << world.query_ant(worker)->alive();
    out << ",\"reviews\":[";
    const char* comma="";
    for (const auto& step:decisions) {
        const auto& review=step.review;
        const auto result=std::find_if(facts.begin(),facts.end(),[&](const auto& f) {
            return f.actor==worker.id && f.source==step.action && (f.kind==FactKind::Moved || f.kind==FactKind::ActionRejected);
        });
        out << comma << "{\"time_ms\":" << review.time.milliseconds << ",\"source\":" << review.source.value
            << ",\"heading\":" << static_cast<unsigned>(review.heading) << ",\"position_m\":";
        position(out,review.position);
        out << ",\"legal\":" << static_cast<unsigned>(review.local.legal) << ",\"selected\":" << static_cast<unsigned>(step.selected)
            << ",\"original\":" << static_cast<unsigned>(review.original) << ",\"action\":" << step.action.value << ",\"move_fact\":"
            << (result!=facts.end() ? result->id.value : 0) << ",\"move_committed\":"
            << (result!=facts.end() && result->kind==FactKind::Moved) << ",\"cue_seen\":";
        const auto sensed=std::find_if(review.sensed_food.begin(),review.sensed_food.end(),[&](const auto& cue){
            return cue.resource==source.resource;
        });
        out << (sensed!=review.sensed_food.end()) << ",\"cue_direction\":"
            << (sensed!=review.sensed_food.end() && sensed->toward ? static_cast<int>(*sensed->toward) : -1);
        out << ",\"food\":[";
        for (unsigned i=0;i<review.local.relative.size();++i) out << (i ? "," : "") << review.local.relative[i].food;
        out << "]";
        if (training) {
            out << ",\"features\":[";
            const auto input=features(review.local);
            for (std::size_t i=0;i<input.size();++i) out << (i ? "," : "") << input[i];
            out << "]";
        }
        out << '}';
        comma=",";
    }
    out << ']';
    out << ",\"events\":[";
    comma="";
    for (const auto& f:facts) {
        if ((f.actor!=worker.id && f.id!=source.event) || !kind(f.kind)) continue;
        out << comma << "{\"id\":" << f.id.value << ",\"source\":" << f.source.value << ",\"time_ms\":" << f.time.milliseconds
            << ",\"kind\":\"" << kind(f.kind) << "\",\"position_m\":";
        position(out,f.position);
        out << ",\"resource\":" << f.resource.value << ",\"mass_ug\":";
        mass(out,f.transferred);
        const auto duration=static_cast<std::int64_t>(f.random_value>>32);
        const auto turn=static_cast<std::int64_t>(f.random_value&UINT64_C(0xffff));
        if (f.kind==FactKind::Moved) {
            out << ",\"from_m\":"; position(out,from);
            if (duration>0 && turn<=duration) {
                const auto begin=f.time.milliseconds-duration;
                out << ",\"start_ms\":" << begin << ",\"translate_ms\":" << begin+turn;
            }
            from=f.position;
        }
        out << '}';
        comma=",";
    }
    out << ']';
}
} // namespace

void prepare(WorldRuntime& world,AntRef worker,SimTime span,std::ostream& snapshot,std::ostream& report) {
    const auto begin=world.summary().now;
    const auto end=SimTime{begin.milliseconds+span.milliseconds};
    while (world.summary().now<end && world.query_ant(worker)->alive()) {
        const auto now=world.summary().now;
        const auto target=SimTime{std::min(now.milliseconds+probe_ms,end.milliseconds)};
        try {
            NativeSteering::advance(world,worker,target,[&](const SteeringReview& review)->std::optional<SteeringStep> {
                if (std::popcount(review.local.legal)>1 && world.query_forager(worker)->trip_moves &&
                    world.query_ant(worker)->position.y>=0) throw Stop{review};
                return {};
            });
        } catch (const Stop& boundary) {
            world.advance_to(boundary.review.time);
            const auto plan=layout(world,worker);
            if (!plan) continue;
            require(plan->leg.destination==boundary.review.native_destination,"prepared leg differs from native review");
            wp6b::check_ledgers(world);
            const auto bytes=world.resume_snapshot(tail);
            snapshot.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            require(static_cast<bool>(snapshot),"cannot write compact steering cut");
            report << "{\"status\":\"ENROLLED\",\"begin_ms\":" << world.summary().now.milliseconds
                << ",\"end_of_shared_leg_ms\":" << plan->leg.key.time.milliseconds << ",\"worker\":" << worker.id.value
                << ",\"shared_leg_action\":" << plan->leg.id.value << ",\"native_leg_m\":";
            position(report,plan->leg.destination);
            report << "}\n";
            return;
        }
    }
    report << "{\"status\":\"NO_NATIVE_STEERING_CUT\",\"reached_ms\":" << world.summary().now.milliseconds << "}\n";
}

void rollout(WorldRuntime& world,AntRef worker,SimTime horizon,std::string_view placement,std::string_view arm,
             std::istream* weights,std::uint64_t sample_seed,std::ostream& out) {
    const auto plan=layout(world,worker);
    require(plan.has_value(),"rollout requires a prepared native steering cut");
    const auto prefix=world.resume_snapshot(tail);
    const auto before=world.summary();
    const auto start=world.query_ant(worker)->position;
    const auto resources=world.food_sources();
    require(placement!="mirror" || plan->mirror.has_value(),"mirror site lacks physical clearance");
    const auto where=placement=="cue" ? plan->near : placement=="mirror" ? *plan->mirror : plan->far;
    const auto source=release(world,worker,*plan,where);
    const auto end=SimTime{source.applied_at.milliseconds+horizon.milliseconds};
    wp6b::check_ledgers(world);
    const auto after_place=world.resume_snapshot(tail);
    std::optional<native_renewal::Policy> model;
    if (weights) {
        std::string header;
        std::getline(*weights,header);
        require(header=="antworld-native-steering-weights-v1","invalid native steering model envelope");
        model.emplace(native_renewal::Policy::read(*weights));
    }
    Rng rng(sample_seed);
    std::vector<Selection> reviews;
    const bool restricted=arm=="cue-rule" || arm=="cue-mlp" || arm=="reflect-mlp";
    const auto fixed_choice=[&](const SteeringReview& review)->SteeringStep {
        if (restricted && std::none_of(review.local.relative.begin(),review.local.relative.end(),
                                      [](const auto& edge) { return edge.food>0; })) return review.original;
        if (arm=="reflect-mlp") return reflected_step(*model,review);
        if (model) return static_cast<SteeringStep>(model->choose(features(review.local),review.local.legal,
            arm=="sample" ? &rng : nullptr));
        return arm=="rule" || arm=="cue-rule" ? rule(review.local) : review.original;
    };
    NativeSteering::advance(world,worker,end,[&](const SteeringReview& review)->std::optional<SteeringStep> {
        require(reviews.size()<4096,"native steering review budget exceeded");
        const auto selected=arm=="probe" && reviews.empty() ? static_cast<SteeringStep>(sample_seed) : fixed_choice(review);
        reviews.push_back({review,selected,{}});
        return arm=="native" ? std::nullopt : std::optional{selected};
    });
    wp6b::check_ledgers(world);
    const auto final=world.snapshot();
    bool echo=false, atomic=false, restored=false;
    if (arm=="native") {
        WorldRuntime reference(worker.world,0);
        reference.restore_snapshot(prefix);
        require(release(reference,worker,*plan,where)==source,"cue transaction differs on restore");
        reference.advance_to(end);
        echo=reference.snapshot()==final && reference.resume_snapshot(tail)==world.resume_snapshot(tail);
        require(echo,"read-only steering attachment changed native continuation");
        if (!reviews.empty()) {
            reference.restore_snapshot(after_place);
            try {
                NativeSteering::advance(reference,worker,end,[](const SteeringReview&) {
                    return static_cast<SteeringStep>(255);
                });
            } catch(const std::invalid_argument&) {
                atomic=reference.resume_snapshot(tail)==after_place;
            }
            require(atomic,"ineligible steering did not roll back exactly");
        }
    } else if (arm!="sample" && arm!="probe") {
        WorldRuntime reference(worker.world,0);
        reference.restore_snapshot(after_place);
        const auto mid=SimTime{std::midpoint(source.applied_at.milliseconds,end.milliseconds)};
        NativeSteering::advance(reference,worker,mid,fixed_choice);
        reference.restore_snapshot(reference.resume_snapshot(tail));
        NativeSteering::advance(reference,worker,end,fixed_choice);
        restored=reference.snapshot()==final && reference.resume_snapshot(tail)==world.resume_snapshot(tail);
        require(restored,"fixed steering did not resume exactly");
    }
    out << std::boolalpha << std::setprecision(17) << "{\"world\":\"" << worker.world.str() << "\",\"worker\":" << worker.id.value
        << ",\"begin_ms\":" << before.now.milliseconds << ",\"end_ms\":" << end.milliseconds
        << ",\"cue_ms\":" << source.applied_at.milliseconds << ",\"cue_id\":" << source.resource.value
        << ",\"cue_fact\":" << source.event.value << ",\"shared_leg_end_ms\":" << plan->leg.key.time.milliseconds
        << ",\"shared_leg_action\":" << plan->leg.id.value << ",\"echo_exact\":" << echo
        << ",\"invalid_atomic\":" << atomic << ",\"restore_exact\":" << restored
        << ",\"ledgers_checked\":true,\"state\":\"" << std::hex << final.state_hash
        << "\",\"trace\":\"" << final.trace_hash << std::dec << "\",\"start_m\":";
    position(out,start);
    out << ",\"cue_m\":"; position(out,source.command.position);
    out << ",\"nest_m\":"; position(out,world.colonies().front().nest_position);
    out << ",\"initial_sources\":[";
    const char* comma="";
    for (const auto& stock:resources) {
        out << comma << "{\"id\":" << stock.id.value << ",\"position_m\":"; position(out,stock.position);
        out << ",\"mass_ug\":"; mass(out,stock.remaining); out << '}';
        comma=",";
    }
    out << ']';
    authority_receipts(out,world,worker,{before.committed_events},start,source,reviews,arm=="sample" || arm=="probe");
    out << "}\n";
}
} // namespace antworld::native_steering
