#include "native_worker_renewal.hpp"
#include "native_renewal_policy.hpp"
#include "wp6b_fixture.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <istream>
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <utility>

namespace antworld::native_renewal {
namespace {
using wp6b::require;
using Intent=NativeWorkerIntent;
constexpr std::int64_t observation_ms=900000;
constexpr std::uint64_t history_batch=100000;
constexpr std::size_t history_tail=2048;
constexpr std::size_t witness_limit=12;
constexpr std::size_t linked_witness_limit=6;
constexpr std::size_t depot_leg_limit=64;
constexpr std::size_t episode_experience_limit=512;
constexpr std::int64_t rewind_span_ms=3600000;

WorldRuntime restore(std::span<const std::uint8_t> compact, AntRef worker) {
    RuntimeLimits limits;
    limits.committed_events=1000000;
    auto world=WorldRuntime(worker.world,0,{},limits);
    world.restore_snapshot(compact);
    require(world.summary().world==worker.world,"renewal world identity differs from the cut");
    return world;
}

struct ResourceDebit { ResourceId source; std::uint64_t water_ug{}; EventId fact; };
struct NutritionChoice { NativeWorkerRequest request; Intent action; };
struct DepotLeg { ScheduledId bout, completion; EventId selected, completed; SimTime completed_at; };
struct DrinkLineage { NutritionChoice choice; EntityId target; std::vector<DepotLeg> legs; };
struct WaterWitness {
    NativeWorkerWaterPayment payment;
    EventId source_debit, intake, uptake;
    std::uint64_t absorbed_ug{};
    NativeWorkerWaterReading after;
    std::optional<NutritionChoice> choice;
    std::vector<DepotLeg> depot_legs;
};
struct BroodWitness { WorldEvent fact; EntityId larva; ScheduledId choice_scheduled; };
struct CareLineage { ScheduledId choice_scheduled, bout; EntityId target; };
struct Rewind { NativeWorkerRequest request; std::vector<std::uint8_t> compact; };
enum class RelayReview : std::size_t { Joint, Drink, Brood, DrinkAfterBrood, BroodAfterRecovery, Count };
constexpr std::array relay_review_names{"joint","drink","brood","drink-after-brood","brood-after-recovery"};

struct ProvisionAudit {
    std::array<std::size_t,3> counts{};
    std::vector<NutritionChoice> samples;

    void observe(const NativeWorkerRequest& request,Intent selected,bool recovered) {
        require(request.local.provision_review.has_value(),"unmeasured native provision review");
        constexpr std::size_t limit=32;
        const auto category=request.local.provision_review->own_deficit_ug ? 0U : recovered ? 2U : 1U;
        if (counts[category]++<limit) samples.push_back({request,selected});
    }

    void report(std::ostream& out) const {
        out << "{\"request_counts\":[" << counts[0] << ',' << counts[1] << ',' << counts[2]
            << "],\"requests\":[";
        const char* comma="";
        for (const auto& [request,selected]:samples) {
            const auto& local=request.local;
            const auto& review=*local.provision_review;
            out << comma << "{\"time_ms\":" << request.time.milliseconds << ",\"scheduled\":" << request.source.value
                << ",\"legal\":" << static_cast<unsigned>(local.legal) << ",\"contact_ready\":"
                << static_cast<unsigned>(local.contact_ready) << ",\"native\":" << static_cast<unsigned>(request.native_rule)
                << ",\"selected\":" << static_cast<unsigned>(selected)
                << ",\"blocked\":" << static_cast<unsigned>(review.blocked)
                << ",\"body_water_ug\":" << review.body_water_ug << ",\"own_deficit_ug\":" << review.own_deficit_ug
                << ",\"crop_ug\":[" << review.crop.carbs_ug << ',' << review.crop.protein_ug << ',' << review.crop.water_ug
                << ',' << review.crop.other_ug << "],\"wick_contact\":" << review.wick_contact
                << ",\"wick_approach\":" << review.wick_approach << ",\"brood_examined\":" << review.brood_examined;
            if (review.brood_examined) out << ",\"visible_unlocked_brood\":" << review.visible_unlocked_brood
                << ",\"payable_brood\":" << local.payable_brood << ",\"reachable_brood\":" << local.reachable_brood;
            out << '}';
            comma=",";
        }
        out << "]}";
    }
};

struct RewindCandidates {
    SimTime deadline;
    std::optional<Rewind> first, joint;
    const std::filesystem::path* relay_folder{};
    bool switching{};
    std::array<std::uint64_t,static_cast<std::size_t>(RelayReview::Count)> opportunities{};
    std::array<std::vector<Rewind>,static_cast<std::size_t>(RelayReview::Count)> relay;

