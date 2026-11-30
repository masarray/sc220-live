#include "PcAudioLoopbackCapture.h"
#include "AdaptiveClockController.h"

#include <algorithm>
#include <cmath>
#include <vector>

#if JUCE_WINDOWS
 #include <Windows.h>
 #include <audioclient.h>
 #include <propkeydef.h>
 #include <functiondiscoverykeys_devpkey.h>
 #include <ksmedia.h>
 #include <mmdeviceapi.h>
 #include <propsys.h>
 #include <propvarutil.h>
 #include <wrl/client.h>
#endif

namespace askp::live {
namespace {
float peakToDb (float value) noexcept
{
    return juce::Decibels::gainToDecibels (juce::jmax (value, 1.0e-9f), -120.0f);
}

juce::String normaliseEndpointName (juce::String value)
{
    value = value.trim().toUpperCase();
    value = value.replace ("SPEAKERS", "")
                 .replace ("HEADPHONES", "")
                 .replace ("DEFAULT", "")
                 .replace ("WASAPI", "");
    return value.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
}

#if JUCE_WINDOWS
using Microsoft::WRL::ComPtr;

struct ScopedComInitialiser
{
    ScopedComInitialiser()
    {
        result = CoInitializeEx (nullptr, COINIT_MULTITHREADED);
        shouldUninitialise = SUCCEEDED (result);
    }

    ~ScopedComInitialiser()
    {
        if (shouldUninitialise)
            CoUninitialize();
    }

    bool usable() const noexcept
    {
        return SUCCEEDED (result) || result == RPC_E_CHANGED_MODE;
    }

