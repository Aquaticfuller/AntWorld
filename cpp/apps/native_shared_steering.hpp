#pragma once

#include "antworld/core/native_steering.hpp"
#include <iosfwd>

namespace antworld::native_steering {

class SharedPolicy {
public:
    static constexpr int input_scale=1024;
    static constexpr int weight_scale=4096;
    static constexpr std::int64_t score_scale=INT64_C(1024)*weight_scale*weight_scale;
    static constexpr std::size_t input_count=6, hidden_count=8;
    using Input=std::array<int,input_count>;
    using InputRows=std::array<Input,4>;
    using Scores=std::array<std::optional<std::int64_t>,4>;

    [[nodiscard]] static InputRows inputs(const SteeringObservation&);
    [[nodiscard]] static SharedPolicy read(std::istream&);
    [[nodiscard]] Scores scores(const SteeringObservation&) const;
    // A tie leaves the legal native decision in place. Ordinals never break a tie.
    [[nodiscard]] static std::optional<SteeringStep> unique_best(const Scores&);

private:
    std::array<std::array<int,input_count+1>,hidden_count> hidden_{};
    std::array<int,hidden_count> output_{};
};

void verify_shared_policy();

} // namespace antworld::native_steering