    void observe(const NativeWorkerSession& session,const NativeWorkerRequest& request,bool recovered,bool fed) {
        const auto& local=request.local;
        const bool own=local.local_water_deficit>0 && local.allows(Intent::Drink);
        const bool brood=local.reachable_brood && local.allows(Intent::BroodCare);
        if (!first) first=Rewind{request,session.world().resume_snapshot(history_tail)};
        if (own && brood && !joint) joint=Rewind{request,session.world().resume_snapshot(history_tail)};
        if (!relay_folder) return;
        const auto kind=own && brood ? RelayReview::Joint : own
            ? (switching && fed ? RelayReview::DrinkAfterBrood : RelayReview::Drink)
            : (switching && recovered ? RelayReview::BroodAfterRecovery : RelayReview::Brood);
        const auto category=static_cast<std::size_t>(kind);
        ++opportunities[category];
        auto& captured=relay[category];
        if (captured.size()<2) captured.push_back({request,session.world().resume_snapshot(history_tail)});
    }
};

struct Evidence {
    AntRef worker;
    EventId cursor;
    std::map<EntityId,LifeStage> stages;
    std::set<ResourceId> dedicated_water;
    std::map<ResourceId,std::uint64_t> world_water_debit;
    std::optional<ResourceDebit> carried;
    std::uint64_t carried_water_ug{};
    std::optional<WaterWitness> pending;
    NativeWorkerWaterReading last;
    std::optional<SimTime> first_need, first_recovery, second_recovery, first_qualifying_brood;
    std::uint64_t direct{}, cargo{}, actual_wick_need{}, actual_cargo_need{}, mixed_water_in_need{}, missing_debit{};
    std::uint64_t recoveries{}, paid_brood{}, positive_adult_gifts{}, larval_water_only{}, rejected{}, deaths{};
    std::uint64_t own_thirst_observations{}, min_body_water_ug{};
    std::optional<MealAccess> first_thirst_access;
    std::optional<PositionM> first_thirst_position;
    std::optional<DeathCause> death;
    std::uint64_t payable_brood_reviews{}, drink_reviews{}, brood_reviews{}, drink_choice_reviews{}, brood_choice_reviews{};
    std::uint64_t independent_choices{}, joint_reviews{};
    bool brood_between_recoveries{};
    std::array<std::uint64_t,native_worker_intent_count> selected{};
    std::vector<WaterWitness> water_examples;
    std::vector<BroodWitness> brood_examples;
    std::vector<NutritionChoice> choice_examples;
    std::array<std::optional<NutritionChoice>,2*witness_limit> recent_nutrition_choices{};
    std::array<std::size_t,native_worker_intent_count> retained_linked_choices{};
    std::size_t next_nutrition_choice{};
    std::optional<CareLineage> feeding_lineage;
    std::optional<BroodWitness> awaiting_care_completion;
    std::optional<DrinkLineage> drink_lineage;

    Evidence(AntRef ref, const NativeWorkerSession& session)
        : worker(ref), cursor{session.world().summary().committed_events}, last(session.water_reading()),
          min_body_water_ug(last.body_water_ug) {
        for (const auto& ant:session.world().ant_states()) stages.emplace(ant.id,ant.stage);
        carried_water_ug=session.world().query_ant(ref).value().carried_food.water_ug;
        for (const auto& source:session.world().food_sources())
            if (source.initial.water_ug && source.initial.water_ug==source.initial.total_ug()) dedicated_water.insert(source.id);
        if (last.own_deficit_ug) first_need=last.time;
    }

    void choice(const NativeWorkerRequest& request, Intent action) {
        drink_lineage.reset();
        const auto& local=request.local;
        const bool drink=local.allows(Intent::Drink) && local.local_water_deficit>0;
        const bool brood=local.allows(Intent::BroodCare) && local.reachable_brood!=0;
        const bool competition=std::popcount(local.legal)>1;
        drink_reviews+=drink;
        brood_reviews+=brood;
        drink_choice_reviews+=drink && competition;
        brood_choice_reviews+=brood && competition;
        joint_reviews+=drink && brood;
        independent_choices+=(drink || brood) && competition;
        payable_brood_reviews+=local.payable_brood!=0;
        if (competition && ((brood && action==Intent::BroodCare) || (drink && action==Intent::Drink))) {
            recent_nutrition_choices[next_nutrition_choice]=NutritionChoice{request,action};
            next_nutrition_choice=(next_nutrition_choice+1)%recent_nutrition_choices.size();
        }
        if ((drink || brood) && choice_examples.size()<witness_limit) choice_examples.push_back({request,action});
        ++selected.at(static_cast<std::size_t>(action));
    }

    void water(const WorldEvent& fact, std::span<const NativeWorkerWaterPayment> payments, std::size_t& used) {
        const bool wick=fact.kind==FactKind::WorkerWaterIngested;
        if (!fact.transferred.water_ug) return;
        if (!wick) {
            require(fact.transferred.water_ug<=carried_water_ug,"crop credit exceeds native carried water");
            carried_water_ug-=fact.transferred.water_ug;
        }
        if (!fact.resource.value) {
            if (!wick) carried.reset();
            return;
        }
        require(used<payments.size(),"authority fact has no attached pre-payment state");
        const auto& payment=payments[used++];
        require(payment.source==fact.source && payment.resource==fact.resource && payment.wick==wick &&
                payment.dose_ug==fact.transferred.water_ug && payment.before.time==fact.time,
                "pre-payment state was not linked to the exact committed water fact");
        std::optional<DrinkLineage> paid_route;
        if (wick && fact.source.value && drink_lineage && fact.source==drink_lineage->legs.back().completion &&
            fact.time==drink_lineage->legs.back().completed_at)
            paid_route=std::exchange(drink_lineage,std::nullopt);
        if (wick) ++direct;
        else ++cargo;
        EventId debit;
        if (wick) debit=fact.id;
        else if (carried && carried->source==fact.resource && carried->water_ug>=payment.dose_ug) {
            debit=carried->fact;
            carried->water_ug-=payment.dose_ug;
        } else ++missing_debit;
        if (!payment.before.own_deficit_ug) return;
        if (!first_need) first_need=payment.before.time;
        if (wick) ++actual_wick_need;
        else ++actual_cargo_need;
        if (!dedicated_water.contains(payment.resource)) {
            ++mixed_water_in_need;
            return;
        }
        if (debit.value && !pending && (!first_recovery || payment.before.time>last_recovery_)) {
            pending=WaterWitness{payment,debit,fact.id,{},{},{},{},{}};
            const auto known=recent_choice(payment.source,Intent::Drink);
            if (known && known->request.time==fact.time) pending->choice=*known;
            else if (paid_route) {
                pending->choice=paid_route->choice;
                pending->depot_legs=std::move(paid_route->legs);
            }
        }
    }

