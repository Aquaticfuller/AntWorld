#include "native_renewal_policy.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>

namespace antworld::native_renewal {
namespace {

constexpr auto model_version="antworld-native-renewal-mlp-v1";
static_assert(native_worker_intent_count<=std::numeric_limits<std::uint8_t>::digits);
constexpr auto all_intents=(1U<<native_worker_intent_count)-1;
constexpr double weight_limit=64.0, advantage_limit=64.0, feature_limit=8.0;

double unit(Rng& rng) {
    return static_cast<double>(rng.next()>>11)*0x1.0p-53;
}

std::string model_header(std::size_t hidden_count) {
    return std::string(model_version)+" "+std::to_string(feature_count)+" "+std::to_string(hidden_count)+
        " "+std::to_string(native_worker_intent_count);
}

} // namespace

Policy::Policy(std::uint64_t seed) {
    Rng rng(seed);
    const auto input_scale=std::sqrt(6.0/static_cast<double>(feature_count+hidden_count));
    const auto output_scale=std::sqrt(6.0/static_cast<double>(hidden_count+native_worker_intent_count));
    for (std::size_t hidden=0;hidden<hidden_count;++hidden) {
        const auto start=hidden*(feature_count+1);
        for (std::size_t feature=0;feature<feature_count;++feature)
            weights_[start+feature]=input_scale*(2.0*unit(rng)-1.0);
    }
    for (std::size_t action=0;action<native_worker_intent_count;++action) {
        const auto start=head_start+action*(hidden_count+1);
        for (std::size_t hidden=0;hidden<hidden_count;++hidden)
            weights_[start+hidden]=output_scale*(2.0*unit(rng)-1.0);
    }
}

Policy::Prediction Policy::predict(const Features& input,std::uint8_t legal) const {
    if (!legal || (legal & ~all_intents) || std::any_of(input.begin(),input.end(),[](double value) {
        return !std::isfinite(value) || std::abs(value)>feature_limit;
    })) throw std::invalid_argument("invalid native renewal policy input");

    Prediction result;
    for (std::size_t hidden=0;hidden<hidden_count;++hidden) {
        const auto start=hidden*(feature_count+1);
        result.hidden[hidden]=std::tanh(std::inner_product(input.begin(),input.end(),weights_.data()+start,
            weights_[start+feature_count]));
    }
    std::array<double,native_worker_intent_count> logits{};
    auto max_logit=-std::numeric_limits<double>::infinity();
    for (std::size_t action=0;action<logits.size();++action) if (legal & (1U<<action)) {
        const auto start=head_start+action*(hidden_count+1);
        logits[action]=std::inner_product(result.hidden.begin(),result.hidden.end(),weights_.data()+start,
            weights_[start+hidden_count]);
        max_logit=std::max(max_logit,logits[action]);
    }
    auto mass=0.0;
    for (std::size_t action=0;action<logits.size();++action) if (legal & (1U<<action)) {
        result.probabilities[action]=std::exp(logits[action]-max_logit);
        mass+=result.probabilities[action];
    }
    for (auto& probability:result.probabilities) probability/=mass;
    return result;
}

NativeWorkerIntent Policy::choose(const Features& input,std::uint8_t legal,Rng* sampling) const {
    const auto guess=predict(input,legal);
    const auto& probabilities=guess.probabilities;
    const auto best=static_cast<NativeWorkerIntent>(std::max_element(probabilities.begin(),probabilities.end())-
        probabilities.begin());
    if (!sampling || std::popcount(legal)==1) return best;

    auto draw=unit(*sampling);
    auto fallback=best;
    for (std::size_t action=0;action<probabilities.size();++action) if (probabilities[action]>0.0) {
        fallback=static_cast<NativeWorkerIntent>(action);
        draw-=probabilities[action];
        if (draw<0.0) return fallback;
    }
    return fallback;
}

std::array<double,native_worker_intent_count> Policy::probabilities(const Features& input,std::uint8_t legal) const {
    return predict(input,legal).probabilities;
}

void Policy::update(std::span<const Experience> data,double learning_rate) {
    if (!std::isfinite(learning_rate) || learning_rate<=0.0 || learning_rate>1.0)
        throw std::invalid_argument("invalid native renewal policy learning rate");

    std::array<double,parameter_count> gradient{};
    std::size_t informative=0;
    for (const auto& experience:data) {
        const auto selected=static_cast<std::size_t>(experience.action);
        if (selected>=native_worker_intent_count || !(experience.legal & (1U<<selected)) || !std::isfinite(experience.advantage))
            throw std::invalid_argument("invalid native renewal policy experience");

        const auto guess=predict(experience.input,experience.legal);
        if (std::popcount(experience.legal)==1) continue;
        ++informative;

        std::array<double,hidden_count> hidden_delta{};
        const auto advantage=std::clamp(experience.advantage,-advantage_limit,advantage_limit);
        for (std::size_t action=0;action<native_worker_intent_count;++action) {
            const auto delta=advantage*(static_cast<double>(selected==action)-guess.probabilities[action]);
            const auto start=head_start+action*(hidden_count+1);
            for (std::size_t hidden=0;hidden<hidden_count;++hidden) {
                gradient[start+hidden]+=delta*guess.hidden[hidden];
                hidden_delta[hidden]+=delta*weights_[start+hidden];
            }
            gradient[start+hidden_count]+=delta;
        }
        for (std::size_t hidden=0;hidden<hidden_count;++hidden) {
            const auto start=hidden*(feature_count+1);
            const auto delta=hidden_delta[hidden]*(1.0-guess.hidden[hidden]*guess.hidden[hidden]);
            for (std::size_t feature=0;feature<feature_count;++feature)
                gradient[start+feature]+=delta*experience.input[feature];
            gradient[start+feature_count]+=delta;
        }
    }
    if (!informative) return;

    const auto magnitude=std::sqrt(std::inner_product(gradient.begin(),gradient.end(),gradient.begin(),0.0));
    const auto scale=learning_rate/std::max(static_cast<double>(informative),magnitude);
    for (std::size_t i=0;i<weights_.size();++i)
        weights_[i]=std::clamp(weights_[i]+scale*gradient[i],-weight_limit,weight_limit);
}

void Policy::write(std::ostream& out) const {
    const auto header=model_header(hidden_count);
    out.write(header.data(),static_cast<std::streamsize>(header.size()));
    out.put('\n');
    for (const auto value:weights_) {
        char buffer[64];
        const auto encoded=std::to_chars(buffer,buffer+sizeof(buffer),value,std::chars_format::general,
            std::numeric_limits<double>::max_digits10);
        if (encoded.ec!=std::errc{}) throw std::runtime_error("cannot encode native renewal policy weight");
        out.write(buffer,static_cast<std::streamsize>(encoded.ptr-buffer));
        out.put('\n');
    }
    if (!out) throw std::runtime_error("cannot write native renewal policy weights");
}

Policy Policy::read(std::istream& in) {
    // Maximum expected line is a 64-byte weight or the fixed header.
    char line[128];
    const auto next_line=[&]() -> std::string_view {
        if (!in.getline(line,sizeof(line)) || in.eof())
            throw std::invalid_argument("missing or oversized native renewal policy line");
        auto length=static_cast<std::size_t>(in.gcount()-1);
        if (length && line[length-1]=='\r') --length;
        return {line,length};
    };
    if (next_line()!=model_header(hidden_count))
        throw std::invalid_argument("incompatible native renewal policy model");
    Policy result;
    for (auto& weight:result.weights_) {
        const auto value=next_line();
        const auto end=value.data()+value.size();
        const auto parsed=std::from_chars(value.data(),end,weight,std::chars_format::general);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end || !std::isfinite(weight) || std::abs(weight)>weight_limit)
            throw std::invalid_argument("invalid native renewal policy weight");
    }
    if (in.peek()!=std::char_traits<char>::eof() || in.bad())
        throw std::invalid_argument("unexpected trailing native renewal policy data");
    return result;
}