    HRESULT result = E_FAIL;
    bool shouldUninitialise = false;
};

juce::String getDeviceId (IMMDevice& device)
{
    LPWSTR id = nullptr;
    juce::String result;
    if (SUCCEEDED (device.GetId (&id)) && id != nullptr)
        result = juce::String (id);
    if (id != nullptr)
        CoTaskMemFree (id);
    return result;
}

juce::String getDeviceFriendlyName (IMMDevice& device)
{
    ComPtr<IPropertyStore> properties;
    if (FAILED (device.OpenPropertyStore (STGM_READ, properties.GetAddressOf())))
        return {};

    PROPVARIANT value;
    PropVariantInit (&value);
    juce::String result;
    if (SUCCEEDED (properties->GetValue (PKEY_Device_FriendlyName, &value))
        && value.vt == VT_LPWSTR && value.pwszVal != nullptr)
        result = juce::String (value.pwszVal);
    PropVariantClear (&value);
    return result;
}

bool isFloatFormat (const WAVEFORMATEX& format) noexcept
{
    if (format.wFormatTag == WAVE_FORMAT_IEEE_FLOAT)
        return true;

    if (format.wFormatTag != WAVE_FORMAT_EXTENSIBLE
        || format.cbSize < sizeof (WAVEFORMATEXTENSIBLE) - sizeof (WAVEFORMATEX))
        return false;

    const auto& extensible = reinterpret_cast<const WAVEFORMATEXTENSIBLE&> (format);
    return extensible.SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
}

float readPcmSample (const BYTE* frame, int channel, const WAVEFORMATEX& format) noexcept
{
    const int bytesPerSample = juce::jmax (1, static_cast<int> (format.wBitsPerSample) / 8);
    const BYTE* sample = frame + channel * bytesPerSample;

    if (isFloatFormat (format) && format.wBitsPerSample == 32)
        return juce::jlimit (-1.0f, 1.0f, *reinterpret_cast<const float*> (sample));

    if (format.wBitsPerSample == 16)
        return static_cast<float> (*reinterpret_cast<const int16_t*> (sample)) / 32768.0f;

    if (format.wBitsPerSample == 24)
    {
        int32_t value = static_cast<int32_t> (sample[0])
                      | (static_cast<int32_t> (sample[1]) << 8)
                      | (static_cast<int32_t> (sample[2]) << 16);
        if ((value & 0x00800000) != 0)
            value |= static_cast<int32_t> (0xff000000);
        return static_cast<float> (value) / 8388608.0f;
    }

    if (format.wBitsPerSample == 32)
        return static_cast<float> (*reinterpret_cast<const int32_t*> (sample)) / 2147483648.0f;

    return 0.0f;
}
#endif
} // namespace

PcAudioLoopbackCapture::PcAudioLoopbackCapture (EndpointInterlock* interlock)
    : juce::Thread ("SC220 Live PC Audio Loopback"), endpointInterlock (interlock)
{
}

PcAudioLoopbackCapture::~PcAudioLoopbackCapture()
{
    stop();
}

void PcAudioLoopbackCapture::prepare (double targetSampleRate, int fifoDurationMs,
                                      juce::String excludedPlayback)
{
    preparedForCapture = false;
    stop();
    // Stop the producer, close reader admission, then wait only on the
    // lifecycle/control side. Never resize a buffer used by an ASIO reader.
    const auto deadline = juce::Time::getMillisecondCounterHiRes() + 250.0;
    while (! readGate.drained())
    {
        if (juce::Time::getMillisecondCounterHiRes() >= deadline)
        {
            setError ("PC Audio buffer is still in use; capture reconfiguration deferred.");
            return;
        }
        juce::Thread::sleep (1);
    }
    if (isThreadRunning())
    {
        setError ("PC Audio worker did not exit; capture reconfiguration deferred.");
        return;
    }

    const auto safeRate = juce::jlimit (8000.0, 384000.0, targetSampleRate);
    const auto capacity = juce::jmax (4096,
        juce::roundToInt (safeRate * juce::jlimit (250, 4000, fifoDurationMs) / 1000.0));

    excludedPrimaryPlayback = std::move (excludedPlayback);
    endpointGeneration.advance();
    targetRate.store (safeRate);
    ringBuffer.setSize (2, capacity, false, true, false);
    ringBuffer.clear();
    fifo.setTotalSize (capacity);
    fifo.reset();
    captureSampleRate.store (0.0);
    peakL.store (-120.0f);
    peakR.store (-120.0f);
    underflowCount.store (0);
    overflowCount.store (0);
    discardRequested.store (false, std::memory_order_release);
    capturePrimed.store (false, std::memory_order_release);
    consumerBlockFrames.store (0, std::memory_order_relaxed);
    driftResetRequested.store (false, std::memory_order_release);
    currentDriftPpm.store (0.0, std::memory_order_relaxed);
    preparedForCapture = true;
}

bool PcAudioLoopbackCapture::start()
{
#if JUCE_WINDOWS
    if (! preparedForCapture)
        return false;
    if (isThreadRunning())
        return true;

    setError ({});
    // This is a secondary source, not the hardware ASIO clock master.
    if (! startThread (juce::Thread::Priority::normal))
        return false;
    readGate.open();
    return true;
#else
    setError ("PC Audio loopback is only available on Windows.");
    return false;
#endif
}

void PcAudioLoopbackCapture::setCaptureEnabled (bool enabled) noexcept
{
    if (captureEnabled.exchange (enabled, std::memory_order_acq_rel) != enabled)
    {
        endpointGeneration.advance();
        notify();
    }
}

void PcAudioLoopbackCapture::stop()
{
    readGate.close();
    signalThreadShouldExit();
    notify(); // Wake a worker in reconnect backoff.
    stopThread (2500);
    running.store (false);
    captureSampleRate.store (0.0);
}

std::vector<PcAudioLoopbackCapture::EndpointInfo>
PcAudioLoopbackCapture::availableEndpoints()
{
    std::vector<EndpointInfo> result;
#if JUCE_WINDOWS
    ScopedComInitialiser com;
    if (! com.usable())
        return result;

    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS (enumerator.GetAddressOf()))))
        return result;

    juce::String defaultId;
    ComPtr<IMMDevice> defaultEndpoint;
    if (SUCCEEDED (enumerator->GetDefaultAudioEndpoint (eRender, eConsole,
                                                        defaultEndpoint.GetAddressOf()))
        && defaultEndpoint != nullptr)
        defaultId = getDeviceId (*defaultEndpoint.Get());

    ComPtr<IMMDeviceCollection> collection;
    if (FAILED (enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE,
                                                collection.GetAddressOf())))
        return result;

    UINT count = 0;
    if (FAILED (collection->GetCount (&count)))
        return result;

    for (UINT index = 0; index < count; ++index)
    {
        ComPtr<IMMDevice> endpoint;
        if (FAILED (collection->Item (index, endpoint.GetAddressOf())) || endpoint == nullptr)
            continue;

        EndpointInfo info;
        info.id = getDeviceId (*endpoint.Get());
        info.name = getDeviceFriendlyName (*endpoint.Get());
        if (info.name.isEmpty())
            info.name = info.id;
        info.isDefault = info.id.isNotEmpty() && info.id == defaultId;
        if (info.id.isNotEmpty() && info.name.isNotEmpty())
            result.push_back (std::move (info));
    }

    std::sort (result.begin(), result.end(), [] (const EndpointInfo& a, const EndpointInfo& b)
    {
        if (a.isDefault != b.isDefault)
            return a.isDefault;
        return a.name.compareNatural (b.name) < 0;
    });