    const NutritionChoice* recent_choice(ScheduledId source, Intent intent) const {
        const auto choice=std::find_if(recent_nutrition_choices.begin(),recent_nutrition_choices.end(),[&](const auto& known) {
            return known && known->request.source==source && known->action==intent;
        });
        return choice==recent_nutrition_choices.end() ? nullptr : &choice->value();
    }

    void keep_linked_choice(const NutritionChoice& known) {
        if (std::any_of(choice_examples.begin(),choice_examples.end(),
            [&](const auto& choice) {return choice.request.source==known.request.source;})) return;
        auto& count=retained_linked_choices.at(static_cast<std::size_t>(known.action));
        if (count<linked_witness_limit) {
            choice_examples.push_back(known);
            ++count;
        }
    }

    void observe_depot(const WorldEvent& event) {
        const auto& observation=event.observation;
        if (observation.phase==ObservationPhase::Selected) {
            if (observation.act==CareAct::DepotApproach && event.outcome==Outcome::Success && event.source.value &&
                observation.bout.value>event.source.value) {
                const DepotLeg leg{observation.bout,{},event.id,{},{}};
                const auto known=recent_choice(event.source,Intent::Drink);
                if (known && known->request.time==event.time) {
                    drink_lineage=DrinkLineage{*known,observation.target,{leg}};
                    return;
                }
                if (drink_lineage && drink_lineage->target==observation.target &&
                    drink_lineage->legs.size()<depot_leg_limit &&
                    drink_lineage->legs.back().completion==event.source && drink_lineage->legs.back().completed_at==event.time) {
                    drink_lineage->legs.push_back(leg);
                    return;
                }
            }
            drink_lineage.reset();
            return;
        }
        if (!drink_lineage || observation.act!=CareAct::DepotApproach || observation.target!=drink_lineage->target ||
            observation.bout!=drink_lineage->legs.back().bout) return;
        auto& leg=drink_lineage->legs.back();
        if (observation.phase==ObservationPhase::Completed && event.outcome==Outcome::Success &&
            event.source.value>leg.bout.value && !leg.completion.value) {
            leg.completion=event.source;
            leg.completed=event.id;
            leg.completed_at=event.time;
        } else if (observation.phase==ObservationPhase::Interrupted) {
            // DepotApproach retires the successful bout before a draw or another leg.
            if (!leg.completion.value || event.outcome!=Outcome::Success || event.source!=leg.bout || event.time!=leg.completed_at)
                drink_lineage.reset();
        }
    }

    void observe_care(const WorldEvent& event) {
        observe_depot(event);
        const auto& observation=event.observation;
        if (observation.phase==ObservationPhase::Selected && observation.act==CareAct::FeedBrood &&
            event.source.value && observation.bout.value && observation.target.value &&
            recent_choice(event.source,Intent::BroodCare)) {
            feeding_lineage=CareLineage{event.source,observation.bout,observation.target};
            awaiting_care_completion.reset();
        }
        if (!feeding_lineage || observation.bout!=feeding_lineage->bout || observation.target!=feeding_lineage->target ||
            (observation.phase!=ObservationPhase::Completed && observation.phase!=ObservationPhase::Interrupted)) return;
        if (observation.phase==ObservationPhase::Completed && observation.act==CareAct::FeedBrood &&
            awaiting_care_completion && awaiting_care_completion->fact.source==event.source &&
            awaiting_care_completion->fact.transferred==event.transferred) {
            auto linked=*awaiting_care_completion;
            linked.choice_scheduled=feeding_lineage->choice_scheduled;
            const auto previous=std::find_if(brood_examples.begin(),brood_examples.end(),[&](const auto& candidate) {
                return candidate.fact.id==linked.fact.id;
            });
            if (previous!=brood_examples.end()) *previous=linked;
            else if (brood_examples.size()<witness_limit+linked_witness_limit) brood_examples.push_back(linked);
            if (const auto chosen=recent_choice(linked.choice_scheduled,Intent::BroodCare)) keep_linked_choice(*chosen);
        }
        feeding_lineage.reset();
        awaiting_care_completion.reset();
    }

    void record(const WorldEvent& event, std::span<const NativeWorkerWaterPayment> payments, std::size_t& used) {
        if ((event.kind==FactKind::FoodCollected || event.kind==FactKind::WorkerWaterIngested ||
             event.kind==FactKind::FoundressWaterIngested) && event.transferred.water_ug && event.resource.value)
            world_water_debit[event.resource]+=event.transferred.water_ug;
        if (event.kind==FactKind::AntBorn || event.kind==FactKind::StageChanged || event.kind==FactKind::AntSeeded)
            stages[event.actor]=event.stage;
        else if (event.kind==FactKind::AntDied) stages[event.actor]=LifeStage::Dead;
        if (event.actor!=worker.id) return;
        switch (event.kind) {
        case FactKind::FoodCollected: {
            if (event.transferred.water_ug) {
                carried=carried_water_ug ? std::nullopt :
                    std::optional<ResourceDebit>(ResourceDebit{event.resource,event.transferred.water_ug,event.id});
                carried_water_ug+=event.transferred.water_ug;
            }
            break;
        }
        case FactKind::FoodDelivered:
            carried.reset();
            carried_water_ug=0;
            break;
        case FactKind::WorkerWaterIngested: case FactKind::CargoIngested:
            water(event,payments,used);
            break;
        case FactKind::PhysiologyUpdated: case FactKind::FoundingBoundaryUptake:
            if (pending && !pending->uptake.value && event.transferred.water_ug && event.id>pending->intake) {
                pending->uptake=event.id;
                pending->absorbed_ug=event.transferred.water_ug;
            }
            break;
        case FactKind::NutritionTransferred: case FactKind::FoundingRation: {
            const auto id=related_individual(event);
            const auto target=stages.find(id);
            const bool larva=target!=stages.end() && target->second==LifeStage::Larva;
            const bool substantial=event.transferred.carbs_ug || event.transferred.protein_ug ||
                (event.kind==FactKind::FoundingRation && event.random_value);
            if (larva && substantial) {
                ++paid_brood;
                if (first_recovery && event.time>*first_recovery) {
                    if (!first_qualifying_brood) first_qualifying_brood=event.time;
                    if (!second_recovery) brood_between_recoveries=true;
                }
                const BroodWitness witness{event,id,{}};
                if (brood_examples.size()<witness_limit) brood_examples.push_back(witness);
                if (feeding_lineage && event.source.value && feeding_lineage->target==id)
                    awaiting_care_completion=witness;
            } else if (larva && event.transferred.water_ug) ++larval_water_only;
            else if (target!=stages.end() && target->second==LifeStage::Adult && substantial) ++positive_adult_gifts;
            break;
        }
        case FactKind::BiologicalObservation: observe_care(event); break;
        case FactKind::ActionRejected: ++rejected; break;
        case FactKind::AntDied:
            ++deaths;
            death=static_cast<DeathCause>(event.payload);
            drink_lineage.reset();
            break;
        default: break;
        }
    }

