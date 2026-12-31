#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

#include <gtest/gtest.h>

#include "Kepler.hpp"
#include "LinearAlgebra.hpp"

using namespace Crowy;

namespace
{
    const OrbitalElements& ElementsOf(StrView name) {
        return ORBIT_BODIES[OrbitBodyIndex(name)].elements;
    }

    f64 LongitudeDeg(Vec3d p) {
        return NormalizeDegrees(toDegree(std::atan2(p.y, p.x)));
    }

    f64 Distance(Vec3d lhs, Vec3d rhs) {
        return norm(lhs - rhs);
    }

    f64 PerihelionDay(const OrbitalElements& el) {
        return (el.varpi - el.L0) / MeanMotionDegPerDay(el);
    }

    constexpr std::array<f64, 7>
        SAMPLE_DAYS{-73048.0, -6000.0, -1.5, 0.0, 1.5, 6000.0, 73048.0};
}

TEST(Kepler, SunHasNoOrbit) {
    const auto& sun = ORBIT_BODIES[ORBIT_SUN_INDEX].elements;

    EXPECT_EQ(MeanMotionDegPerDay(sun), 0.0);
    EXPECT_EQ(PeriodDays(sun), 0.0);

    for(const auto day: SAMPLE_DAYS) {
        const auto p = OrbitPosition(ORBIT_SUN_INDEX, day);
        EXPECT_EQ(p.x, 0.0);
        EXPECT_EQ(p.y, 0.0);
        EXPECT_EQ(p.z, 0.0);
    }
}

TEST(Kepler, SunBorrowsEarthTrailLength) {
    EXPECT_EQ(
        TrailPeriodDays(ORBIT_SUN_INDEX),
        TrailPeriodDays(ORBIT_EARTH_INDEX)
    );

    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        EXPECT_EQ(TrailPeriodDays(b), PeriodDays(ORBIT_BODIES[b].elements))
            << ORBIT_BODIES[b].name;
    }
}

TEST(Kepler, MeanMotionAndPeriodAgree) {
    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        const auto& el = ORBIT_BODIES[b].elements;

        EXPECT_NEAR(MeanMotionDegPerDay(el) * PeriodDays(el), 360.0, 1e-9)
            << ORBIT_BODIES[b].name;
    }
}

TEST(Kepler, DerivedPeriodsMatchPublished) {
    EXPECT_NEAR(PeriodDays(ElementsOf("Mercury")), 87.969, 0.05);
    EXPECT_NEAR(PeriodDays(ElementsOf("Venus")), 224.701, 0.05);
    EXPECT_NEAR(PeriodDays(ElementsOf("Earth")), 365.256, 0.05);
    EXPECT_NEAR(PeriodDays(ElementsOf("Mars")), 686.980, 0.20);
    EXPECT_NEAR(PeriodDays(ElementsOf("Neptune")) / 365.25, 164.8, 0.5);
}

TEST(Kepler, MeanAnomalyStaysNormalized) {
    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        for(const auto day: SAMPLE_DAYS) {
            const auto M = MeanAnomalyDeg(ORBIT_BODIES[b].elements, day);

            EXPECT_GE(M, -180.0) << ORBIT_BODIES[b].name << " @ " << day;
            EXPECT_LT(M, 180.0) << ORBIT_BODIES[b].name << " @ " << day;
        }
    }
}

TEST(Kepler, MeanLongitudeWrapsFreely) {
    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        auto plus = ORBIT_BODIES[b].elements;
        plus.L0 += 360.0;
        auto minus = ORBIT_BODIES[b].elements;
        minus.L0 -= 720.0;

        for(const auto day: SAMPLE_DAYS) {
            const auto expected = OrbitPosition(ORBIT_BODIES[b].elements, day);

            EXPECT_LT(Distance(OrbitPosition(plus, day), expected), 1e-9)
                << ORBIT_BODIES[b].name << " @ " << day;
            EXPECT_LT(Distance(OrbitPosition(minus, day), expected), 1e-9)
                << ORBIT_BODIES[b].name << " @ " << day;
        }
    }
}

