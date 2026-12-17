#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_set>

namespace amdm {
struct GiftForms { double martial, arcane; };
enum class FormState { Excellent, SlightlyWeakened, Weakened, Suppressed };
inline GiftForms Forms(double r) {
    r = std::isfinite(r) ? std::clamp(r,0.0,1.0) : .5;
    return {1-.15*std::clamp((.35-r)/.35,0.0,1.0),
            1-.15*std::clamp((r-.65)/.35,0.0,1.0)};
}
inline FormState Describe(double f) {
    if (f >= .95) return FormState::Excellent;
    if (f >= .90) return FormState::SlightlyWeakened;
    if (f >= .87) return FormState::Weakened;
    return FormState::Suppressed;
}
struct Practice {
    std::string id;
    double martial{}, arcane{};
    bool meaningful = true;
    bool forced = false;
};
struct GiftSnapshot { double ratio = .5; std::unordered_set<std::string> processed; };
class GiftBalance {
    GiftSnapshot state_{};
public:
    double Ratio() const { return state_.ratio; } // Developer telemetry only.
    GiftForms Current() const { return Forms(state_.ratio); }
    GiftSnapshot Snapshot() const { return state_; }
    bool Restore(const GiftSnapshot& s) {
        if (!std::isfinite(s.ratio) || s.ratio < 0 || s.ratio > 1 || s.processed.count("")) return false;
        state_ = s; return true;
    }
    bool Apply(const Practice& p) {
        if (p.id.empty() || !std::isfinite(p.martial) || !std::isfinite(p.arcane) ||
            p.martial < 0 || p.arcane < 0 || !std::isfinite(p.martial+p.arcane)) return false;
        if (!state_.processed.insert(p.id).second) return false;
        if (!p.meaningful || p.forced || p.martial+p.arcane <= 0) return true;
        const double r = state_.ratio;
        const double target = p.martial/(p.martial+p.arcane);
        const bool towards = (r > .5 && target < r) || (r < .5 && target > r);
        double next = r + (towards ? .35 : .20)*(target-r);
        if (towards && (next-.5)*(r-.5)<0) next = .5;
        state_.ratio = std::clamp(next,0.0,1.0); return true;
    }
    bool Harmony(bool meaningfulMartial, bool meaningfulArcane) const {
        const auto f = Current();
        return meaningfulMartial && meaningfulArcane && f.martial >= .98 && f.arcane >= .98;
    }
    double HybridCostFactor(bool meaningfulMartial, bool meaningfulArcane, bool hybrid) const {
        return hybrid && Harmony(meaningfulMartial, meaningfulArcane) ? .95 : 1.0;
    }
};
}
