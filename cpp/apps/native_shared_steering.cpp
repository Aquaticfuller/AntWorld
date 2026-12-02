#include "native_shared_steering.hpp"
#include "wp6b_fixture.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace antworld::native_steering {
namespace {
using wp6b::require;
constexpr auto scale=SharedPolicy::input_scale;
constexpr std::string_view envelope="antworld-native-shared-steering-weights-v1";

int signal(float level) {
    require(std::isfinite(level),"nonfinite shared steering input");
    return static_cast<int>(std::lround(std::clamp(level,0.F,1.F)*scale));
}

int weight(std::istream& in) {
    int value{};
    require(static_cast<bool>(in>>value) && value>=-32768 && value<=32768,
            "shared steering weight is missing or out of range");
    return value;
}
} // namespace

SharedPolicy::InputRows SharedPolicy::inputs(const SteeringObservation& local) {
    InputRows result;
    for (unsigned i=0;i<result.size();++i) {
        const auto& edge=local.relative[i];
        result[i]={signal(edge.food),signal(edge.trail),scale*edge.visited,scale*edge.predecessor,
                   scale*edge.remembered,static_cast<int>(std::min(i,4-i))*scale/2};
    }
    return result;
}

SharedPolicy SharedPolicy::read(std::istream& in) {
    std::string header;
    require(static_cast<bool>(in>>header) && header==envelope,"invalid shared steering model envelope");
    SharedPolicy model;
    for (auto& unit:model.hidden_)
        for (auto& value:unit) value=weight(in);
    for (auto& value:model.output_) value=weight(in);
    std::string extra;
    require(!(in>>extra) && in.eof(),"unexpected shared steering weight data");
    return model;
}

SharedPolicy::Scores SharedPolicy::scores(const SteeringObservation& local) const {
    const auto data=inputs(local);
    Scores result{};
    for (unsigned i=0;i<result.size();++i) {
        if (!local.allows(static_cast<SteeringStep>(i))) continue;
        std::int64_t score=0;
        for (std::size_t h=0;h<hidden_count;++h) {
            std::int64_t sum=static_cast<std::int64_t>(hidden_[h].back())*scale;
            for (std::size_t j=0;j<input_count;++j)
                sum+=static_cast<std::int64_t>(hidden_[h][j])*data[i][j];
            score+=output_[h]*std::max<std::int64_t>(sum,0);
        }
        result[i]=score;
    }
    return result;
}

std::optional<SteeringStep> SharedPolicy::unique_best(const Scores& scores) {
    std::optional<SteeringStep> result;
    std::optional<std::int64_t> highest;
    for (unsigned i=0;i<scores.size();++i) {
        if (!scores[i]) continue;
        if (!highest || *scores[i]>*highest) {
            highest=scores[i];
            result=static_cast<SteeringStep>(i);
        } else if (*scores[i]==*highest) result.reset();
    }
    return result;
}

void verify_shared_policy() {
    std::ostringstream encoded;
    encoded << envelope << '\n';
    for (std::size_t i=0;i<SharedPolicy::hidden_count*(SharedPolicy::input_count+2);++i)
        encoded << static_cast<int>((i*1379)%8191)-2511 << ' ';
    std::istringstream stream(encoded.str());
    const auto model=SharedPolicy::read(stream);
    constexpr std::array<unsigned,4> mirror{0,3,2,1};
    SteeringObservation local{{SteeringEdge{0.1F,.8F,false,true,false},
                               SteeringEdge{.7F,.3F,true,false,true},
                               SteeringEdge{.2F,.6F,false,false,false},
                               SteeringEdge{.4F,.5F,true,true,false}},0};
    require(model.scores({local.relative,15})[1]!=model.scores({local.relative,15})[3],
            "reflection test inputs must give different side scores");
    for (unsigned mask=0;mask<16;++mask) {
        local.legal=static_cast<std::uint8_t>(mask);
        SteeringObservation reflected{};
        for (unsigned i=0;i<mirror.size();++i) {
            reflected.relative[mirror[i]]=local.relative[i];
            if (mask&(1U<<i)) reflected.legal=static_cast<std::uint8_t>(reflected.legal|(1U<<mirror[i]));
        }
        const auto direct=model.scores(local), other=model.scores(reflected);
        for (unsigned i=0;i<mirror.size();++i)
            require(direct[i].has_value()==local.allows(static_cast<SteeringStep>(i)) &&
                    direct[i]==other[mirror[i]],"reflected direction did not carry its score and mask");
        const auto selected=SharedPolicy::unique_best(direct);
        const auto flipped=SharedPolicy::unique_best(other);
        require(selected.has_value()==flipped.has_value() &&
                (!selected || mirror[static_cast<unsigned>(*selected)]==static_cast<unsigned>(*flipped)),
                "reflected unique choice changed its ranking");
    }
    local.relative[3]=local.relative[1];
    local.legal=10;
    require(!SharedPolicy::unique_best(model.scores(local)),"identical sides must leave the native choice in place");
    std::istringstream wrong("antworld-native-steering-weights-v1\n");
    bool rejected=false;
    try { (void)SharedPolicy::read(wrong); }
    catch (const std::exception&) { rejected=true; }
    require(rejected,"legacy weights were accepted by the shared scorer");
}

} // namespace antworld::native_steering