#endif
    return result;
}

bool PcAudioLoopbackCapture::endpointNamesMatch (const juce::String& first,
                                                  const juce::String& second) noexcept
{
    const auto a = normaliseEndpointName (first);
    const auto b = normaliseEndpointName (second);
    if (a.isEmpty() || b.isEmpty())
        return false;
    if (a == b)
        return true;
    return a.length() >= 8 && b.length() >= 8
        && (a.contains (b) || b.contains (a));
}

bool PcAudioLoopbackCapture::isUnsafeVirtualEndpoint (const juce::String& name) noexcept
{
    return name.containsIgnoreCase ("VB-Audio")
        || name.containsIgnoreCase ("VB-CABLE")
        || name.containsIgnoreCase ("CABLE Input")
        || name.containsIgnoreCase ("CABLE Output")
        || name.containsIgnoreCase ("Virtual Cable")
        || name.containsIgnoreCase ("VoiceMeeter");
}

bool PcAudioLoopbackCapture::endpointWouldConflict (const juce::String& requestedEndpoint,
                                                     const juce::String& streamOutput)
{
    juce::String resolved = requestedEndpoint.trim();
    if (resolved.isEmpty() || resolved.equalsIgnoreCase (systemDefaultLabel))
    {
        for (const auto& endpoint : availableEndpoints())
            if (endpoint.isDefault)
            {
                resolved = endpoint.name;
                break;
            }
    }
    // Reject the virtual source even before a broadcast sink is configured.
    // Explicit physical labels need no repeated Windows endpoint enumeration.
    return isUnsafeVirtualEndpoint (resolved)
        || endpointNamesMatch (resolved, streamOutput);
}

juce::String PcAudioLoopbackCapture::selectEndpoint (const juce::String& name)
{
    const auto requested = name.trim();
    if (requested.isEmpty() || requested.equalsIgnoreCase (systemDefaultLabel))
    {
        {
            const juce::ScopedLock lock (endpointLock);
            if (requestedEndpointId.isEmpty())
                return {}; // Already following SYSTEM DEFAULT.
            requestedEndpointId.clear();
            requestedEndpointFriendlyName.clear();
            activeEndpointId.clear();
            activeEndpointFriendlyName.clear();
            endpointGeneration.advance();
        }
        notify();
        return {};
    }

    const auto endpoints = availableEndpoints();
    for (const auto& endpoint : endpoints)
    {
        if (! endpoint.name.equalsIgnoreCase (requested))
            continue;

        if (isUnsafeVirtualEndpoint (endpoint.name))
            return "PC Audio cannot capture a virtual cable.";
        {
            const juce::ScopedLock lock (endpointLock);
            if (requestedEndpointId == endpoint.id)
                return {};
            requestedEndpointId = endpoint.id;
            requestedEndpointFriendlyName = endpoint.name;
            activeEndpointId.clear();
            activeEndpointFriendlyName.clear();
            endpointGeneration.advance();
        }
        notify();
        return {};
    }

#if JUCE_WINDOWS
    return "The selected PC Audio playback endpoint is no longer available.";
#else
    return "PC Audio endpoint selection is only available on Windows.";
#endif
}

