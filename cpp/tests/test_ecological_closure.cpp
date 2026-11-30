#include "ecological_recruitment_fixture.hpp"
#include "wp6b_fixture.hpp"
#include "../src/founding_internal.hpp"
#include "../src/surface_internal.hpp"
#include "antworld/storage/store.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>

namespace {
using namespace antworld;
using antworld::wp6b::require;
template<class F> void rejects(F action) {
    try { action(); }
    catch (const std::exception&) { return; }
    throw std::runtime_error("expected ecological transaction to fail");
}

void trail_evidence() {
    ForagerState f;
    f.path_size=1;
    LocalObservation local;
    local.step_count=1;
    local.steps[0]={{1,0},Direction::East,1.0};
    BehaviorConfig cfg;
    cfg.trail_weight=0;
    const auto old=choose_behavior(1,{1},false,f,local,cfg);
    const auto blind=choose_behavior(1,{1},false,f,local,cfg,true);
    require(old.mode==BehaviorMode::FollowTrail && blind.mode==BehaviorMode::Explore &&
            blind.trail_evidence==1 && old.destination==blind.destination,"blind cue falsely influenced choice");
    cfg.trail_weight=180;
    const auto weighted=choose_behavior(1,{1},false,f,local,cfg,true);
    require(weighted.mode==BehaviorMode::FollowTrail && weighted.trail_evidence==7,"weighted edge missing evidence");
}

void exposure_decay() {
    detail::SurfaceDefinition surface;
    surface.behavior.trail_half_life_s=1955;
    struct Field {
        const detail::SurfaceDefinition* surface;
        std::optional<EcologicalClosureConfig> ecological;
        EnvironmentCareProfile care_environment{25.,.8};
        std::uint64_t seed{3};
    } field{&surface,{}};
    const Cell cell{7,5};
    const detail::Trail mark{1.,{}};
    const SimTime age{1'955'000};
    require(detail::trail_at(field,cell,mark,age,true)==.5,"legacy half-life changed");

    auto& exposure=field.ecological.emplace().founding_habitat.emplace().variable_conditions.emplace();
    const auto reference=detail::local_trail_half_life(field,cell);
    require(reference==detail::local_trail_half_life(field,cell) &&
            reference!=detail::local_trail_half_life(field,{7,6}),"cell variation is missing or unstable");
    field.care_environment.temperature_c=27.;
    require(detail::local_trail_half_life(field,cell)<reference,"warming did not shorten the experimental half-life");
    field.care_environment.temperature_c=25.;
    exposure.ventilated=true;
    require(detail::local_trail_half_life(field,cell)<reference,"ventilation did not shorten the experimental half-life");
    exposure.ventilated=false;
    exposure.porous=true;
    const auto porous=detail::local_trail_half_life(field,cell);
    require(porous>reference,"experimental retention did not change the half-life");
    field.care_environment.relative_humidity=.9;
    require(detail::local_trail_half_life(field,cell)<porous,"porous moisture hypothesis did not change decay");
    field.care_environment.relative_humidity=.8;
    const SimTime half{std::llround(porous*1000.)};
    require(std::abs(detail::trail_at(field,cell,mark,half,true)-.5)<.000001,"variable trail unit did not halve");
}

void local_causality() {
    auto a=ecological_assay::recruitment(1,"scout");
    auto b=ecological_assay::recruitment(1,"disabled");
    auto c=ecological_assay::recruitment(1,"depleted");
    for (auto* scene:{&a,&b,&c}) scene->world.advance_to({120000});
    const auto has=[](const auto& scene,FactKind kind,AntRef actor) {
        const auto facts=scene.world.committed_events();
        return std::any_of(facts.begin(),facts.end(),[&](const auto& f) { return f.kind==kind && f.actor==actor.id; });
    };
    require(has(a,FactKind::RecruitmentCue,a.scout) && has(b,FactKind::RecruitmentCue,b.scout),"scout did not really return");
    for (auto receiver:a.receivers) {
        require(has(a,FactKind::RecruitmentActivated,receiver) && has(a,FactKind::FoodDelivered,receiver),"recruited worker failed to bring food");
        require(has(b,FactKind::RecruitmentObserved,receiver) && !has(b,FactKind::RecruitmentActivated,receiver) &&
                !has(b,FactKind::FoodDelivered,receiver),"disabled response activated the worker");
        require(!has(c,FactKind::FoodDelivered,receiver),"depleted food reappeared");
    }
}

void crop_water_flow() {
    const FoundingProfile profile;
    PhysiologyState start;
    start.crop={20,0,980,0};
    start.body_energy_nj=start.config.energy_capacity_nj;
    start.hydration_ug=start.config.hydration_capacity_ug-25;
    const auto uptake=[&](PhysiologyState& p, LifeStage stage, SimTime elapsed, bool regulated) {
        return detail::integrate_crop(profile,p,stage,true,elapsed,regulated);
    };

    auto old=start;
    const auto limited=uptake(old,LifeStage::Adult,{1000},false);
    require(limited.taken.water_ug==25 && !limited.released_water_ug && old.crop.water_ug==955,
            "legacy hydration capacity changed");

    auto regulated=start;
    const auto flow=uptake(regulated,LifeStage::Adult,{1000},true);
    require(flow.taken==FoodMass{0,0,100,0} && flow.released_water_ug==75 &&
            regulated.hydration_ug==regulated.config.hydration_capacity_ug &&
            regulated.crop==FoodMass{20,0,880,0} && regulated.lost_water_ug==75,
            "adult crop turnover did not account for body and released water");

    auto split=start;
    (void)uptake(split,LifeStage::Adult,{449},true);
    (void)uptake(split,LifeStage::Adult,{551},true);
    require(split==regulated,"crop turnover changed under split integration");
    (void)uptake(regulated,LifeStage::Adult,{20'000},true);
    require(regulated.crop.water_ug==regulated.config.transfer_limit_ug &&
            start.crop.water_ug+start.hydration_ug==
                regulated.crop.water_ug+regulated.hydration_ug+regulated.lost_water_ug,
            "adult turnover drained the sharing allowance or lost the water ledger");

    auto larva=start;
    const auto larval_flow=uptake(larva,LifeStage::Larva,{1000},true);
    require(larval_flow==limited && larva==old,"adult excess-water rule changed larval uptake");
}

void authority() {
    auto a=ecological_assay::recruitment(1,"scout");
    a.world.advance_to({30000});
    const auto first=a.world.checkpoint();
    require(first[6]=='M',"ecological checkpoint silently uses an older identity");
    const auto directory=std::filesystem::path("ecological-test-saves");
    std::filesystem::create_directories(directory);
    const auto db=directory/"recruitment.sqlite";
    std::filesystem::remove(db);
    {
    storage::Store s(db,{},storage::StoreFormat::Segmented);
    const auto initial=s.save(a.world);
    auto restored=s.load(a.scout.world);
    require(restored.world.checkpoint()==first,"live cue lost after segmented restoration");
    restored.world.advance_to({40001});
    restored.world.advance_to({80000});
    a.world.advance_to({80000});
    const auto last=a.world.checkpoint();
    require(restored.world.checkpoint()==last,"split playback differs");
    storage::SaveOptions fault;
    fault.fault_hook=[](auto stage) {
        if (stage==storage::SaveStage::AfterManifest) throw std::runtime_error("injected write failure");
    };
    rejects([&] { (void)s.save(a.world,initial,fault); });
    require(s.load(a.scout.world).world.checkpoint()==first,"failure changed the published generation");
    const auto next=s.save(a.world,initial);
    require(s.recover(a.scout.world,initial.generation,next.generation).world.checkpoint()==last,
            "ecological fact schemas failed generation replay");
    }
    std::filesystem::remove(db);
    RuntimeLimits small;
    small.committed_events=80;
    auto limited=ecological_assay::recruitment(1,"scout",small);
    const auto before=limited.world.checkpoint();
    rejects([&] { limited.world.advance_to({120000}); });
    require(limited.world.checkpoint()==before,"failed advance left changes in authority");
}

void paid_motion() {
    WorldConfig cfg;
    cfg.continuous_spatial_motion=true;
    WorldRuntime w({44,55},7,cfg);
    EcologicalClosureConfig ecology;
    ecology.distance_clock=ecology.activity_cost=true;
    w.configure_ecological_closure(ecology);
    BehaviorConfig behavior;
    behavior.trails_enabled=false;
    w.configure_surface({{0,0,0},3,1,.01},{},behavior);
    auto colony=w.seed_colony();
    auto a=w.seed_ant(colony,{});
    w.seed_food({.01,0,0},{100,0,0,0});
    PhysiologyConfig p;
    p.basal_nj_per_ms=1;
    p.active_nj_per_ms=20;
    p.water_loss_ug_per_period=0;
    w.enable_physiology(a,{{},1000,1000,0},p);
    w.start_foraging(a);
    w.advance_to({20});
    auto at=w.query_physiology(a);
    require(at->active_work->value && at->dissipated_energy_nj==400 && w.query_ant(a)->position==PositionM{},
            "pending work did not spend the declared rate");
    const auto middle=w.checkpoint();
    WorldRuntime other({44,55},7);
    other.restore(middle);
    other.advance_to({3000});
    w.advance_to({3000});
    require(w.checkpoint()==other.checkpoint() && w.query_ant(a)->stage==LifeStage::Dead &&
            w.query_physiology(a)->dissipated_energy_nj==1000 &&
            w.query_ant(a)->position==PositionM{},"death boundary did not cancel work exactly");
}

void soil_handling() {
    WorldConfig cfg;
    cfg.continuous_spatial_motion=true;
    WorldRuntime w({54,55},11,cfg);
    EcologicalClosureConfig ecology;
    ecology.distance_clock=true;
    ecology.soil_handling={5};
    w.configure_ecological_closure(ecology);
    GeometryConfig geometry;
    geometry.origin_m={-.008,-.008,-.008};
    geometry.initial_solid={{0,0,0},{32,16,32}};
    geometry.work_duration={500};
    geometry.move_duration={30*60*1000};
    const std::array voids{BoxQ{{14,6,14},{18,16,18}}};
    w.configure_geometry(geometry,voids);
    const PositionM depot{0,-.004,0};
    const auto colony=w.seed_colony(depot);
    const auto worker=w.seed_ant(colony,{depot});
    w.enable_physiology(worker);
    w.set_behavior(worker,IndividualBehavior::Excavate);
    w.advance_to({700});
    const auto saved=w.checkpoint();
    WorldRuntime restarted({54,55},11);
    restarted.restore(saved);
    restarted.advance_to({1500});
    w.advance_to({1500});
    require(w.checkpoint()==restarted.checkpoint(),"soil disposition changed after recovery");
    const auto facts=w.committed_events();
    const auto first_dig=std::find_if(facts.begin(),facts.end(),[](const auto& f) { return f.kind==FactKind::SoilExcavated; });
    require(first_dig!=facts.end(),"worker did not cut actual soil");
    const auto returned=std::find_if(first_dig,facts.end(),[](const auto& f) { return f.kind==FactKind::SoilDropped; });
    require(returned!=facts.end() && returned->actor==worker.id && returned->payload==first_dig->payload &&
            std::any_of(first_dig,returned,[](const auto& f) { return f.kind==FactKind::Moved; }) &&
            returned->time.milliseconds-first_dig->time.milliseconds<geometry.work_duration.milliseconds,
            "loaded return did not commit the independent handling time");
}

void portable_field() {
    using detail::portable_trail_exponential;
    require(portable_trail_exponential(0)==1 && portable_trail_exponential(1)==.5 &&
            portable_trail_exponential(10)==0x1p-10 && portable_trail_exponential(1075)==0,
            "portable field changed the configured half-life");
    for (int i=0;i<1024;++i) {
        const auto halves=i/32.;
        const auto value=portable_trail_exponential(halves);
        const auto reference=std::exp2(-halves);
        require(std::abs(value-reference)<=reference*2e-15,"portable field exceeded numerical error bound");
    }
    for (const auto policy:{false,true}) {
        auto a=ecological_assay::recruitment(1,"scout",{},policy);
        a.world.advance_to({30000});
        const auto encoded=a.world.checkpoint();
        require(encoded[12]==(policy?25:24),"portable field silently changed legacy physics");
        WorldRuntime restored(a.scout.world,1);
        restored.restore(encoded);
        require(restored.ecological_closure()->portable_field==policy,"lost field arithmetic policy");
        restored.advance_to({35999});
        restored.advance_to({120000});
        a.world.advance_to({120000});
        require(a.world.checkpoint()==restored.checkpoint(),"field arithmetic changed on restoration");
    }

    const auto directory=std::filesystem::path("ecological-test-saves");
    std::filesystem::create_directories(directory);
    const auto db=directory/"field-policy.sqlite";
    for (const auto policy:{false,true}) {
        auto base=ecological_assay::recruitment(1,"scout",{},policy);
        auto other=ecological_assay::recruitment(1,"scout",{},!policy);
        std::filesystem::remove(db);
        storage::Store store(db,{},storage::StoreFormat::Segmented);
        const auto initial=store.save(base.world);
        other.world.advance_to({1});
        const auto prefix=other.world.events_after({},initial.cursor);
        require(prefix==base.world.committed_events() && other.world.summary().now>base.world.summary().now,
                "alternate policy fixture does not share the original history prefix");
        rejects([&] { (void)store.save(other.world,initial); });
        require(store.load(base.scout.world).world.checkpoint()==base.world.checkpoint(),
                "rejected numerical policy changed the published world");
        base.world.advance_to({1});
        const auto next=store.save(base.world,initial);
        require(store.recover(base.scout.world,initial.generation,next.generation).world.checkpoint()==base.world.checkpoint(),
                "save or recovery rejected its original numerical policy");
    }
    std::filesystem::remove(db);
}
void founding_ablation() {
    std::array<unsigned,2> counts{};
    for (const bool suppress : {false,true}) {
        auto profile=wp6b::nominal();
        profile.feeding_persistence=FoundingFeedingPersistence{{172800000},750000};
        profile.early_access=FoundingEarlyAccess{true,true};
        wp6b::Case c{531,7,"absent",true,0,{},profile};
        c.integrated_assay=c.qualification=c.compact=c.shaft=true;
        c.ecological.emplace();
        c.ecological->portable_field=true;
        c.ecological->suppress_foundress_hatch_cue=suppress;
        auto fixture=wp6b::setup(c);
        fixture.world.advance_to({23*wp6b::day_ms});
        const auto encoded=fixture.world.checkpoint();
        require(encoded[12]==(suppress?26:25),"matched hatch comparison lost its physics identity");
        WorldRuntime restored(fixture.queen.world,c.seed,{},wp6b::assay_limits(c));
        restored.restore(encoded);
        require(restored.ecological_closure()->suppress_foundress_hatch_cue==suppress &&
                restored.founding_profile()->early_access->mobilize_larval_lipid,"hatch ablation changed larval mobilization");
        restored.advance_to({25*wp6b::day_ms});
        fixture.world.advance_to({25*wp6b::day_ms});
        require(restored.checkpoint()==fixture.world.checkpoint(),"hatch ablation changed on restore");
        const auto facts=restored.committed_events();
        counts[suppress]=static_cast<unsigned>(std::count_if(facts.begin(),facts.end(),[](const auto& f) {
            return f.kind==FactKind::FoundingHatchCue;
        }));
        wp6b::check_ledgers(restored);
    }
    require(counts[0]>0 && counts[1]==0,"matched hatch toggle did not isolate the local cue");
}

void bounded_history() {
    const auto directory=std::filesystem::path("ecological-test-saves");
    std::filesystem::create_directories(directory);
    const auto db=directory/"bounded-history.sqlite";
    std::filesystem::remove(db);
    {
        auto a=ecological_assay::recruitment(1,"scout",{},true);
        a.world.advance_to({30000});
        const auto first=a.world.checkpoint();
        storage::Store store(db,{},storage::StoreFormat::Segmented);
        storage::SaveOptions fault;
        fault.fault_hook=[](auto stage) {
            if (stage==storage::SaveStage::BeforeCommit) throw std::runtime_error("injected synchronous publication fault");
        };
        rejects([&] { (void)store.save_and_acknowledge(a.world,{},fault); });
        require(a.world.checkpoint()==first && a.world.unpublished_history()>0 && !store.latest(a.scout.world),
                "failed publication retired or changed live facts");
        const auto first_token=store.save_and_acknowledge(a.world);
        require(!a.world.unpublished_history() && a.world.checkpoint()==first,"first durable acknowledgement changed authority");
        a.world.advance_to({44000});
        const auto cut=a.world.capture_history();
        a.world.advance_to({120000});
        const auto total=a.world.summary().committed_events;
        const auto after=first_token.cursor-5;
        const auto across_prefix=a.world.events_after({after},100);
        const auto across_hot=a.world.events_after({cut.size()-3},12);
        const auto captured=a.world.capture_history();
        require(across_prefix==captured.read({after},100) && across_hot==captured.read({cut.size()-3},12),
                "history query across cold and sealed boundaries lost a fact");
        const auto full=a.world.checkpoint();
        const auto digest=a.world.snapshot().state_hash;
        const auto saved=store.save_and_acknowledge(a.world,first_token);
        require(saved.cursor==total && !a.world.unpublished_history() && a.world.checkpoint()==full &&
                store.load(a.scout.world).world.snapshot().state_hash==digest &&
                store.recover(a.scout.world,first_token.generation,saved.generation).world.checkpoint()==full,
                "bounded history changes complete recovery");
    }
    std::filesystem::remove(db);
}
} // namespace

int main(int argc,char** argv) {
    try {
        if (argc!=2) return 1;
        const std::string_view name=argv[1];
        if (name=="trail") trail_evidence();
        else if (name=="exposure") exposure_decay();
        else if (name=="scout") local_causality();
        else if (name=="crop_water_flow") crop_water_flow();
        else if (name=="restore") authority();
        else if (name=="activity") paid_motion();
        else if (name=="soil") soil_handling();
        else if (name=="portable") portable_field();
        else if (name=="founding_ablation") founding_ablation();
        else if (name=="bounded_history") bounded_history();
        else return 1;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