void verify_policy() {
    const auto require=[](bool valid) {
        if (!valid) throw std::logic_error("native renewal policy mechanics check failed");
    };
    const auto rest=static_cast<std::size_t>(NativeWorkerIntent::Rest);
    const auto drink=static_cast<std::size_t>(NativeWorkerIntent::Drink);
    const auto legal=static_cast<std::uint8_t>((1U<<rest)|(1U<<drink));
    const auto forced=static_cast<std::uint8_t>(1U<<drink);
    Features input{};
    input[0]=0.2;
    input[3]=0.7;
    const Policy initial(1173);
    require(initial.weights_==Policy(1173).weights_ && initial.weights_!=Policy(1174).weights_);
    Rng first(341), second(341);
    require(initial.choose(input,forced,&first)==NativeWorkerIntent::Drink && first.state()==second.state());
    for (unsigned i=0;i<64;++i) {
        const auto selected=initial.choose(input,legal,&first);
        require(selected==initial.choose(input,legal,&second));
        require(selected==NativeWorkerIntent::Rest || selected==NativeWorkerIntent::Drink);
    }

    const auto probability=initial.predict(input,legal).probabilities[drink];
    auto positive=initial;
    auto negative=initial;
    const Experience good{input,legal,NativeWorkerIntent::Drink,1.0};
    const Experience bad{input,legal,NativeWorkerIntent::Drink,-1.0};
    positive.update(std::span{&good,1},0.25);
    negative.update(std::span{&bad,1},0.25);
    require(positive.predict(input,legal).probabilities[drink]>probability);
    require(negative.predict(input,legal).probabilities[drink]<probability);
    const Experience forced_experience{input,forced,NativeWorkerIntent::Drink,1.0};
    auto forced_policy=initial;
    forced_policy.update(std::span{&forced_experience,1},0.25);
    require(forced_policy.weights_==initial.weights_);

    std::stringstream encoded;
    positive.write(encoded);
    const auto bytes=encoded.str();
    require(Policy::read(encoded).weights_==positive.weights_);
    std::string windows;
    for (const auto character:bytes) {
        if (character=='\n') windows.push_back('\r');
        windows.push_back(character);
    }
    std::istringstream encoded_windows(windows);
    require(Policy::read(encoded_windows).weights_==positive.weights_);
    std::istringstream corrupted(bytes+"trailing\n");
    bool rejected=false;
    try { (void)Policy::read(corrupted); }
    catch (const std::invalid_argument&) { rejected=true; }
    require(rejected);
    auto binary_suffix=bytes;
    binary_suffix.insert(binary_suffix.find('\n'),std::string("\0x",2));
    std::istringstream binary_corruption(binary_suffix);
    rejected=false;
    try { (void)Policy::read(binary_corruption); }
    catch (const std::invalid_argument&) { rejected=true; }
    require(rejected);
    auto wrong=initial;
    const Experience illegal{input,forced,NativeWorkerIntent::Rest,1.0};
    const std::array mixed{good,illegal};
    rejected=false;
    try { wrong.update(mixed,0.25); }
    catch (const std::invalid_argument&) { rejected=true; }
    require(rejected && wrong.weights_==initial.weights_);
}

} // namespace antworld::native_renewal