juce::String PcAudioLoopbackCapture::requestedEndpointName() const
{
    const juce::ScopedLock lock (endpointLock);
    return requestedEndpointFriendlyName.isNotEmpty()
        ? requestedEndpointFriendlyName
        : juce::String (systemDefaultLabel);
}

juce::String PcAudioLoopbackCapture::selectedEndpointName() const
{
    const juce::ScopedLock lock (endpointLock);
    if (activeEndpointFriendlyName.isNotEmpty())
        return activeEndpointFriendlyName;
    if (requestedEndpointFriendlyName.isNotEmpty())
        return requestedEndpointFriendlyName;
    return systemDefaultLabel;
}

juce::String PcAudioLoopbackCapture::selectedEndpointId() const
{
    const juce::ScopedLock lock (endpointLock);
    return activeEndpointId.isNotEmpty() ? activeEndpointId : requestedEndpointId;
}

int PcAudioLoopbackCapture::read (juce::AudioBuffer<float>& destination,
                                  int numSamples) noexcept
{
    if (destination.getNumChannels() < 2 || numSamples <= 0
        || numSamples > destination.getNumSamples())
        return 0;

    destination.clear (0, 0, numSamples);
    destination.clear (1, 0, numSamples);

    RealtimeReadGate::Lease lease (readGate);
    if (! lease)
        return 0; // Control is reconfiguring; ASIO continues without PC Music.

    // Only this consumer advances the FIFO read position. Drop stale data on
    // capture discontinuity/reconnect or excessive backlog, not the ASIO clock.
    const auto discard = [this] (int count) noexcept
    {
        int s1 = 0, n1 = 0, s2 = 0, n2 = 0;
        fifo.prepareToRead (count, s1, n1, s2, n2);
        fifo.finishedRead (n1 + n2);
    };
    const auto generation = endpointGeneration.request();
    if (! captureEnabled.load (std::memory_order_acquire)
        || ! running.load (std::memory_order_acquire)
        || ! endpointGeneration.matches (generation))
        return 0;
    // A published epoch is released only after the worker requests a FIFO
    // discard; the ASIO consumer alone advances the read position.
    if (discardRequested.exchange (false, std::memory_order_acq_rel))
    {
        discard (fifo.getNumReady());
        capturePrimed.store (false, std::memory_order_release);
        driftResetRequested.store (true, std::memory_order_release);
    }
    const double rate = targetRate.load (std::memory_order_relaxed);
    const int highWater = juce::jmax (numSamples * 3, juce::roundToInt (rate * 0.120));
    consumerBlockFrames.store (numSamples, std::memory_order_relaxed);
    const int target = juce::jmax (numSamples, juce::roundToInt (rate * 0.050));
    const int ready = fifo.getNumReady();
    if (ready > highWater)
    {
        discard (ready - target);
        overflowCount.fetch_add (1, std::memory_order_relaxed);
        driftResetRequested.store (true, std::memory_order_release);
    }

    const int queued = fifo.getNumReady();
    // Prime only the secondary music queue. ASIO voice and other lanes are
    // unaffected. On starvation, discard the short stale tail and re-prime
    // rather than alternate tiny partial blocks and silence.
    if (! capturePrimed.load (std::memory_order_acquire))
    {
        if (queued < target) return 0;
        capturePrimed.store (true, std::memory_order_release);
    }
    if (queued < numSamples)
    {
        discard (queued);
        capturePrimed.store (false, std::memory_order_release);
        driftResetRequested.store (true, std::memory_order_release);
        ++underflowCount; // One starvation event, not one count per silent callback.
        return 0;
    }
    const int available = numSamples;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToRead (available, start1, size1, start2, size2);

    for (int channel = 0; channel < 2; ++channel)
    {
        if (size1 > 0)
            destination.copyFrom (channel, 0, ringBuffer, channel, start1, size1);
        if (size2 > 0)
            destination.copyFrom (channel, size1, ringBuffer, channel, start2, size2);
    }

    fifo.finishedRead (size1 + size2);
    // A switch may race the copy. Never deliver a block from a superseded
    // session to DSP once the new epoch is observed.
    if (! captureEnabled.load (std::memory_order_acquire)
        || ! endpointGeneration.matches (generation)
        || ! running.load (std::memory_order_acquire))
    {
        destination.clear (0, 0, numSamples);
        destination.clear (1, 0, numSamples);
        return 0;
    }
    return available;
}

