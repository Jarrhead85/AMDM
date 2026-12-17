#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace amdm {
struct Vec2 { double x{}, y{}; };
enum class Direction { Right, DownRight, Down, DownLeft, Left, UpLeft, Up, UpRight };
enum class Amplitude { Short, Medium, Long };
struct Gesture { Direction direction; Amplitude amplitude; double extent; };
struct GestureSettings { double deadZone = 0.12; double medium = 0.45; double longStroke = 0.85; int sectors = 4; };
// Input units are calibrated gesture-space deltas, not screen pixels or velocity.
// Screen y positive = down. Net displacement, not total travel, selects sector.
class GestureAccumulator {
    Vec2 sum_{};
public:
    Vec2 Displacement() const { return sum_; }
    void Reset() { sum_ = {}; }
    bool Add(Vec2 delta) {
        if (!std::isfinite(delta.x) || !std::isfinite(delta.y)) return false;
        const Vec2 next{sum_.x+delta.x, sum_.y+delta.y};
        if (!std::isfinite(next.x) || !std::isfinite(next.y)) return false;
        sum_ = next; return true;
    }
    std::optional<Gesture> Resolve(const GestureSettings& s = {}) const {
        if ((s.sectors != 4 && s.sectors != 8) || !std::isfinite(s.deadZone) ||
            !std::isfinite(s.medium) || !std::isfinite(s.longStroke) ||
            s.deadZone <= 0 || s.medium <= s.deadZone || s.longStroke <= s.medium) return {};
        const double extent = std::hypot(sum_.x, sum_.y);
        if (!std::isfinite(extent) || extent < s.deadZone) return {};
        constexpr double pi = 3.14159265358979323846;
        const double angle = std::atan2(sum_.y, sum_.x);
        const auto sector = static_cast<int>(std::floor(angle / (2*pi/s.sectors) + .5 + 1e-12));
        const int index = ((sector % s.sectors + s.sectors) % s.sectors) * (8/s.sectors);
        return Gesture{static_cast<Direction>(index), extent >= s.longStroke ? Amplitude::Long :
            extent >= s.medium ? Amplitude::Medium : Amplitude::Short, extent};
    }
};

enum class InputContext { Camera, Attack, Guard, Magic, Menu };
// One owner. Menu/focus loss invalidate pending input; release is explicit.
class InputArbiter {
    InputContext owner_ = InputContext::Camera;
public:
    InputContext Owner() const { return owner_; }
    bool Acquire(InputContext next) {
        if (next == InputContext::Camera) return false;
        if (next == InputContext::Menu) { owner_ = next; return true; }
        if (owner_ != InputContext::Camera) return false;
        owner_ = next; return true;
    }
    bool Release(InputContext expected) {
        if (owner_ != expected || expected == InputContext::Camera) return false;
        owner_ = InputContext::Camera; return true;
    }
    void LoseFocus() { if (owner_ != InputContext::Menu) owner_ = InputContext::Camera; }
};

enum class AttackPhase { Idle, Windup, Release, Active, Recovery };
struct AttackTiming { double release = .12, active = .18, recovery = .30; };
class AttackMachine {
    AttackPhase phase_ = AttackPhase::Idle;
    double elapsed_ = 0;
    AttackTiming timing_{};
    void Enter(AttackPhase phase) { phase_ = phase; elapsed_ = 0; }
    double Duration() const {
        switch (phase_) {
            case AttackPhase::Release: return timing_.release;
            case AttackPhase::Active: return timing_.active;
            case AttackPhase::Recovery: return timing_.recovery;
            default: return 0;
        }
    }
public:
    AttackPhase Phase() const { return phase_; }
    double PhaseProgress() const { const double duration = Duration(); return duration > 0 ? std::clamp(elapsed_/duration, 0.0, 1.0) : 0.0; }
    bool Begin() { if (phase_ != AttackPhase::Idle) return false; Enter(AttackPhase::Windup); return true; }
    bool Cancel() { if (phase_ != AttackPhase::Windup) return false; Enter(AttackPhase::Idle); return true; }
    bool Commit(AttackTiming timing = {}) {
        if (phase_ != AttackPhase::Windup || !std::isfinite(timing.release) ||
            !std::isfinite(timing.active) || !std::isfinite(timing.recovery) ||
            timing.release <= 0 || timing.active <= 0 || timing.recovery <= 0) return false;
        timing_ = timing; Enter(AttackPhase::Release); return true;
    }
    bool Obstacle() {
        if (phase_ != AttackPhase::Release && phase_ != AttackPhase::Active) return false;
        Enter(AttackPhase::Recovery); return true;
    }
    // For the portable spike only. UE must sample contact geometry before stepping past active windows.
    bool Advance(double dt) { return Advance(dt, [](AttackPhase) {}); }
    template<typename Observer>
    bool Advance(double dt, Observer observer) {
        if (!std::isfinite(dt) || dt < 0) return false;
        while (phase_ == AttackPhase::Release || phase_ == AttackPhase::Active || phase_ == AttackPhase::Recovery) {
            const double remaining = std::max(0.0, Duration()-elapsed_);
            if (dt + 1e-12 < remaining) { elapsed_ += dt; break; }
            dt = std::max(0.0, dt-remaining);
            Enter(phase_ == AttackPhase::Release ? AttackPhase::Active :
                  phase_ == AttackPhase::Active ? AttackPhase::Recovery : AttackPhase::Idle);
            observer(phase_);
        }
        return true;
    }
};
}
