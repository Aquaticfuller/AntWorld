#include "worker_pilot_learning.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace antworld::neural_worker {
namespace {
constexpr std::size_t updates=160;
constexpr std::size_t episodes_per_update=24;
constexpr std::size_t curriculum_updates=24;
constexpr std::size_t epochs=3;
constexpr std::size_t batch_size=128;
constexpr double discount=.99;
constexpr double lambda=.95;
constexpr double clip_ratio=.2;
constexpr double entropy_weight=.008;
constexpr double learning_rate=.00075;
constexpr double evaluation_temperature=.8;
constexpr std::array<std::uint64_t,3> initializations{402101,702203,902309};
constexpr auto model_signature="antworld-worker-pilot-mlp-v1";
constexpr auto navigation_signature="antworld-worker-navigation-mlp-v2";
constexpr std::size_t value_output=worker_intent_count;

struct Inference {
    Mlp::Hidden hidden;
    std::array<double,worker_intent_count> probability{}, log_probability{};
    double value{};
};
struct Experience {
    NavigationFeatures input;
    std::uint8_t legal{};
    WorkerIntent intent{};
    double old_log_probability{}, old_value{}, target_value{}, advantage{};
};

double unit(Rng& rng) {
    return static_cast<double>(rng.next()>>11)*0x1.0p-53;
}

template<class Function>
void parameters(Mlp& model, Function visit) {
    for (std::size_t i=0;i<model.inputs();++i) for (auto& value:model.input[i]) visit(value);
    for (auto& value:model.hidden_bias) visit(value);
    for (auto& row:model.output) for (auto& value:row) visit(value);
    for (auto& value:model.out_bias) visit(value);
}

Inference infer(const Mlp& model, const NavigationFeatures& observation, std::uint8_t legal, double temperature=1.) {
    Inference result;
    result.hidden=model.hidden_bias;
    for (std::size_t j=0;j<model.inputs();++j) {
        const auto feature=observation[j];
        if (feature==0) continue;
        for (std::size_t i=0;i<hidden_count;++i) result.hidden[i]+=feature*model.input[j][i];
    }
    auto scores=model.out_bias;
    for (std::size_t i=0;i<hidden_count;++i) {
        auto& h=result.hidden[i];
        h=std::tanh(h);
        for (std::size_t j=0;j<scores.size();++j) scores[j]+=h*model.output[i][j];
    }
    result.value=scores[value_output];
    auto best=-std::numeric_limits<double>::infinity();
    for (std::size_t i=0;i<worker_intent_count;++i)
        if (legal&(1U<<i)) best=std::max(best,scores[i]/temperature);
    double total=0;
    for (std::size_t i=0;i<worker_intent_count;++i) if (legal&(1U<<i)) {
        result.probability[i]=std::exp(scores[i]/temperature-best);
        total+=result.probability[i];
    }
    const auto log_total=std::log(total);
    for (std::size_t i=0;i<worker_intent_count;++i) if (legal&(1U<<i)) {
        result.probability[i]/=total;
        result.log_probability[i]=scores[i]/temperature-best-log_total;
    }
    return result;
}

WorkerIntent sample(const Inference& guess, Rng& rng) {
    auto draw=unit(rng);
    std::size_t last=0;
    for (std::size_t i=0;i<worker_intent_count;++i) if (guess.probability[i]>0) {
        last=i;
        draw-=guess.probability[i];
        if (draw<0) return static_cast<WorkerIntent>(i);
    }
    return static_cast<WorkerIntent>(last);
}

double potential(const WorkerPilotObservation& local) {
    if (local.cargo_fraction>0) return 0;
    double cue=local.at_food ? 1.5 : 0.;
    for (const auto& direction:local.relative) cue=std::max(cue,static_cast<double>(direction.food));
    return cue*.25;
}

double complete_experience(std::span<Experience> transitions, std::span<const Decision> outcomes) {
    auto return_sum=0.;
    auto advantage=0.;
    auto successor_value=0.;
    auto successor_potential=0.;
    for (std::size_t i=outcomes.size();i>0;--i) {
        const auto& outcome=outcomes[i-1];
        auto& transition=transitions[i-1];
        const auto phi=potential(outcome.request.local);
        auto reward=(static_cast<double>(outcome.collected_ug)+4.*static_cast<double>(outcome.delivered_ug))/
            static_cast<double>(load_ug);
        reward-=.012+.000008*static_cast<double>(outcome.elapsed_ms);
        if (outcome.died) reward-=1.;
        if (outcome.rejected) reward-=.25;
        return_sum+=reward;
        reward+=discount*successor_potential-phi;
        advantage=reward+discount*successor_value-transition.old_value+discount*lambda*advantage;
        transition.advantage=advantage;
        transition.target_value=advantage+transition.old_value;
        successor_value=transition.old_value;
        successor_potential=phi;
    }
    return return_sum;
}

void accumulate(Mlp& gradient, const Mlp& model, const Experience& e) {
    const auto prediction=infer(model,e.input,e.legal);
    const auto action=static_cast<std::size_t>(e.intent);
    const auto ratio=std::exp(prediction.log_probability[action]-e.old_log_probability);
    const auto clipped=e.advantage>=0 ? ratio>1.+clip_ratio : ratio<1.-clip_ratio;
    const auto scale=clipped ? 0. : -ratio*e.advantage;
    double negative_entropy=0.;
    for (std::size_t i=0;i<worker_intent_count;++i)
        negative_entropy+=prediction.probability[i]*prediction.log_probability[i];
    Mlp::Output delta{};
    for (std::size_t i=0;i<worker_intent_count;++i) {
        const auto p=prediction.probability[i];
        delta[i]=scale*((i==action ? 1. : 0.)-p)+
            entropy_weight*p*(prediction.log_probability[i]-negative_entropy);
    }
    delta[value_output]=.5*(prediction.value-e.target_value);
    for (std::size_t j=0;j<delta.size();++j) gradient.out_bias[j]+=delta[j];
    for (std::size_t i=0;i<hidden_count;++i) {
        const auto h=prediction.hidden[i];
        auto hidden_derivative=0.;
        for (std::size_t j=0;j<delta.size();++j) {
            gradient.output[i][j]+=h*delta[j];
            hidden_derivative+=model.output[i][j]*delta[j];
        }
        const auto hidden_delta=hidden_derivative*(1.-h*h);
        gradient.hidden_bias[i]+=hidden_delta;
        for (std::size_t j=0;j<model.inputs();++j) gradient.input[j][i]+=e.input[j]*hidden_delta;
    }
}

struct Optimizer {
    static constexpr auto count=hidden_count*(navigation_input_count+worker_intent_count+2)+worker_intent_count+1;
    std::array<double,count> mean{}, variance{};
    double beta_product{1.}, variance_product{1.};

