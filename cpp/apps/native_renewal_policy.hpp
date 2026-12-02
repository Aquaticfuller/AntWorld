#pragma once

#include "antworld/core/native_worker.hpp"
#include "antworld/core/rng.hpp"

#include <array>
#include <iosfwd>
#include <span>

namespace antworld::native_renewal {

inline constexpr std::size_t feature_count = 32;
using Features = std::array<double, feature_count>;

struct Experience {
    Features input;
    std::uint8_t legal{};
    NativeWorkerIntent action{};
    double advantage{};
};

class Policy {
public:
    explicit Policy(std::uint64_t seed);

    // Forced single-candidate decisions do not advance the optional sampling stream.
    [[nodiscard]] NativeWorkerIntent choose(const Features&, std::uint8_t legal, Rng* sampling=nullptr) const;
    [[nodiscard]] std::array<double,native_worker_intent_count> probabilities(const Features&,std::uint8_t legal) const;
    // One clipped gradient-ascent update from same-policy choice samples.
    void update(std::span<const Experience>, double learning_rate);
    void write(std::ostream&) const;
    [[nodiscard]] static Policy read(std::istream&);

private:
    static constexpr std::size_t hidden_count=12;
    static constexpr std::size_t head_start=hidden_count*(feature_count+1);
    static constexpr std::size_t parameter_count=head_start+native_worker_intent_count*(hidden_count+1);

    struct Prediction {
        std::array<double,hidden_count> hidden{};
        std::array<double,native_worker_intent_count> probabilities{};
    };

    Policy()=default;
    [[nodiscard]] Prediction predict(const Features&, std::uint8_t legal) const;
    std::array<double,parameter_count> weights_{};

    friend void verify_policy();
};

// In-memory mechanics check. Uses synthetic advantages, not ecological evidence.
void verify_policy();

} // namespace antworld::native_renewal