    void collect(NativeWorkerSession& session) {
        const auto payments=session.take_water_payments();
        std::size_t used=0;
        const auto tip=session.world().summary().committed_events;
        while (cursor.value<tip) {
            const auto facts=session.world().events_after(cursor,512);
            require(!facts.empty(),"unavailable renewal facts");
            for (const auto& event:facts) {
                require(event.id.value==cursor.value+1,"missing event inside renewal evidence window");
                cursor=event.id;
                record(event,payments,used);
            }
        }
        require(used==payments.size(),"uncommitted water observation escaped a Core probe");
        last=session.water_reading();
        if (!deaths && last.own_deficit_ug) {
            ++own_thirst_observations;
            if (!first_need) first_need=last.time;
            if (!first_thirst_position) {
                first_thirst_position=session.world().query_ant(worker).value().position;
                first_thirst_access=session.world().query_meal_access(worker,false,true);
            }
        }
        min_body_water_ug=std::min(min_body_water_ug,last.body_water_ug);
        if (pending && (deaths || last.time.milliseconds-pending->payment.before.time.milliseconds>86400000)) pending.reset();
        if (pending && pending->uptake.value && !last.own_deficit_ug && last.body_water_ug>pending->payment.before.body_water_ug) {
            ++recoveries;
            last_recovery_=last.time;
            if (recoveries==1) first_recovery=last.time;
            if (recoveries==2) second_recovery=last.time;
            pending->after=last;
            if (water_examples.size()<witness_limit) water_examples.push_back(*pending);
            else if (water_examples.size()<witness_limit+linked_witness_limit && pending->choice)
                water_examples.push_back(*pending);
            if (pending->choice) keep_linked_choice(*pending->choice);
            pending.reset();
        }
    }