TEST(Kepler, NewtonConverges) {
    constexpr u32 STEPS = 2048;

    u32 worst = 0;
    CStr worstBody = ORBIT_BODIES[0].name;

    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        const auto& el = ORBIT_BODIES[b].elements;

        for(u32 s = 0; s < STEPS; ++s) {
            const auto M = (-std::numbers::pi_v<f64>)+2.0 *
                           std::numbers::pi_v<f64> * s / STEPS;
            const auto solved = SolveEccentricAnomaly(M, el.e);

            const auto residual =
                std::abs(solved.value - el.e * std::sin(solved.value) - M);
            EXPECT_LT(residual, KEPLER_TOLERANCE)
                << ORBIT_BODIES[b].name << " M=" << M;
            ASSERT_LT(solved.iterations, KEPLER_MAX_ITERATIONS)
                << ORBIT_BODIES[b].name << " M=" << M;

            if(solved.iterations > worst) {
                worst = solved.iterations;
                worstBody = ORBIT_BODIES[b].name;
            }
        }
    }

    EXPECT_LE(worst, 6) << "worst body: " << worstBody;
    std::printf(
        "[ INFO     ] worst Newton iteration count: %u (%s)\n",
        worst,
        worstBody
    );
}

TEST(Kepler, RadiusStaysBetweenPerihelionAndAphelion) {
    constexpr u32 STEPS = 4096;

    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        const auto& el = ORBIT_BODIES[b].elements;
        const auto period = PeriodDays(el);

        const auto perihelion = el.a * (1.0 - el.e);
        const auto aphelion = el.a * (1.0 + el.e);

        auto minR = aphelion * 2.0;
        auto maxR = 0.0;
        for(u32 s = 0; s < STEPS; ++s) {
            const auto r = norm(OrbitPosition(el, period * s / STEPS));
            minR = std::min(minR, r);
            maxR = std::max(maxR, r);

            EXPECT_GE(r, perihelion - 1e-9) << ORBIT_BODIES[b].name;
            EXPECT_LE(r, aphelion + 1e-9) << ORBIT_BODIES[b].name;
        }

        EXPECT_NEAR(minR, perihelion, perihelion * 1e-4)
            << ORBIT_BODIES[b].name;
        EXPECT_NEAR(maxR, aphelion, aphelion * 1e-4) << ORBIT_BODIES[b].name;
    }
}

TEST(Kepler, ClosesAfterOnePeriod) {
    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        const auto& el = ORBIT_BODIES[b].elements;
        const auto period = PeriodDays(el);

        for(const auto day: SAMPLE_DAYS) {
            EXPECT_LT(
                Distance(
                    OrbitPosition(el, day),
                    OrbitPosition(el, day + period)
                ),
                1e-9
            ) << ORBIT_BODIES[b].name
              << " @ " << day;
        }
    }
}

TEST(Kepler, InclinationShowsUpInZ) {
    const auto& earth = ORBIT_BODIES[ORBIT_EARTH_INDEX].elements;
    ASSERT_EQ(earth.i, 0.0);

    constexpr u32 STEPS = 256;
    const auto earthPeriod = PeriodDays(earth);
    for(u32 s = 0; s < STEPS; ++s) {
        EXPECT_EQ(OrbitPosition(earth, earthPeriod * s / STEPS).z, 0.0);
    }

    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        if(b == ORBIT_EARTH_INDEX)
            continue;

        const auto& el = ORBIT_BODIES[b].elements;
        const auto period = PeriodDays(el);
        const auto limit = el.a * (1.0 + el.e) * std::sin(toRadian(el.i));

        auto peak = 0.0;
        for(u32 s = 0; s < STEPS; ++s) {
            peak = std::max(
                peak,
                std::abs(OrbitPosition(el, period * s / STEPS).z)
            );
        }

        EXPECT_LE(peak, limit + 1e-9) << ORBIT_BODIES[b].name;
        EXPECT_GT(peak, limit * 0.5) << ORBIT_BODIES[b].name;
    }
}

// the published row has varpi == Omega for Saturn
TEST(Kepler, SaturnPerihelionSitsOnItsNode) {
    const auto& saturn = ElementsOf("Saturn");
    ASSERT_EQ(saturn.varpi, saturn.Omega);

    const auto p = OrbitPosition(saturn, PerihelionDay(saturn));
    EXPECT_NEAR(p.z, 0.0, 1e-9);

    const auto& mercury = ElementsOf("Mercury");
    const auto q = OrbitPosition(mercury, PerihelionDay(mercury));
    EXPECT_GT(std::abs(q.z), 0.01);
}

