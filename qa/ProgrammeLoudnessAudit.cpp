#include "live/ProgrammeLoudnessIntegrator.h"

#include <array>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <iostream>

namespace {
void feedSeconds (askp::live::ProgrammeLoudnessIntegrator& meter,
                  double lufs, double seconds, double sampleRate)
{
    const auto energy = askp::live::ProgrammeLoudnessIntegrator::energyFromLufs (lufs);
    const auto frames = static_cast<int> (std::lround (seconds * sampleRate));
    for (int frame = 0; frame < frames; ++frame)
        meter.processFrame (energy);
}

bool near (float actual, float expected, float tolerance)
{
    return std::abs (actual - expected) <= tolerance;
}

// Independent legacy linear histogram reference, fed one constant-energy
// 100 ms segment at a time. Compare every completed overlapping block.
bool checkHistogramParity (double rate)
{
    using Meter = askp::live::ProgrammeLoudnessIntegrator;
    Meter meter;
    meter.prepare (rate);
    constexpr int bins = static_cast<int> ((10.0f - (-70.0f)) / 0.1f);
    std::array<double, bins> energies {};
    std::array<std::uint64_t, bins> counts {};
    std::array<double, 4> segments {};
    std::uint32_t rng = 0x12345678u;
    std::uint64_t accepted = 0;
    float integrated = -120.0f;
    const int hop = static_cast<int> (std::lround (rate * 0.1));
    for (int i = 0; i < 2400; ++i)
    {
        if (i == 1200)
        {
            meter.reset();
            energies.fill (0.0);
            counts.fill (0);
            segments.fill (0.0);
            accepted = 0;
            integrated = -120.0f;
        }
        rng = rng * 1664525u + 1013904223u;
        const double lufs = i % 19 < 5 ? -80.0 : -69.95 + (rng % 7800) * 0.01;
        const double energy = Meter::energyFromLufs (lufs);
        double sum = 0.0;
        for (int j = 0; j < hop; ++j)
        {
            meter.processFrame (energy);
            sum += energy;
        }
        const int epoch = i % 1200;
        segments[static_cast<std::size_t> (epoch % 4)] = sum;
        float momentary = -120.0f;
        if (epoch >= 3)
        {
            double blockSum = 0.0;
            for (const auto value : segments) blockSum += value;
            const double mean = blockSum / (4 * hop);
            momentary = Meter::lufsFromEnergy (mean);
            if (momentary >= -70.0f)
            {
                const int bin = std::clamp (static_cast<int> ((momentary + 70.0f) / 0.1f), 0, bins - 1);
                energies[static_cast<std::size_t> (bin)] += mean;
                ++counts[static_cast<std::size_t> (bin)];
                ++accepted;
                double totalEnergy = 0.0;
                std::uint64_t totalCount = 0;
                for (int k = 0; k < bins; ++k)
                {
                    totalEnergy += energies[static_cast<std::size_t> (k)];
                    totalCount += counts[static_cast<std::size_t> (k)];
                }
                const float threshold = std::max (-70.0f,
                    Meter::lufsFromEnergy (totalEnergy / static_cast<double> (totalCount)) - 10.0f);
                double gatedEnergy = 0.0;
                std::uint64_t gatedCount = 0;
                for (int k = 0; k < bins; ++k)
                {
                    const float centre = -70.0f + (static_cast<float> (k) + 0.5f) * 0.1f;
                    if (centre + 0.1f * 0.5f < threshold) continue;
                    gatedEnergy += energies[static_cast<std::size_t> (k)];
                    gatedCount += counts[static_cast<std::size_t> (k)];
                }
                integrated = gatedCount ? Meter::lufsFromEnergy (
                    gatedEnergy / static_cast<double> (gatedCount)) : -120.0f;
            }
        }
        if (! near (meter.integratedLufs(), integrated, 0.0001f)
            || ! near (meter.momentaryLufs(), momentary, 0.0001f)
            || meter.blockCount() != accepted)
        {
            std::cerr << "Histogram parity failed at " << rate << " Hz, segment " << i << '\n';
            return false;
        }
    }
    return true;
}
} // namespace

int main()
{
    constexpr double sampleRate = 48000.0;
    askp::live::ProgrammeLoudnessIntegrator meter;
    meter.prepare (sampleRate);

    feedSeconds (meter, -14.0, 10.0, sampleRate);
    if (! meter.ready() || ! near (meter.integratedLufs(), -14.0f, 0.06f))
    {
        std::cerr << "constant programme failed: " << meter.integratedLufs() << '\n';
        return 1;
    }

    // Material sixty LU below the programme is above the absolute gate but
    // below the relative gate, so it must not drag the integrated result down.
    feedSeconds (meter, -60.0, 10.0, sampleRate);
    if (! near (meter.integratedLufs(), -14.0f, 0.10f))
    {
        std::cerr << "relative gate failed: " << meter.integratedLufs() << '\n';
        return 2;
    }

    meter.reset();
    feedSeconds (meter, -80.0, 5.0, sampleRate);
    if (meter.ready() || meter.blockCount() != 0 || meter.integratedLufs() > -100.0f)
    {
        std::cerr << "absolute gate failed: " << meter.integratedLufs() << '\n';
        return 3;
    }

    for (const double rate : { 44100.0, 48000.0, 96000.0 })
        if (! checkHistogramParity (rate))
            return 4;

    std::cout << "SC220 loudness integrator audit passed\n";
    return 0;
}