juce::String PcAudioLoopbackCapture::lastError() const
{
    const juce::ScopedLock lock (errorLock);
    return errorMessage;
}

void PcAudioLoopbackCapture::setError (juce::String message)
{
    const juce::ScopedLock lock (errorLock);
    errorMessage = std::move (message);
}

void PcAudioLoopbackCapture::push (const float* left, const float* right,
                                   int numSamples) noexcept
{
    if (numSamples <= 0 || left == nullptr || right == nullptr)
        return;

    const int writable = juce::jmin (numSamples, fifo.getFreeSpace());
    if (writable < numSamples)
        ++overflowCount;
    if (writable <= 0)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToWrite (writable, start1, size1, start2, size2);

    if (size1 > 0)
    {
        ringBuffer.copyFrom (0, start1, left, size1);
        ringBuffer.copyFrom (1, start1, right, size1);
    }
    if (size2 > 0)
    {
        ringBuffer.copyFrom (0, start2, left + size1, size2);
        ringBuffer.copyFrom (1, start2, right + size1, size2);
    }
    fifo.finishedWrite (size1 + size2);

    float leftPeak = 0.0f;
    float rightPeak = 0.0f;
    for (int i = 0; i < writable; ++i)
    {
        leftPeak = juce::jmax (leftPeak, std::abs (left[i]));
        rightPeak = juce::jmax (rightPeak, std::abs (right[i]));
    }
    peakL.store (juce::jmax (peakToDb (leftPeak), peakL.load() - 0.8f));
    peakR.store (juce::jmax (peakToDb (rightPeak), peakR.load() - 0.8f));
}

void PcAudioLoopbackCapture::run()
{
#if JUCE_WINDOWS
    // All open/close/retry operations remain on this secondary thread.
    while (! threadShouldExit())
    {
        if (! captureEnabled.load (std::memory_order_acquire))
        {
            wait (1000);
            continue;
        }
        const auto generation = endpointGeneration.request();
        captureOnce();
        running.store (false, std::memory_order_release);
        capturePrimed.store (false, std::memory_order_release);
        currentDriftPpm.store (0.0, std::memory_order_relaxed);
        captureSampleRate.store (0.0, std::memory_order_release);
        peakL.store (-120.0f, std::memory_order_relaxed);
        peakR.store (-120.0f, std::memory_order_relaxed);
        discardRequested.store (true, std::memory_order_release);
        // Selection supersedes retry delay; a failed unchanged endpoint backs off.
        if (! threadShouldExit()
            && endpointGeneration.request() == generation)
        {
            // A reopened session must never reuse an old readable epoch.
            endpointGeneration.advance();
            wait (1000); // bounded retry cadence, never in the ASIO callback
        }
    }
#endif
}