TEST(Kepler, EarthReachesEquinoxOnSchedule) {
    // 2000-03-20 07:35 UTC, in days from J2000
    constexpr f64 MARCH_EQUINOX_2000 = 78.816;

    const auto earth = OrbitPosition(ORBIT_EARTH_INDEX, MARCH_EQUINOX_2000);

    EXPECT_NEAR(std::abs(LongitudeDeg(earth)), 180.0, 0.2);

    const Vec3d sunFromEarth = Vec3d{} - earth;
    EXPECT_NEAR(LongitudeDeg(sunFromEarth), 0.0, 0.2);

    const auto june = OrbitPosition(
        ORBIT_EARTH_INDEX,
        MARCH_EQUINOX_2000 +
            PeriodDays(ORBIT_BODIES[ORBIT_EARTH_INDEX].elements) / 4
    );
    EXPECT_NEAR(LongitudeDeg(june), -90.0, 2.5);
}

TEST(Kepler, SampleOrbitsMatchesIndividualCalls) {
    std::array<Vec3d, ORBIT_BODY_COUNT> sampled{};

    for(const auto day: SAMPLE_DAYS) {
        SampleOrbits(day, sampled);

        for(u32 b = 0; b < ORBIT_BODY_COUNT; ++b) {
            EXPECT_EQ(Distance(sampled[b], OrbitPosition(b, day)), 0.0)
                << ORBIT_BODIES[b].name << " @ " << day;
        }
    }
}

TEST(KeplerPhase, ReconstructsMeanAnomaly) {
    constexpr f64 DAY_PER_SAMPLE = 1.0;
    constexpr u32 STEPS = ORBIT_PHASE_MAX_STEPS;

    f64 worstDeg = 0.0;
    CStr worstBody = ORBIT_BODIES[0].name;

    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        const auto& el = ORBIT_BODIES[b].elements;
        const f64 startDay = 60000.0;
        const auto phase = MakePhaseGPU(el, startDay, DAY_PER_SAMPLE);

        for(u32 i = 0; i < STEPS; i += 337) {
            const auto expected =
                MeanAnomalyDeg(el, startDay + i * DAY_PER_SAMPLE);
            const auto actual = toDegree(PhaseToRadians(phase, i));

            const auto delta = std::abs(NormalizeDegrees(actual - expected));
            if(delta > worstDeg) {
                worstDeg = delta;
                worstBody = ORBIT_BODIES[b].name;
            }
        }
    }

    std::printf(
        "[ INFO     ] worst fixed-point phase error: %.3e deg (%s)\n",
        worstDeg,
        worstBody
    );
    EXPECT_LT(worstDeg, 1e-4);
}

TEST(KeplerPhase, BlockSplitBeatsFlatStepping) {
    const auto& el = ElementsOf("Mercury");
    const auto phase = MakePhaseGPU(el, 0.0, 1.0);

    constexpr u32 INDEX = ORBIT_PHASE_MAX_STEPS - 1;

    const auto expected = MeanAnomalyDeg(el, INDEX);
    const auto split = toDegree(PhaseToRadians(phase, INDEX));
    const auto flat = 360.0 *
                      static_cast<f64>(
                          static_cast<i32>(phase.phase0 + phase.perStep * INDEX)
                      ) /
                      4294967296.0;

    const auto splitError = std::abs(NormalizeDegrees(split - expected));
    const auto flatError = std::abs(NormalizeDegrees(flat - expected));

    std::printf(
        "[ INFO     ] phase error at %u steps: split %.3e deg, flat %.3e deg\n",
        INDEX,
        splitError,
        flatError
    );
    EXPECT_LT(splitError, flatError);
}

TEST(KeplerPhase, ElementsGPUMatchTheTable) {
    for(u32 b = 1; b < ORBIT_BODY_COUNT; ++b) {
        const auto& el = ORBIT_BODIES[b].elements;
        const auto gpu = MakeElementsGPU(el);

        EXPECT_FLOAT_EQ(gpu.a, static_cast<f32>(el.a)) << ORBIT_BODIES[b].name;
        EXPECT_FLOAT_EQ(gpu.e, static_cast<f32>(el.e)) << ORBIT_BODIES[b].name;

        EXPECT_NEAR(
            gpu.cosPeri * gpu.cosPeri + gpu.sinPeri * gpu.sinPeri,
            1.0f,
            1e-6f
        );
        EXPECT_NEAR(
            gpu.cosInc * gpu.cosInc + gpu.sinInc * gpu.sinInc,
            1.0f,
            1e-6f
        );
        EXPECT_NEAR(
            gpu.cosNode * gpu.cosNode + gpu.sinNode * gpu.sinNode,
            1.0f,
            1e-6f
        );
    }
}