    void update(Mlp& model, Mlp& gradient, std::size_t samples) {
        constexpr auto beta=.9;
        constexpr auto beta_square=.999;
        beta_product*=beta;
        variance_product*=beta_square;
        double squared=0.;
        parameters(gradient,[&](auto& delta){squared+=delta*delta;});
        const auto scale=1./std::max(static_cast<double>(samples),std::sqrt(squared)); // Mean with unit-norm clipping.
        std::array<double,count> corrections{};
        std::size_t i=0;
        parameters(gradient,[&](auto& raw) {
            const auto g=raw*scale;
            mean[i]=beta*mean[i]+(1.-beta)*g;
            variance[i]=beta_square*variance[i]+(1.-beta_square)*g*g;
            corrections[i]=learning_rate*(mean[i]/(1.-beta_product))/
                (std::sqrt(variance[i]/(1.-variance_product))+1.e-8);
            ++i;
        });
        i=0;
        parameters(model,[&](auto& weight){weight-=corrections[i++];});
    }
};

void fit(Mlp& model, Optimizer& optimizer, std::vector<Experience>& data, Rng& rng) {
    double mean=0.;
    for (const auto& e:data) mean+=e.advantage;
    mean/=static_cast<double>(data.size());
    double squares=0.;
    for (const auto& e:data) squares+=(e.advantage-mean)*(e.advantage-mean);
    const auto scale=1./std::sqrt(squares/static_cast<double>(data.size())+1.e-8);
    for (auto& e:data) e.advantage=(e.advantage-mean)*scale;
    std::vector<std::size_t> order(data.size());
    std::iota(order.begin(),order.end(),0);
    for (std::size_t epoch=0;epoch<epochs;++epoch) {
        for (std::size_t i=order.size();i>1;--i) std::swap(order[i-1],order[rng.next()%i]);
        for (std::size_t i=0;i<order.size();i+=batch_size) {
            const auto end=std::min(i+batch_size,order.size());
            Mlp gradient{};
            gradient.navigation=model.navigation;
            for (auto j=i;j<end;++j) accumulate(gradient,model,data[order[j]]);
            optimizer.update(model,gradient,end-i);
        }
    }
}
} // namespace

Features features(const WorkerPilotObservation& local) {
    Features result{};
    result[0]=local.at_review;
    result[1]=local.at_depot;
    result[2]=local.at_food;
    result[3]=local.cargo_fraction;
    result[4]=local.energy_fraction;
    result[5]=local.water_fraction;
    std::size_t i=6;
    for (const auto& side:local.relative) {
        result[i++]=side.clear;
        result[i++]=side.food;
        result[i++]=side.home_trace;
        result[i++]=side.learned_route;
        result[i++]=side.visited;
    }
    return result;
}

NavigationFeatures navigation_features(const WorkerPilotObservation& local) {
    NavigationFeatures result{};
    const auto base=features(local);
    std::copy(base.begin(),base.end(),result.begin());
    auto i=base.size();
    result[i++]=local.inspected;
    for (const auto& side:local.relative) {
        result[i++]=side.trail;
        result[i++]=side.touched_barrier;
    }
    return result;
}