void PcAudioLoopbackCapture::captureOnce()
{
#if JUCE_WINDOWS
    ScopedComInitialiser com;
    if (! com.usable())
    {
        setError ("Unable to initialise Windows audio COM services.");
        return;
    }

    EndpointInterlock::Lease endpointLease; // Destroy after COM clients.
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> endpoint;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    WAVEFORMATEX* format = nullptr;
    HANDLE eventHandle = nullptr;

    auto fail = [this] (const juce::String& action, HRESULT result)
    {
        setError (action + " (HRESULT 0x" + juce::String::toHexString (static_cast<int> (result)) + ")");
    };

    HRESULT hr = CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   IID_PPV_ARGS (enumerator.GetAddressOf()));

    juce::String requestedId;
    std::uint64_t generation = 0;
    {
        const juce::ScopedLock lock (endpointLock);
        requestedId = requestedEndpointId;
        generation = endpointGeneration.request();
    }
    const auto superseded = [this, generation] () noexcept
    {
        return threadShouldExit()
            || ! captureEnabled.load (std::memory_order_acquire)
            || endpointGeneration.request() != generation;
    };

    if (SUCCEEDED (hr))
    {
        if (requestedId.isNotEmpty())
            hr = enumerator->GetDevice (requestedId.toWideCharPointer(), endpoint.GetAddressOf());
        else
            hr = enumerator->GetDefaultAudioEndpoint (eRender, eConsole, endpoint.GetAddressOf());
    }

    juce::String resolvedId, resolvedName;
    if (SUCCEEDED (hr) && endpoint != nullptr)
    {
        resolvedId = getDeviceId (*endpoint.Get());
        resolvedName = getDeviceFriendlyName (*endpoint.Get());
        const auto& endpointId = resolvedId;
        const auto& endpointName = resolvedName;
        if (endpointId.isEmpty() || endpointName.isEmpty())
        {
            setError ("PC Audio endpoint identity unavailable; capture refused.");
            return;
        }
        // Resolve-time validation is essential: Windows default can change
        // after the GUI checked it. Never open our own virtual broadcast feed.
        if (isUnsafeVirtualEndpoint (endpointName))
        {
            setError ("PC Audio loopback blocked: resolved endpoint is a virtual cable.");
            return;
        }
        if (endpointNamesMatch (endpointName, excludedPrimaryPlayback))
        {
            setError ("PC Audio loopback blocked: resolved endpoint matches primary playback.");
            return;
        }
        if (superseded())
            return;
        if (! endpointLease.acquire (endpointInterlock, EndpointInterlock::Role::capture,
                                    std::wstring (resolvedId.toWideCharPointer())))
        {
            setError ("PC Audio capture blocked: resolved endpoint is reserved by AUX monitor.");
            return;
        }
    }

    if (SUCCEEDED (hr) && endpoint == nullptr)
        hr = E_POINTER;
    if (SUCCEEDED (hr))
        hr = endpoint->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr,
                                 reinterpret_cast<void**> (client.GetAddressOf()));
    if (SUCCEEDED (hr))
        hr = client->GetMixFormat (&format);

    if (FAILED (hr) || format == nullptr)
    {
        fail ("Unable to open the selected Windows playback endpoint", hr);
        if (format != nullptr) CoTaskMemFree (format);
        return;
    }

    const DWORD flags = AUDCLNT_STREAMFLAGS_LOOPBACK
                      | AUDCLNT_STREAMFLAGS_EVENTCALLBACK
                      | AUDCLNT_STREAMFLAGS_NOPERSIST;
    hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, format, nullptr);
    if (SUCCEEDED (hr))
    {
        eventHandle = CreateEventW (nullptr, FALSE, FALSE, nullptr);
        if (eventHandle == nullptr)
            hr = HRESULT_FROM_WIN32 (GetLastError());
    }
    if (SUCCEEDED (hr))
        hr = client->SetEventHandle (eventHandle);
    if (SUCCEEDED (hr))
        hr = client->GetService (IID_PPV_ARGS (capture.GetAddressOf()));
    if (SUCCEEDED (hr) && superseded())
    {
        if (eventHandle != nullptr) CloseHandle (eventHandle);
        CoTaskMemFree (format);
        return;
    }
    if (SUCCEEDED (hr))
        hr = client->Start();

    if (FAILED (hr))
    {
        fail ("Unable to start WASAPI loopback capture", hr);
        if (eventHandle != nullptr) CloseHandle (eventHandle);
        CoTaskMemFree (format);
        return;
    }

    const int channels = juce::jmax (1, static_cast<int> (format->nChannels));
    const int frameBytes = juce::jmax (1, static_cast<int> (format->nBlockAlign));
    const double sourceRate = static_cast<double> (format->nSamplesPerSec);
    const double destinationRate = targetRate.load();
    {
        const juce::ScopedLock lock (endpointLock);
        if (! superseded())
        {
            activeEndpointId = resolvedId;
            activeEndpointFriendlyName = resolvedName;
            captureSampleRate.store (sourceRate);
            discardRequested.store (true, std::memory_order_release);
            endpointGeneration.publish (generation);
            running.store (true, std::memory_order_release);
            setError ({});
        }
    }

    juce::LagrangeInterpolator leftResampler;
    juce::LagrangeInterpolator rightResampler;
    std::vector<float> inputLeft;
    std::vector<float> inputRight;
    std::vector<float> outputLeft;
    std::vector<float> outputRight;
    int pending = 0;
    const double baseRatio = sourceRate / destinationRate;
    AdaptiveClockController driftController;
    // Equal nominal sample rates still require asynchronous conversion.
    const int nominalDriftTarget = juce::jmax (1, juce::roundToInt (destinationRate * 0.050));

    // Follow the default console endpoint even if the previous endpoint
    // continues to be valid. Use the existing worker and enumerator, once
    // per 500 ms; no COM call or polling is added to the ASIO callback.
    auto nextDefaultCheck = juce::Time::getMillisecondCounterHiRes();
    while (! superseded())
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (requestedId.isEmpty() && now >= nextDefaultCheck)
        {
            nextDefaultCheck = now + 500.0;
            ComPtr<IMMDevice> currentDefault;
            const auto result = enumerator->GetDefaultAudioEndpoint (
                eRender, eConsole, currentDefault.GetAddressOf());
            if (FAILED (result) || currentDefault == nullptr
                || getDeviceId (*currentDefault.Get()) != resolvedId)
            {
                // Retire this session, then re-resolve/revalidate on the
                // worker. Never reopen a virtual cable or primary output.
                endpointGeneration.advance();
                break;
            }
        }
        const DWORD waitResult = WaitForSingleObject (eventHandle, 100);
        if (waitResult != WAIT_OBJECT_0 && waitResult != WAIT_TIMEOUT)
        {
            fail ("PC Audio capture event wait failed", E_FAIL);
            break;
        }

        UINT32 packetFrames = 0;
        while (! superseded())
        {
            hr = capture->GetNextPacketSize (&packetFrames);
            if (FAILED (hr) || packetFrames == 0)
                break;
            BYTE* data = nullptr;
            DWORD packetFlags = 0;
            UINT32 frames = 0;
            hr = capture->GetBuffer (&data, &frames, &packetFlags, nullptr, nullptr);
            if (FAILED (hr) || hr == AUDCLNT_S_BUFFER_EMPTY)
                break;

            if ((packetFlags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) != 0)
            {
                leftResampler.reset();
                rightResampler.reset();
                pending = 0;
                driftController.reset();
                currentDriftPpm.store (0.0, std::memory_order_relaxed);
                discardRequested.store (true, std::memory_order_release);
            }
            const int offset = pending;
            inputLeft.resize (static_cast<size_t> (offset) + frames);
            inputRight.resize (static_cast<size_t> (offset) + frames);
            const bool silent = (packetFlags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr;
            for (UINT32 frame = 0; frame < frames; ++frame)
            {
                if (silent)
                {
                    inputLeft[static_cast<size_t> (offset) + frame] = 0.0f;
                    inputRight[static_cast<size_t> (offset) + frame] = 0.0f;
                    continue;
                }

                const BYTE* frameData = data + static_cast<size_t> (frame) * frameBytes;
                inputLeft[static_cast<size_t> (offset) + frame] = readPcmSample (frameData, 0, *format);
                inputRight[static_cast<size_t> (offset) + frame] = readPcmSample (frameData, channels > 1 ? 1 : 0, *format);
            }

            // Release the driver-owned packet before doing SRC or FIFO work.
            hr = capture->ReleaseBuffer (frames);
            if (FAILED (hr))
                break;

            if (superseded())
                break; // Drop obsolete packet, never publish it after a switch.
            pending = offset + static_cast<int> (frames);
            if (driftResetRequested.exchange (false, std::memory_order_acq_rel))
                driftController.reset();
            const int driftTarget = juce::jmax (nominalDriftTarget,
                consumerBlockFrames.load (std::memory_order_relaxed));
            const auto correction = driftController.update (
                juce::Time::getMillisecondCounterHiRes(), fifo.getNumReady(), driftTarget,
                capturePrimed.load (std::memory_order_acquire)
                    && ! discardRequested.load (std::memory_order_acquire));
            currentDriftPpm.store (correction, std::memory_order_relaxed);
            const double speedRatio = baseRatio * (1.0 + correction * 1.0e-6);
            {
                // Preserve input not consumed by the stateful interpolator.
                // The conservative guard plus the bounded JUCE overload avoid
                // reading past a short/irregular WASAPI packet.
                const int guard = static_cast<int> (std::ceil (speedRatio)) + 2;
                const int outputFrames = pending > guard
                    ? static_cast<int> (std::floor ((pending - guard) / speedRatio)) : 0;
                if (outputFrames > 0)
                {
                    outputLeft.resize (static_cast<size_t> (outputFrames));
                    outputRight.resize (static_cast<size_t> (outputFrames));
                    const int usedL = leftResampler.process (speedRatio, inputLeft.data(),
                        outputLeft.data(), outputFrames, pending, 0);
                    const int usedR = rightResampler.process (speedRatio, inputRight.data(),
                        outputRight.data(), outputFrames, pending, 0);
                    if (usedL != usedR || usedL <= 0 || usedL > pending)
                    {
                        leftResampler.reset();
                        rightResampler.reset();
                        pending = 0;
                        driftController.reset();
                        currentDriftPpm.store (0.0, std::memory_order_relaxed);
                        discardRequested.store (true, std::memory_order_release);
                    }
                    else
                    {
                        push (outputLeft.data(), outputRight.data(), outputFrames);
                        pending -= usedL;
                        std::move (inputLeft.begin() + usedL, inputLeft.begin() + usedL + pending,
                                   inputLeft.begin());
                        std::move (inputRight.begin() + usedL, inputRight.begin() + usedL + pending,
                                   inputRight.begin());
                    }
                }
            }
            packetFrames = 0;
        }
        if (FAILED (hr))
        {
            fail ("WASAPI PC Audio capture interrupted; retrying", hr);
            break;
        }
    }

    running.store (false, std::memory_order_release);
    client->Stop();
    {
        const juce::ScopedLock lock (endpointLock);
        // Clear actual identity; requested selection stays available for retry.
        activeEndpointId.clear();
        activeEndpointFriendlyName.clear();
    }
    if (eventHandle != nullptr) CloseHandle (eventHandle);
    CoTaskMemFree (format);
#endif
}

} // namespace askp::live
