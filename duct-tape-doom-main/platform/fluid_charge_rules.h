#ifndef HELLFORGE_FLUID_CHARGE_RULES_H
#define HELLFORGE_FLUID_CHARGE_RULES_H

#include <algorithm>
#include <cstdint>

namespace doomcharge {

inline constexpr int minChargeTics = 18;
inline constexpr int maxChargeTics = 49;
inline constexpr int recoveryTics = 21;

inline constexpr int minCells = 5;
inline constexpr int maxCells = 15;

enum class Profile : std::uint8_t {
    Ion = 0,
    Thermal = 1
};

enum class Phase : std::uint8_t {
    Idle,
    Charging,
    ReleasePending,
    Recovery
};

constexpr int cost(int age) {
    if (age < minChargeTics)
        return 0;

    age = std::clamp(
        age, minChargeTics, maxChargeTics
    );

    const int span =
        maxChargeTics - minChargeTics;

    return minCells +
        (
            (age - minChargeTics) *
            (maxCells - minCells) +
            span - 1
        ) / span;
}

constexpr int affordableAge(int cells) {
    if (cells < minCells)
        return 0;

    if (cells >= maxCells)
        return maxChargeTics;

    return minChargeTics +
        (cells - minCells) *
        (maxChargeTics - minChargeTics) /
        (maxCells - minCells);
}

constexpr int chargePercent(int age) {
    return std::clamp(
        age * 100 / maxChargeTics,
        0, 100
    );
}

constexpr int powerPercent(int age) {
    return std::clamp(
        (age - minChargeTics) * 100 /
        (maxChargeTics - minChargeTics),
        0, 100
    );
}

struct Charge {
    Phase phase = Phase::Idle;

    Profile selected = Profile::Thermal;
    Profile locked = Profile::Thermal;

    int age = 0;
    int recovery = 0;

    unsigned serial = 0;

    bool fireReleaseRequired = false;
};

struct Input {
    bool eligible = false;
    bool ready = false;

    bool pressed = false;
    bool released = false;
    bool held = false;
    bool primaryHeld = false;

    int cells = 0;
};

inline void cancel(Charge &s) {
    s.phase = Phase::Idle;
    s.age = 0;
    s.recovery = 0;
}

inline void tick(Charge &s, const Input &in) {
    if (!in.eligible) {
        s.fireReleaseRequired |= s.phase != Phase::Idle && in.primaryHeld;
        cancel(s);
        return;
    }

    if (!in.primaryHeld &&
        s.phase == Phase::Idle) {
        s.fireReleaseRequired = false;
    }

    if (s.phase == Phase::Recovery) {
        s.fireReleaseRequired |= in.primaryHeld;

        if (--s.recovery <= 0) {
            s.phase = Phase::Idle;
            s.recovery = 0;
        }

        return;
    }

    if (s.phase == Phase::ReleasePending)
        return;

    if (s.phase == Phase::Idle) {
        if (!in.pressed ||
            !in.held ||
            !in.ready ||
            in.cells < minCells)
            return;

        s.locked = s.selected;
        s.phase = Phase::Charging;
        s.age = 0;

        s.fireReleaseRequired =
            in.primaryHeld;

        ++s.serial;
        return;
    }

    if (s.phase == Phase::Charging) {
        s.fireReleaseRequired |= in.primaryHeld;

        if (in.cells < minCells) {
            cancel(s);
            return;
        }

        const int limit =
            affordableAge(in.cells);

        s.age = std::min(s.age, limit);

        if (in.released) {
            if (s.age >= minChargeTics &&
                cost(s.age) <= in.cells &&
                in.ready) {
                s.phase = Phase::ReleasePending;
            }
            else {
                const bool block =
                    s.fireReleaseRequired;

                cancel(s);

                s.fireReleaseRequired = block;
            }

            return;
        }

        if (!in.held) {
            cancel(s);
            return;
        }

        s.age = std::min(
            s.age + 1,
            limit
        );
    }
}

inline void beginRecovery(Charge &s) {
    s.phase = Phase::Recovery;
    s.recovery = recoveryTics;
}

inline bool blocksPrimary(const Charge &s) {
    return s.phase != Phase::Idle ||
           s.fireReleaseRequired;
}

} // namespace doomcharge

#endif