void Mlp::save(const std::filesystem::path& path) const {
    std::ofstream file(path,std::ios::binary);
    if (!file) throw std::runtime_error("cannot create worker pilot weights");
    file << (navigation ? navigation_signature : model_signature) << ' ' << inputs() << ' ' << hidden_count << ' ' << worker_intent_count << '\n'
         << std::setprecision(std::numeric_limits<double>::max_digits10);
    auto values=*this;
    parameters(values,[&](double value){file << value << '\n';});
    if (!file) throw std::runtime_error("cannot write worker pilot weights");
}

Mlp Mlp::load(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    std::string signature;
    std::size_t input_size{}, hidden_size{}, actions{};
    Mlp result{};
    if (!(file>>signature>>input_size>>hidden_size>>actions) || (signature!=navigation_signature && signature!=model_signature))
        throw std::invalid_argument("incompatible worker pilot signature");
    result.navigation=signature==navigation_signature;
    if (input_size!=result.inputs() || hidden_size!=hidden_count || actions!=worker_intent_count)
        throw std::invalid_argument("incompatible worker pilot model dimensions");
    parameters(result,[&](auto& value) {
        if (!(file>>value) || !std::isfinite(value) || std::abs(value)>64.)
            throw std::invalid_argument("invalid worker pilot weight");
    });
    if (file>>signature) throw std::invalid_argument("unexpected trailing worker pilot weights");
    return result;
}

WorkerIntent Mlp::choose(const WorkerPilotObservation& local, Rng& rng) const {
    return sample(infer(*this,navigation_features(local),local.legal,evaluation_temperature),rng);
}

void train(unsigned initialization, const std::filesystem::path& model_path, std::ostream& progress, bool navigation) {
    if (!initialization || initialization>initializations.size())
        throw std::invalid_argument("initialization must be 1, 2, or 3");
    if (navigation) validate_navigation();
    else validate_gate();
    const auto worlds=navigation ? navigation_cases(true) : cases(Split::Train);
    const auto easy=static_cast<std::size_t>(std::count_if(worlds.begin(),worlds.end(),
        [navigation](const Case& i){return i.family==(navigation ? "fresh" : "open");}));
    const auto seed=initializations[initialization-1];
    Rng weights(seed);
    Rng sampling(seed^UINT64_C(0x87aa19c35c118bf5));
    Rng world_order(seed^UINT64_C(0xd609fbbb1ee562ed));
    Rng minibatches(seed^UINT64_C(0x2ef9262da77f086b));
    Mlp policy{};
    policy.navigation=navigation;
    for (std::size_t i=0;i<policy.inputs();++i) for (auto& value:policy.input[i]) value=.25*(2.*unit(weights)-1.);
    for (auto& row:policy.output) for (auto& value:row) value=.05*(2.*unit(weights)-1.);
    Optimizer optimizer;
    progress << "update,initialization,episodes,choices,first,three,delivered_ug,mean_base_return\n";
    for (std::size_t update=0;update<updates;++update) {
        std::vector<Experience> data;
        data.reserve(episodes_per_update*(navigation ? navigation_choices : max_choices));
        std::size_t first=0, three=0;
        std::uint64_t delivered=0;
        double returns=0;
        for (std::size_t episode=0;episode<episodes_per_update;++episode) {
            const auto& input=worlds[world_order.next()%(update<curriculum_updates ? easy : worlds.size())];
            const auto start=data.size();
            std::vector<Decision> outcomes;
            auto select=[&](const WorkerPilotObservation& local) {
                Experience stored;
                stored.input=navigation_features(local);
                stored.legal=local.legal;
                const auto guess=infer(policy,stored.input,stored.legal);
                stored.intent=sample(guess,sampling);
                stored.old_log_probability=guess.log_probability[static_cast<std::size_t>(stored.intent)];
                stored.old_value=guess.value;
                data.push_back(stored);
                return stored.intent;
            };
            const auto result=run(input,select,Ablation::None,&outcomes);
            const auto paid_choices=std::span(outcomes).subspan(result.familiarization_choices);
            if (data.size()-start!=paid_choices.size() || paid_choices.empty())
                throw std::logic_error("pilot trajectory and native outcomes disagree");
            returns+=complete_experience(std::span(data).subspan(start),paid_choices);
            const auto training_trips=std::span(result.trips).subspan(input.familiar_out.empty() ? 0 : 1);
            first+=!training_trips.empty();
            three+=training_trips.size()==3;
            for (const auto& trip:training_trips) delivered+=trip.amount.total_ug();
        }
        fit(policy,optimizer,data,minibatches);
        progress << update+1 << ',' << initialization << ',' << episodes_per_update << ',' << data.size() << ','
                 << first << ',' << three << ',' << delivered << ',' << returns/static_cast<double>(episodes_per_update) << '\n';
    }
    policy.save(model_path);
}
} // namespace antworld::neural_worker
