#include "ScopeTap.h"
#include "ProgrammeBandTelemetry.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>

namespace {
bool checkBands (double rate)
{
    using Bands = askp::live::ProgrammeBandTelemetry;
    Bands inPhase, antiPhase;
    inPhase.prepare (rate);
    antiPhase.prepare (rate);
    std::array<float, 512> left {}, right {};
    std::array<float, Bands::bandCount> db1 {}, db2 {}, activity1 {}, activity2 {};
    std::uint64_t g1 = 0, g2 = 0;
    std::uint64_t frame = 0;
    constexpr int sizes[] = { 64, 64, 128, 128, 256, 512, 127, 127 };
    for (int block = 0; block < 600; ++block)
    {
        if (block == 300)
        {
            inPhase.reset();
            antiPhase.reset();
            if (inPhase.read (db1, g1) || antiPhase.read (db2, g2)) return false;
        }
        const int n = sizes[block % 8];
        for (int i = 0; i < n; ++i, ++frame)
        {
            const double phase = 2.0 * juce::MathConstants<double>::pi * 1250.0
                               * static_cast<double> (frame) / rate;
            left[static_cast<std::size_t> (i)] = static_cast<float> (0.25 * std::sin (phase));
            right[static_cast<std::size_t> (i)] = -left[static_cast<std::size_t> (i)];
        }
        inPhase.process (left.data(), left.data(), n);
        antiPhase.process (left.data(), right.data(), n);
        if (! inPhase.read (db1, g1) || ! antiPhase.read (db2, g2) || g1 != g2) return false;
        inPhase.readActivity (activity1);
        antiPhase.readActivity (activity2);
        for (std::size_t i = 0; i < Bands::bandCount; ++i)
            if (! std::isfinite (db1[i]) || ! std::isfinite (activity1[i])
                || std::abs (db1[i] - db2[i]) > 0.0001f
                || std::abs (activity1[i] - activity2[i]) > 0.0001f)
                return false;
    }
    return std::distance (db1.begin(), std::max_element (db1.begin(), db1.end())) == 7;
}
} // namespace

int main()
{
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
        if (! checkBands (rate))
        {
            std::cerr << "Production band telemetry failed at " << rate << " Hz\n";
            return 3;
        }

    constexpr int fftOrder = 10;
    constexpr int fftSize = 1 << fftOrder;
    constexpr double sampleRate = 48000.0;
    constexpr double frequency = 1000.0;

    std::array<float, fftSize> sourceLeft {};
    std::array<float, fftSize> sourceRight {};
    for (int sample = 0; sample < fftSize; ++sample)
    {
        const auto phase = 2.0 * juce::MathConstants<double>::pi * frequency
                         * static_cast<double> (sample) / sampleRate;
        sourceLeft[static_cast<std::size_t> (sample)] = static_cast<float> (0.25 * std::sin (phase));
        sourceRight[static_cast<std::size_t> (sample)] = -sourceLeft[static_cast<std::size_t> (sample)];
    }

    askp::ScopeTap tap;
    tap.setEnabled (true);
    tap.push (sourceLeft.data(), sourceRight.data(), fftSize);

    std::array<float, fftSize> capturedLeft {};
    std::array<float, fftSize> capturedRight {};
    const auto captured = tap.consumeLatest (capturedLeft.data(), capturedRight.data(), fftSize);
    if (captured != fftSize)
    {
        std::cerr << "ScopeTap capture failed: " << captured << '\n';
        return 1;
    }

    std::array<float, fftSize * 2> leftFft {};
    std::array<float, fftSize * 2> rightFft {};
    float collapsedPeak = 0.0f;
    for (int sample = 0; sample < fftSize; ++sample)
    {
        leftFft[static_cast<std::size_t> (sample)] = capturedLeft[static_cast<std::size_t> (sample)];
        rightFft[static_cast<std::size_t> (sample)] = capturedRight[static_cast<std::size_t> (sample)];
        collapsedPeak = std::max (collapsedPeak, std::abs (0.5f
            * (capturedLeft[static_cast<std::size_t> (sample)]
             + capturedRight[static_cast<std::size_t> (sample)])));
    }

    juce::dsp::WindowingFunction<float> window (
        fftSize, juce::dsp::WindowingFunction<float>::hann, true);
    window.multiplyWithWindowingTable (leftFft.data(), fftSize);
    window.multiplyWithWindowingTable (rightFft.data(), fftSize);
    juce::dsp::FFT fft (fftOrder);
    fft.performFrequencyOnlyForwardTransform (leftFft.data());
    fft.performFrequencyOnlyForwardTransform (rightFft.data());

    const auto targetBin = juce::roundToInt (frequency * fftSize / sampleRate);
    const auto leftMagnitude = leftFft[static_cast<std::size_t> (targetBin)];
    const auto rightMagnitude = rightFft[static_cast<std::size_t> (targetBin)];
    const auto stereoMagnitude = std::sqrt (0.5f
        * (leftMagnitude * leftMagnitude + rightMagnitude * rightMagnitude));

    if (collapsedPeak > 1.0e-6f || stereoMagnitude < 10.0f)
    {
        std::cerr << "Anti-phase programme was not preserved: mono=" << collapsedPeak
                  << " stereoFFT=" << stereoMagnitude << '\n';
        return 2;
    }

    std::cout << "SC220 programme analyzer anti-phase audit passed\n";
    return 0;
}
