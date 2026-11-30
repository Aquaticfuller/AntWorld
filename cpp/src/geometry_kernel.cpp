#include "geometry_internal.hpp"
#include <array>
#include <limits>
#include <optional>
#include <set>

namespace antworld::detail {
namespace {
std::uint64_t volume(BoxQ b) {
    if (!box_valid(b))
        return 0;
    return static_cast<std::uint64_t>(b.max.x - b.min.x) * static_cast<std::uint64_t>(b.max.y - b.min.y) *
           static_cast<std::uint64_t>(b.max.z - b.min.z);
}
Material initial_chamber_material(const GeometryView &v, PointQ p) {
    const auto& voids=v.definition.voids;
    if (v.definition.separated_z_bands) {
        const auto band=std::partition_point(voids.begin(),voids.end(),[&](BoxQ b){return b.max.z<=p.z;});
        return band!=voids.end() && contains(*band,p) ? Material::Void : Material::Soil;
    }
    for (auto b : voids)
        if (contains(b, p))
            return Material::Void;
    return Material::Soil;
}
Material classify(const GeometryView &v, PointQ p, const std::vector<GeometryEditId> &ids) {
    if (!contains(v.definition.config.initial_solid, p))
        return Material::Void;
    for (auto b : v.definition.rocks)
        if (contains(b, p))
            return Material::Rock;
    for (auto it = ids.rbegin(); it != ids.rend(); ++it) {
        const auto &e = v.edits.at(*it);
        if (contains(e.box, p))
            return e.kind == SoilAction::Excavate ? Material::Void : Material::Soil;
    }
    return initial_chamber_material(v, p);
}
// Most body sweeps intersect only one or two material boundaries. Larger
// queries spill to a vector and use exactly the same sorted partition.
class PartitionAxis {
    std::array<std::int32_t, 8> local_;
    std::size_t size_{};
    std::optional<std::vector<std::int32_t>> overflow_;
public:
    PartitionAxis(std::int32_t lo, std::int32_t hi) : size_(2) {
        local_[0] = lo;
        local_[1] = hi;
    }
    void split(std::int32_t value) {
        if (value == local_[0] || value == local_[1]) return;
        if (size_ < local_.size()) local_[size_] = value;
        else {
            if (!overflow_) overflow_.emplace(local_.begin(), local_.end());
            overflow_->push_back(value);
        }
        ++size_;
    }
    std::span<const std::int32_t> finish() {
        if (size_ == 2) return {local_.data(), size_};
        auto values = overflow_ ? std::span(*overflow_) : std::span(local_).first(size_);
        std::sort(values.begin(), values.end());
        return values.first(static_cast<std::size_t>(std::unique(values.begin(), values.end()) - values.begin()));
    }
};
template <class F> void partition(const GeometryView &v, BoxQ query, F visit) {
    if (!box_valid(query))
        throw std::invalid_argument("empty geometry query box");
    const auto ids = relevant_edits(v, query);
    std::array cuts{PartitionAxis(query.min.x, query.max.x), PartitionAxis(query.min.y, query.max.y),
                    PartitionAxis(query.min.z, query.max.z)};
    auto split = [&](BoxQ b) {
        b = intersection(b, query);
        if (!box_valid(b))
            return;
        cuts[0].split(b.min.x);
        cuts[0].split(b.max.x);
        cuts[1].split(b.min.y);
        cuts[1].split(b.max.y);
        cuts[2].split(b.min.z);
        cuts[2].split(b.max.z);
    };
    split(v.definition.config.initial_solid);
    const auto& voids=v.definition.voids;
    if (v.definition.separated_z_bands) {
        auto band=std::partition_point(voids.begin(),voids.end(),[&](BoxQ b){return b.max.z<=query.min.z;});
        for (;band!=voids.end() && band->min.z<query.max.z;++band) split(*band);
    } else for (auto b : voids) split(b);
    for (auto b : v.definition.rocks)
        split(b);
    for (auto id : ids)
        split(v.edits.at(id).box);
    const std::array axes{cuts[0].finish(), cuts[1].finish(), cuts[2].finish()};
    std::size_t cells = 1;
    for (auto axis : axes) {
        if (axis.size() - 1 > v.partition_budget / cells)
            throw std::length_error("exact geometry partition budget exceeded");
        cells *= axis.size() - 1;
    }
    for (std::size_t x = 1; x < axes[0].size(); ++x)
        for (std::size_t y = 1; y < axes[1].size(); ++y)
            for (std::size_t z = 1; z < axes[2].size(); ++z) {
                const BoxQ b{{axes[0][x - 1], axes[1][y - 1], axes[2][z - 1]}, {axes[0][x], axes[1][y], axes[2][z]}};
                visit(b, classify(v, b.min, ids));
            }
}
} // namespace
std::vector<PointQ> overlapping_bricks(BoxQ b, std::int32_t side, std::size_t budget) {
    if (!box_valid(b) || side <= 0)
        throw std::invalid_argument("invalid brick extent");
    const auto lo = brick_key(b.min, side), hi = brick_key({b.max.x - 1, b.max.y - 1, b.max.z - 1}, side);
    if (volume({lo, {hi.x + 1, hi.y + 1, hi.z + 1}}) > budget)
        throw std::length_error("geometry brick budget exceeded");
    std::vector<PointQ> result(0);
    for (auto x = lo.x; x <= hi.x; ++x)
        for (auto y = lo.y; y <= hi.y; ++y)
            for (auto z = lo.z; z <= hi.z; ++z)
                result.push_back({x, y, z});
    return result;
}
std::vector<GeometryEditId> relevant_edits(const GeometryView &v, BoxQ b) {
    // MSVC's debug iterators can allocate a proxy even for an empty vector.
    // The size constructor permits that allocation failure to reach the transaction.
    if (v.index.empty()) return std::vector<GeometryEditId>(0);
    const auto side = v.definition.config.brick_q;
    const auto lo = brick_key(b.min, side), hi = brick_key({b.max.x - 1, b.max.y - 1, b.max.z - 1}, side);
    std::set<GeometryEditId> ids;
    // A small filtered index costs less to scan than allocating a list of
    // brick coordinates. Honour the original brick-enumeration budget.
    const BoxQ keys{lo, {hi.x + 1, hi.y + 1, hi.z + 1}};
    if (volume(keys) > v.index.size() || (v.index.size() <= 8 && v.partition_budget >= v.index.size())) {
        for (const auto &[key, unused] : v.index) {
            (void)unused;
            if (contains(keys, key.first) && box_valid(intersection(v.edits.at(key.second).box, b)))
                ids.insert(key.second);
        }
    } else {
        for (auto key : overlapping_bricks(b, side, v.partition_budget)) {
            auto it = v.index.lower_bound({key, {0}});
            while (it != v.index.end() && it->first.first == key) {
                if (box_valid(intersection(v.edits.at(it->first.second).box, b)))
                    ids.insert(it->first.second);
                ++it;
            }
        }
    }
    return {ids.begin(), ids.end()};
}
Material material_at(const GeometryView &v, PointQ p) {
    if (!v.index.empty() && !v.partition_budget)
        throw std::length_error("geometry brick budget exceeded");
    if (!contains(v.definition.config.initial_solid,p)) return Material::Void;
    for (const auto rock:v.definition.rocks)
        if (contains(rock,p)) return Material::Rock;
    if (!v.index.empty()) {
        // A point belongs to one brick. The newest covering edit wins, as in
        // the multi-cell classifier, without building a temporary edit list.
        const auto brick=brick_key(p,v.definition.config.brick_q);
        auto edge=v.index.upper_bound({brick,{std::numeric_limits<std::uint64_t>::max()}});
        while (edge!=v.index.begin()) {
            --edge;
            if (edge->first.first!=brick) break;
            const auto& edit=v.edits.at(edge->first.second);
            if (contains(edit.box,p)) return edit.kind==SoilAction::Excavate ? Material::Void : Material::Soil;
        }
    }
    return initial_chamber_material(v,p);
}
std::uint64_t material_volume(const GeometryView &v, BoxQ b, Material wanted) {
    std::uint64_t total = 0;
    partition(v, b, [&](BoxQ cell, Material m) {
        if (m == wanted)
            total += volume(cell);
    });
    return total;
}
double signed_distance(const GeometryView &v, PointQ p) {
    const auto band = v.definition.config.sdf_band_q;
    const bool solid = material_at(v, p) != Material::Void;
    double nearest = static_cast<double>(band);
    partition(v, around(p, band + 1), [&](BoxQ cell, Material m) {
        if ((m != Material::Void) == solid)
            return;
        const auto dx = std::max({cell.min.x - p.x, 0, p.x - cell.max.x});
        const auto dy = std::max({cell.min.y - p.y, 0, p.y - cell.max.y});
        const auto dz = std::max({cell.min.z - p.z, 0, p.z - cell.max.z});
        nearest =
            std::min(nearest, std::hypot(static_cast<double>(dx), static_cast<double>(dy), static_cast<double>(dz)));
    });
    return (solid ? -nearest : nearest) * v.definition.config.quantum_m;
}
bool clear_sweep(const GeometryView &v, PointQ a, PointQ b, std::int32_t half) {
    if (half < 0 || half > 64)
        return false;
    const auto box = swept_box(a, b, std::max(1, half));
    return material_volume(v, box, Material::Void) == volume(box);
}
namespace {
std::array<double,3> geometry_coordinates(PositionM p,const GeometryConfig& c) {
    return {grid_coordinate(p.x,c.origin_m.x,c.quantum_m),
            grid_coordinate(p.y,c.origin_m.y,c.quantum_m),
            grid_coordinate(p.z,c.origin_m.z,c.quantum_m)};
}
bool segment_overlaps(BoxQ box,const std::array<double,3>& a,const std::array<double,3>& b,
                      const std::array<double,3>& half) {
    const std::array low{box.min.x-half[0],box.min.y-half[1],box.min.z-half[2]};
    const std::array high{box.max.x+half[0],box.max.y+half[1],box.max.z+half[2]};
    double enter=0,exit=1;
    for (std::size_t i=0;i<3;++i) {
        const auto delta=b[i]-a[i];
        if (delta==0) {
            // Bodies can touch a wall without positive-volume overlap. Point
            // membership follows the authority's half-open boxes.
            if (a[i]<low[i] || (half[i]!=0 && a[i]==low[i]) || a[i]>=high[i]) return false;
            continue;
        }
        auto first=(low[i]-a[i])/delta,last=(high[i]-a[i])/delta;
        if (last<first) std::swap(first,last);
        enter=std::max(enter,first);
        exit=std::min(exit,last);
        if (enter>=exit) return false;
    }
    return true;
}
} // namespace
bool intersects_body(BoxQ box,PositionM p,std::int32_t half,const GeometryConfig& config) {
    const auto a=geometry_coordinates(p,config);
    const auto h=static_cast<double>(half);
    return segment_overlaps(box,a,a,{h,h,h});
}
namespace {
bool inside_initial_voids(const GeometryView& v,BoxQ box) {
    if (!box_valid(box)) return true;
    if (!v.definition.rocks.empty() || v.edits.size()>8) return false;
    for (const auto& [id,edit]:v.edits) {
        (void)id;
        if (edit.kind!=SoilAction::Excavate && box_valid(intersection(edit.box,box))) return false;
    }
    const auto& voids=v.definition.voids;
    if (!v.definition.separated_z_bands)
        return std::any_of(voids.begin(),voids.end(),[&](BoxQ open){return encloses(open,box);});
    auto band=std::partition_point(voids.begin(),voids.end(),[&](BoxQ open){return open.max.z<=box.min.z;});
    auto z=box.min.z;
    for (;band!=voids.end() && z<box.max.z;++band) {
        if (band->min.z>z || band->min.x>box.min.x || band->max.x<box.max.x ||
            band->min.y>box.min.y || band->max.y<box.max.y) return false;
        z=band->max.z;
    }
    return z>=box.max.z;
}

bool sweep_clear(const GeometryView& v,PositionM from,PositionM to,const std::array<double,3>& half) {
    const auto& c=v.definition.config;
    const auto a=geometry_coordinates(from,c),b=geometry_coordinates(to,c);
    std::array<std::int32_t,3> low{},high{};
    for (std::size_t i=0;i<3;++i) {
        if (!std::isfinite(a[i]) || !std::isfinite(b[i]) || std::abs(a[i])>1000000 || std::abs(b[i])>1000000)
            return false;
        if (!std::isfinite(half[i]) || half[i]<0 || half[i]>64) return false;
        low[i]=static_cast<std::int32_t>(std::floor(std::min(a[i],b[i])-half[i]))-1;
        high[i]=static_cast<std::int32_t>(std::ceil(std::max(a[i],b[i])+half[i]))+1;
    }
    const auto query=intersection(c.initial_solid,{{low[0],low[1],low[2]},{high[0],high[1],high[2]}});
    if (!box_valid(query)) return true;
    const bool point=half==std::array{0.,0.,0.};
    if (point && a == b && v.partition_budget >= 27 && v.partition_budget >= v.index.size()) {
        // A stationary point occupies one half-open material cell. Its padded
        // query spans at most 3 cells per axis, including nonintegral inputs.
        const PointQ cell{static_cast<std::int32_t>(std::floor(a[0])),
                          static_cast<std::int32_t>(std::floor(a[1])),
                          static_cast<std::int32_t>(std::floor(a[2]))};
        return material_at(v, cell) == Material::Void;
    }
    if (volume(query)<=v.partition_budget && v.index.size()<=v.partition_budget) {
        // A covering box of void proves clearance for every point of the
        // sweep. Include the last endpoint cell even at an exact boundary.
        // The padded query bounds above also bound the exact partition cost.
        const BoxQ envelope{
            {low[0]+1,low[1]+1,low[2]+1},
            {static_cast<int>(std::floor(std::max(a[0],b[0])+half[0]))+1,
             static_cast<int>(std::floor(std::max(a[1],b[1])+half[1]))+1,
             static_cast<int>(std::floor(std::max(a[2],b[2])+half[2]))+1}};
        if (inside_initial_voids(v,intersection(c.initial_solid,envelope))) return true;
    }
    bool clear=true;
    partition(v,query,[&](BoxQ cell,Material material) {
        if (clear && material!=Material::Void &&
            (segment_overlaps(cell,a,b,half) || (point && (segment_overlaps(cell,a,a,half) || segment_overlaps(cell,b,b,half)))))
            clear=false;
    });
    return clear;
}
} // namespace
bool continuous_clear(const GeometryView& v,PositionM from,PositionM to,std::int32_t half) {
    const auto h=static_cast<double>(half);
    return sweep_clear(v,from,to,{h,h,h});
}
bool continuous_box_clear(const GeometryView& v,PositionM from,PositionM to,PositionM half_m) {
    const auto quantum=v.definition.config.quantum_m;
    return sweep_clear(v,from,to,{half_m.x/quantum,half_m.y/quantum,half_m.z/quantum});
}
PointQ spatial_key(PositionM p) {
    // ENGINEERING_FIXTURE: 4 mm buckets. Distance and solid barriers still decide eligibility.
    auto axis = [](double value) {
        const auto n = std::floor(value / 0.004);
        if (!std::isfinite(n) || n < -1000000 || n > 1000000)
            throw std::invalid_argument("spatial index coordinate limit");
        return static_cast<std::int32_t>(n);
    };
    return {axis(p.x), axis(p.y), axis(p.z)};
}
std::vector<PointQ> portal_neighbors(const GeometryView &view, PointQ p, std::int32_t half, const WorldConfig &world) {
    constexpr std::array<PointQ, 6> steps{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    std::vector<PointQ> result(0);
    for (auto delta : steps) {
        const PointQ q{p.x + delta.x, p.y + delta.y, p.z + delta.z};
        const auto a = physical(q, view.definition.config);
        if (a.x < world.min_m.x || a.x > world.max_m.x || a.y < world.min_m.y || a.y > world.max_m.y ||
            a.z < world.min_m.z || a.z > world.max_m.z)
            continue;
        if (clear_sweep(view, p, q, half))
            result.push_back(q);
    }
    return result;
}
bool historical_clear(const GeometryDefinition &d, const GeometryEdits &edits, const EditIndex &index, PositionM a,
                      PositionM b, std::int32_t half, std::size_t budget) {
    const auto qa = quantized(a, d.config), qb = quantized(b, d.config);
    return qa && qb && clear_sweep({d, edits, index, budget}, *qa, *qb, half);
}
void validate_geometry(GeometryDefinition &d, const WorldConfig &world, std::size_t budget) {
    const auto &c = d.config;
    auto bounded = [](BoxQ b) {
        return box_valid(b) && b.min.x >= -100000 && b.min.y >= -100000 && b.min.z >= -100000 && b.max.x <= 100000 &&
               b.max.y <= 100000 && b.max.z <= 100000 && b.max.x - b.min.x <= 4096 && b.max.y - b.min.y <= 4096 &&
               b.max.z - b.min.z <= 4096;
    };
    auto physical_inside = [&](PointQ p) {
        const auto a = physical(p, c);
        return a.x >= world.min_m.x && a.x <= world.max_m.x && a.y >= world.min_m.y && a.y <= world.max_m.y &&
               a.z >= world.min_m.z && a.z <= world.max_m.z;
    };
    if (!std::isfinite(c.quantum_m) || c.quantum_m < 1e-6 || c.quantum_m > 0.01 || !bounded(c.initial_solid) ||
        !physical_inside(c.initial_solid.min) || !physical_inside(c.initial_solid.max) || c.body_half_q < 1 ||
        c.loaded_half_q < c.body_half_q || c.loaded_half_q > 8 || c.reach_q < c.loaded_half_q || c.reach_q > 32 ||
        c.max_patch_extent_q < 1 || c.max_patch_extent_q > 32 || c.brick_q != 8 || c.sample_step_q != 2 ||
        c.sdf_band_q < 1 || c.sdf_band_q > 32 || !c.dry_ug_per_q3 || c.dry_ug_per_q3 > 1000000 ||
        c.water_ug_per_q3 > 1000000 || c.work_duration.milliseconds < 1 || c.move_duration.milliseconds < 1 ||
        c.decision_delay.milliseconds < 1 || c.work_duration.milliseconds > 86400000 ||
        c.move_duration.milliseconds > 86400000 || c.decision_delay.milliseconds > 86400000 ||
        c.dig_energy_nj_per_q3 > 1000000000 || d.voids.size() > 256 || d.rocks.size() > 256)
        throw std::invalid_argument("invalid ENGINEERING_FIXTURE geometry configuration");
    for (auto b : d.voids)
        if (!bounded(b) || !encloses(c.initial_solid, b))
            throw std::invalid_argument("invalid seed void");
    for (auto b : d.rocks) {
        if (!bounded(b) || !encloses(c.initial_solid, b))
            throw std::invalid_argument("invalid immutable rock");
        for (auto a : d.voids)
            if (box_valid(intersection(a, b)))
                throw std::invalid_argument("seed void intersects immutable rock");
    }
    d.separated_z_bands=d.voids.size()>=8 && std::adjacent_find(d.voids.begin(),d.voids.end(),
        [](BoxQ a,BoxQ b){return a.max.z>b.min.z;})==d.voids.end();
    const GeometryEdits edits;
    const EditIndex index;
    (void)material_volume({d, edits, index, budget}, c.initial_solid, Material::Soil);
}
} // namespace antworld::detail