    [[nodiscard]] bool complete() const {
        return second_recovery.has_value() && first_qualifying_brood.has_value();
    }

private:
    SimTime last_recovery_{};
};

Intent explicit_rule(const NativeWorkerObservation& local) {
    if (local.local_water_deficit>0 && local.allows(Intent::Drink)) return Intent::Drink;
    if (local.own_hunger && local.allows(Intent::Eat)) return Intent::Eat;
    if (local.payable_brood && local.allows(Intent::BroodCare)) return Intent::BroodCare;
    constexpr std::array intentions{Intent::Exchange,Intent::Forage,Intent::BroodCare,Intent::Eat,
                                    Intent::Drink,Intent::Excavate,Intent::Rest};
    for (const auto intent:intentions) if (local.allows(intent)) return intent;
    throw std::logic_error("no payable renewal intent");
}

bool meaningful(const NativeWorkerObservation& local) {
    return std::popcount(local.legal)>1 &&
        ((local.local_water_deficit>0 && local.allows(Intent::Drink)) ||
         (local.reachable_brood && local.allows(Intent::BroodCare)));
}

Features features(const NativeWorkerObservation& local, std::optional<Intent> previous) {
    Features input{local.energy,local.water,local.crop_carbs,local.crop_protein,local.crop_water,
        local.local_water_deficit,static_cast<double>(local.own_hunger),static_cast<double>(local.depot_contact),
        static_cast<double>(local.low_local_pantry),static_cast<double>(local.local_exchange),static_cast<double>(local.local_shortfall),
        static_cast<double>(std::min(local.local_contacts,std::size_t{8}))/8.0,
        static_cast<double>(std::min(local.payable_brood,8U))/8.0,static_cast<double>(std::min(local.reachable_brood,8U))/8.0,
        static_cast<double>(std::min(local.contact_brood,8U))/8.0};
    for (std::size_t i=0;i<native_worker_intent_count;++i) {
        input[15+i]=local.allows(static_cast<Intent>(i)) ? 1.0 : 0.0;
        input[22+i]=(local.contact_ready & (1U<<i)) ? 1.0 : 0.0;
    }
    input[29]=previous.has_value() ? 1.0 : 0.0;
    input[30]=previous==Intent::Drink ? 1.0 : 0.0;
    input[31]=previous==Intent::BroodCare ? 1.0 : 0.0;
    return input;
}

double reward(const Evidence& evidence) {
    return 2.0*static_cast<double>(std::min(evidence.recoveries,UINT64_C(2)))+
        (evidence.first_qualifying_brood ? 3.0 : 0.0)+(evidence.complete() ? 4.0 : 0.0)-
        (evidence.deaths ? 2.0 : 0.0)-0.01*static_cast<double>(std::min(evidence.rejected,UINT64_C(40)));
}

void ordinary(WorldRuntime& world, SimTime end) {
    auto now=world.summary().now;
    while (now<end) {
        now.milliseconds+=std::min(observation_ms,end.milliseconds-now.milliseconds);
        world.advance_to(now);
        if (world.summary().committed_events-world.first_history_cursor()>history_batch)
            world.restore_snapshot(world.resume_snapshot(history_tail));
    }
}

template <typename Pick>
void continue_rollout(NativeWorkerSession& session, Evidence& evidence, SimTime end, Pick&& pick,
                      RewindCandidates* capture=nullptr, ProvisionAudit* audit=nullptr) {
    auto now=session.world().summary().now;
    while (now<end) {
        now.milliseconds+=std::min(observation_ms,end.milliseconds-now.milliseconds);
        while (const auto request=session.next(now)) {
            evidence.collect(session);
            if (capture && request->time<capture->deadline && meaningful(request->local))
                capture->observe(session,*request,evidence.recoveries!=0,evidence.paid_brood!=0);
            const auto action=pick(*request,evidence);
            if (audit) audit->observe(*request,action,evidence.recoveries!=0);
            session.respond(action);
            evidence.choice(*request,action);
            evidence.collect(session);
        }
        evidence.collect(session);
        if (session.world().summary().committed_events-session.world().first_history_cursor()>history_batch)
            session.trim_history(history_tail);
    }
}

template <typename Pick>
Evidence rollout(NativeWorkerSession& session, AntRef worker, SimTime end, Pick&& pick) {
    Evidence evidence(worker,session);
    continue_rollout(session,evidence,end,std::forward<Pick>(pick));
    wp6b::check_ledgers(session.world());
    return evidence;
}

void report(std::ostream& out, const WorldRuntime& world, const Evidence& evidence) {
    const auto state=world.snapshot();
    const auto body=world.query_physiology(evidence.worker).value();
    out << "{\"state\":\"" << hex64(state.state_hash) << "\",\"trace\":\"" << hex64(state.trace_hash)
        << "\",\"final_cursor\":" << state.committed_events << ",\"complete\":" << evidence.complete()
        << ",\"recoveries\":" << evidence.recoveries << ",\"paid_brood\":" << evidence.paid_brood
        << ",\"brood_between_recoveries\":" << (evidence.second_recovery.has_value() && evidence.brood_between_recoveries)
        << ",\"adult_gifts\":" << evidence.positive_adult_gifts << ",\"larval_water_only\":" << evidence.larval_water_only
        << ",\"direct_draws\":" << evidence.direct << ",\"cargo_draws\":" << evidence.cargo
        << ",\"wick_draws_in_own_need\":" << evidence.actual_wick_need << ",\"cargo_draws_in_own_need\":" << evidence.actual_cargo_need
        << ",\"mixed_water_in_need\":" << evidence.mixed_water_in_need << ",\"cargo_debit_unknown\":" << evidence.missing_debit
        << ",\"qualifying_brood\":" << evidence.first_qualifying_brood.has_value() << ",\"min_body_water_ug\":" << evidence.min_body_water_ug
        << ",\"final_body_water_ug\":" << evidence.last.body_water_ug << ",\"final_body_energy_nj\":" << body.body_energy_nj
        << ",\"thirst_observations\":" << evidence.own_thirst_observations
        << ",\"owned_drink_reviews\":" << evidence.drink_reviews << ",\"payable_brood_reviews\":" << evidence.payable_brood_reviews
        << ",\"brood_reviews\":" << evidence.brood_reviews << ",\"renewal_choices\":" << evidence.independent_choices
        << ",\"drink_choice_reviews\":" << evidence.drink_choice_reviews << ",\"brood_choice_reviews\":" << evidence.brood_choice_reviews
        << ",\"drink_brood_reviews\":" << evidence.joint_reviews << ",\"rejected\":" << evidence.rejected
        << ",\"deaths\":" << evidence.deaths;
    if (evidence.death) out << ",\"death_cause\":" << static_cast<unsigned>(*evidence.death);
    if (evidence.first_need) out << ",\"first_thirst_ms\":" << evidence.first_need->milliseconds;
    if (evidence.first_thirst_position) {
        const auto p=*evidence.first_thirst_position;
        out << ",\"first_sampled_thirst_position_m\":[" << p.x << ',' << p.y << ',' << p.z << ']';
    }
    if (evidence.first_thirst_access) {
        const auto& access=*evidence.first_thirst_access;
        out << ",\"first_sampled_thirst_access\":{\"sensed_wick\":" << access.wick << ",\"at_wick\":" << access.at_wick
            << ",\"wick_route_step\":" << access.wick_first_step.has_value() << ",\"owned_motion\":" << access.active
            << ",\"owned_care\":" << access.care_busy << ",\"can_forage_here\":" << access.route << '}';
    }
    out << ",\"world_water_debits_ug\":{";
    const char* entry="";
    for (const auto& [source,amount]:evidence.world_water_debit) {
        out << entry << '"' << source.value << "\":" << amount;
        entry=",";
    }
    out << "},\"selected\":[";
    for (std::size_t i=0;i<evidence.selected.size();++i) out << (i ? "," : "") << evidence.selected[i];
    out << "],\"nutrition_choice_examples\":[";
    const char* comma="";
    for (const auto& choice:evidence.choice_examples) {
        const auto& request=choice.request;
        out << comma << "{\"time_ms\":" << request.time.milliseconds << ",\"scheduled\":" << request.source.value
            << ",\"legal\":" << static_cast<unsigned>(request.local.legal) << ",\"contact_ready\":"
            << static_cast<unsigned>(request.local.contact_ready) << ",\"own_deficit_fraction\":" << request.local.local_water_deficit
            << ",\"reachable_brood\":" << request.local.reachable_brood << ",\"selected\":" << static_cast<unsigned>(choice.action) << '}';
        comma=",";
    }
    out << "],\"recovery_examples\":[";
    comma="";
    for (const auto& witness:evidence.water_examples) {
        const auto& payment=witness.payment;
        out << comma << "{\"debit\":" << witness.source_debit.value << ",\"intake\":" << witness.intake.value
            << ",\"uptake\":" << witness.uptake.value << ",\"scheduled\":" << payment.source.value
            << ",\"time_ms\":" << payment.before.time.milliseconds
            << ",\"reconciled_ms\":" << witness.after.time.milliseconds << ",\"source\":" << payment.resource.value
            << ",\"wick\":" << payment.wick << ",\"own_deficit_ug\":" << payment.before.own_deficit_ug
            << ",\"dose_ug\":" << payment.dose_ug << ",\"absorption_ug\":" << witness.absorbed_ug
            << ",\"body_before_ug\":" << payment.before.body_water_ug << ",\"crop_before_ug\":" << payment.before.crop_water_ug
            << ",\"body_after_ug\":" << witness.after.body_water_ug;
        if (witness.choice) out << ",\"choice_scheduled\":" << witness.choice->request.source.value;
        if (!witness.depot_legs.empty()) {
            out << ",\"depot_chain\":[";
            const char* leg_comma="";
            for (const auto& leg:witness.depot_legs) {
                out << leg_comma << "{\"bout\":" << leg.bout.value << ",\"completion\":" << leg.completion.value
                    << ",\"selected_fact\":" << leg.selected.value << ",\"completed_fact\":" << leg.completed.value
                    << ",\"completed_ms\":" << leg.completed_at.milliseconds << '}';
                leg_comma=",";
            }
            out << ']';
        }
        out << '}';
        comma=",";
    }
    out << "],\"brood_examples\":[";
    comma="";
    for (const auto& brood:evidence.brood_examples) {
        out << comma << "{\"fact\":" << brood.fact.id.value << ",\"scheduled\":" << brood.fact.source.value
            << ",\"time_ms\":" << brood.fact.time.milliseconds << ",\"recipient\":" << brood.larva.value
            << ",\"carbs_ug\":" << brood.fact.transferred.carbs_ug << ",\"protein_ug\":" << brood.fact.transferred.protein_ug
            << ",\"water_ug\":" << brood.fact.transferred.water_ug
            << ",\"lipid_ug\":" << (brood.fact.kind==FactKind::FoundingRation ? brood.fact.random_value : 0);
        if (brood.choice_scheduled.value) out << ",\"choice_scheduled\":" << brood.choice_scheduled.value;
        out << '}';
        comma=",";
    }
    out << "]}";
}

void paired_rewind(std::ostream& out, const Rewind& stored, AntRef worker, SimTime deadline, bool joint=false,
                   std::optional<Intent> preferred={}) {
    const auto& request=stored.request;
    const auto terminal=SimTime{request.time.milliseconds+std::min(rewind_span_ms,deadline.milliseconds-request.time.milliseconds)};
    constexpr std::array alternatives{Intent::Drink,Intent::BroodCare,Intent::Exchange,Intent::Forage,
                                        Intent::Eat,Intent::Rest,Intent::Excavate};
    auto first_action=Intent::Drink;
    auto second_action=Intent::BroodCare;
    if (!joint) {
        first_action=request.native_rule;
        const auto alternate=std::find_if(alternatives.begin(),alternatives.end(),[&](Intent action) {
            return request.local.allows(action) && action!=first_action;
        });
        require(alternate!=alternatives.end(),"renewal rewind has no alternate action");
        second_action=preferred && *preferred!=first_action && request.local.allows(*preferred) ? *preferred : *alternate;
    }
    const auto replay=[&](Intent first) {
        NativeWorkerSession session(restore(stored.compact,worker),worker,NativeWorkerMode::Renewal);
        require(session.next(request.time)==request,"restored renewal choice boundary differs from the original");
        bool initial=true;
        auto proof=rollout(session,worker,terminal,[&](const auto& later,const auto&) {
            if (initial) {
                initial=false;
                require(later==request,"rewind advanced beyond its chosen opportunity");
                return first;
            }
            return later.native_rule;
        });
        require(!initial,"restored opportunity did not occur inside its evaluation window");
        report(out,session.world(),proof);
    };
    out << "{\"scheduled\":" << request.source.value << ",\"time_ms\":" << request.time.milliseconds
        << ",\"end_ms\":" << terminal.milliseconds << ",\"legal\":" << static_cast<unsigned>(request.local.legal);
    if (joint) {
        out << ",\"native_original_intent\":" << static_cast<unsigned>(request.native_rule)
            << ",\"first_intent\":" << static_cast<unsigned>(first_action)
            << ",\"second_intent\":" << static_cast<unsigned>(second_action) << ",\"first\":";
        replay(first_action);
        out << ",\"second\":";
    } else {
        out << ",\"native_intent\":" << static_cast<unsigned>(first_action)
            << ",\"alternate_intent\":" << static_cast<unsigned>(second_action) << ",\"native\":";
        replay(first_action);
        out << ",\"alternate\":";
    }
    replay(second_action);
    out << '}';
}

void relay_rewinds(std::ostream& out,const RewindCandidates& candidates,AntRef worker) {
    const char* comma="";
    const auto categories=candidates.switching ? relay_review_names.size() : static_cast<std::size_t>(RelayReview::DrinkAfterBrood);
    out << ",\"relay_opportunities\":{";
    for (std::size_t i=0;i<categories;++i) {
        out << comma << '"' << relay_review_names[i] << "\":" << candidates.opportunities[i];
        comma=",";
    }
    out << "},\"relay_rewinds\":[";
    comma="";
    for (std::size_t i=0;i<candidates.relay.size();++i) for (const auto& cut:candidates.relay[i]) {
        const auto name=std::to_string(cut.request.source.value)+".awstate";
        const auto file=*candidates.relay_folder/name;
        require(!std::filesystem::exists(file),"relay cut output already exists");
        std::ofstream snapshot(file,std::ios::binary);
        snapshot.write(reinterpret_cast<const char*>(cut.compact.data()),static_cast<std::streamsize>(cut.compact.size()));
        snapshot.close();
        require(static_cast<bool>(snapshot),"relay cut could not be written");
        const auto& local=cut.request.local;
        out << comma << "{\"category\":\"" << relay_review_names[i] << "\",\"cut_file\":\"" << name
            << "\",\"own_deficit_fraction\":" << local.local_water_deficit << ",\"reachable_brood\":" << local.reachable_brood
            << ",\"contact_ready\":" << static_cast<unsigned>(local.contact_ready) << ",\"paired\":";
        const auto kind=static_cast<RelayReview>(i);
        const auto preferred=kind==RelayReview::Drink || kind==RelayReview::DrinkAfterBrood ? Intent::Drink : Intent::BroodCare;
        paired_rewind(out,cut,worker,candidates.deadline,kind==RelayReview::Joint,preferred);
        out << '}';
        comma=",";
    }
    out << ']';
}

void verify_pair(const WorldRuntime& native, const NativeWorkerSession& echo, const NativeWorkerSession& rule) {
    const auto& world=echo.world();
    require(world.snapshot()==native.snapshot() && world.resume_snapshot(history_tail)==native.resume_snapshot(history_tail),
        "renewal echo changed the ordinary Physics 157 continuation");
    require(rule.world().summary().now==native.summary().now,"renewal rule reached a different clock boundary");
    wp6b::check_ledgers(native);
    wp6b::check_ledgers(world);
    wp6b::check_ledgers(rule.world());
}

void write_progress(std::ostream& sink, AntRef worker, SimTime begin, SimTime end, const NativeWorkerSession& echo,
                    const Evidence& native_evidence, const NativeWorkerSession& rule, const Evidence& rule_evidence) {
    std::ostringstream out;
    out << std::boolalpha << "{\"contract\":\"native-worker-renewal-progress-v1\",\"world\":\"" << worker.world.str()
        << "\",\"worker\":" << worker.id.value << ",\"begin_ms\":" << begin.milliseconds << ",\"end_ms\":" << end.milliseconds
        << ",\"reached_ms\":" << echo.world().summary().now.milliseconds << ",\"echo_exact\":true,\"ledgers_checked\":true,\"native\":";
    report(out,echo.world(),native_evidence);
    out << ",\"rule\":";
    report(out,rule.world(),rule_evidence);
    out << "}\n";
    sink << out.str() << std::flush;
}
}

NativeWorkerIntent rule_action(const NativeWorkerRequest& request) {
    return meaningful(request.local) ? explicit_rule(request.local) : request.native_rule;
}

static void evaluate_study(std::span<const std::uint8_t> cut, AntRef worker, SimTime span, std::ostream& sink,
                           std::ostream* progress,const std::filesystem::path* relay_folder,bool switching) {
    auto native=restore(cut,worker);
    const auto begin=native.summary().now;
    require(span.milliseconds>0 && span.milliseconds<=horizon_limit_ms && begin.milliseconds<=INT64_MAX-span.milliseconds,
        "invalid renewal horizon");
    const SimTime end{begin.milliseconds+span.milliseconds};
    RewindCandidates rewinds{end,{},{},relay_folder,switching,{},{}};
    std::ostringstream out;
    out << std::boolalpha << "{\"contract\":\"native-worker-renewal-v1\",\"world\":\"" << worker.world.str()
        << "\",\"worker\":" << worker.id.value << ",\"begin_ms\":" << begin.milliseconds << ",\"end_ms\":" << end.milliseconds;
    {
        NativeWorkerSession echo(restore(cut,worker),worker,NativeWorkerMode::Renewal);
        NativeWorkerSession rule(restore(cut,worker),worker,NativeWorkerMode::Renewal);
        Evidence echo_evidence(worker,echo), rule_evidence(worker,rule);
        ProvisionAudit echo_audit,rule_audit;
        using clock=std::chrono::steady_clock;
        auto next_progress=clock::now();
        auto reached=begin;
        while (reached<end) {
            reached.milliseconds+=std::min(observation_ms,end.milliseconds-reached.milliseconds);
            ordinary(native,reached);
            continue_rollout(echo,echo_evidence,reached,[](const auto& request,const auto&) {return request.native_rule;},&rewinds,
                             switching ? &echo_audit : nullptr);
            continue_rollout(rule,rule_evidence,reached,[](const auto& request,const auto&) {return rule_action(request);},nullptr,
                             switching ? &rule_audit : nullptr);
            if (reached==end || (progress && clock::now()>=next_progress)) {
                verify_pair(native,echo,rule);
                if (progress) {
                    write_progress(*progress,worker,begin,end,echo,echo_evidence,rule,rule_evidence);
                    next_progress=clock::now()+std::chrono::seconds(30);
                }
            }
        }
        out << ",\"echo_exact\":true,\"native\":";
        report(out,echo.world(),echo_evidence);
        out << ",\"rule\":";
        report(out,rule.world(),rule_evidence);
        if (switching) {
            out << ",\"provision_audit\":{\"native\":";
            echo_audit.report(out);
            out << ",\"rule\":";
            rule_audit.report(out);
            out << '}';
        }
    }
    out << ",\"paired_rewind\":";
    if (rewinds.first) paired_rewind(out,*rewinds.first,worker,end);
    else out << "null";
    out << ",\"joint_rewind\":";
    if (rewinds.joint) paired_rewind(out,*rewinds.joint,worker,end,true);
    else out << "null";
    if (relay_folder) relay_rewinds(out,rewinds,worker);
    out << ",\"ledgers_checked\":true}\n";
    sink << out.str();
}

void evaluate(std::span<const std::uint8_t> cut, AntRef worker, SimTime span, std::ostream& sink,std::ostream* progress) {
    evaluate_study(cut,worker,span,sink,progress,nullptr,false);
}

void evaluate_relay(std::span<const std::uint8_t> cut, AntRef worker, SimTime span,const std::filesystem::path& folder,
                    std::ostream& sink,std::ostream* progress,bool switching) {
    require(std::filesystem::is_directory(folder),"relay cut folder is unavailable");
    evaluate_study(cut,worker,span,sink,progress,&folder,switching);
}

void capture_relay_cut(std::span<const std::uint8_t> cut,AntRef worker,SimTime span,ScheduledId source,std::ostream& snapshot) {
    NativeWorkerSession session(restore(cut,worker),worker,NativeWorkerMode::Renewal);
    const auto begin=session.world().summary().now;
    require(source.value && span.milliseconds>0 && span.milliseconds<=horizon_limit_ms &&
            begin.milliseconds<=INT64_MAX-span.milliseconds,"invalid relay capture boundary");
    Evidence evidence(worker,session);
    struct Reached {};
    try {
        continue_rollout(session,evidence,{begin.milliseconds+span.milliseconds},[&](const auto& request,const auto&) {
            if (request.source==source) throw Reached{};
            return request.native_rule;
        });
    } catch (const Reached&) {
        wp6b::check_ledgers(session.world());
        const auto bytes=session.world().resume_snapshot(history_tail);
        snapshot.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        require(static_cast<bool>(snapshot),"relay boundary could not be written");
        return;
    }
    throw std::invalid_argument("registered nutrition choice was not reached");
}

void evaluate_policy(std::span<const std::uint8_t> cut, AntRef worker, SimTime span, std::istream& weights,
                     std::optional<std::uint64_t> sampling_seed, std::ostream& sink) {
    const auto policy=Policy::read(weights);
    NativeWorkerSession run(restore(cut,worker),worker,NativeWorkerMode::Renewal);
    const auto start=run.world().summary().now;
    require(span.milliseconds>0 && span.milliseconds<=horizon_limit_ms && start.milliseconds<=INT64_MAX-span.milliseconds,
        "invalid policy renewal horizon");
    const SimTime end{start.milliseconds+span.milliseconds};
    Rng sampling(sampling_seed.value_or(0));
    std::optional<Intent> previous;
    std::vector<Experience> tape;
    wp6b::check_ledgers(run.world());
    const auto evidence=rollout(run,worker,end,[&](const auto& request,const auto& current) {
        if (!meaningful(request.local)) return request.native_rule;
        const auto input=features(request.local,previous);
        const auto choice=policy.choose(input,request.local.legal,sampling_seed ? &sampling : nullptr);
        previous=choice;
        if (sampling_seed) {
            require(tape.size()<episode_experience_limit,"native policy episode experience budget exceeded");
            tape.push_back({input,request.local.legal,choice,reward(current)});
        }
        return choice;
    });
    const auto final=reward(evidence);
    std::ostringstream out;
    out << std::boolalpha << std::setprecision(17) << "{\"contract\":\"native-renewal-policy-v1\",\"world\":\""
        << worker.world.str() << "\",\"worker\":" << worker.id.value << ",\"begin_ms\":" << start.milliseconds
        << ",\"end_ms\":" << end.milliseconds << ",\"ledgers_checked\":true,\"episode_return\":" << final << ",\"result\":";
    report(out,run.world(),evidence);
    out << ",\"experiences\":[";
    const char* comma="";
    for (const auto& step:tape) {
        out << comma << "{\"legal\":" << static_cast<unsigned>(step.legal) << ",\"action\":" << static_cast<unsigned>(step.action)
            << ",\"return\":" << final-step.advantage << ",\"features\":[";
        for (std::size_t i=0;i<step.input.size();++i) out << (i ? "," : "") << step.input[i];
        out << "]}";
        comma=",";
    }
    out << "]}\n";
    sink << out.str();
}

void update_policy(std::istream& weights, std::istream& experiences, std::ostream& out, std::size_t updates) {
    auto policy=Policy::read(weights);
    std::size_t size{};
    require(static_cast<bool>(experiences>>size) && size>0 && size<=2048,"invalid training batch size");
    std::vector<Experience> batch(size);
    for (auto& step:batch) {
        unsigned mask{}, action{};
        require(static_cast<bool>(experiences>>mask>>action>>step.advantage) &&
            mask<1U<<native_worker_intent_count && action<native_worker_intent_count && (mask & (1U<<action)),
            "invalid batch action or mask");
        step.legal=static_cast<std::uint8_t>(mask);
        step.action=static_cast<Intent>(action);
        for (auto& feature:step.input)
            require(static_cast<bool>(experiences>>feature),"truncated training feature row");
    }
    experiences>>std::ws;
    require(experiences.eof(),"unexpected trailing training experience data");
    require(updates>0 && updates<=256,"invalid training update count");
    for (std::size_t i=0;i<updates;++i) policy.update(batch,0.03);
    policy.write(out);
}
}
