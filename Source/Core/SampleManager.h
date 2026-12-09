/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include "DSP/EngineTypes.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>

namespace donkey::core
{

/**
 * Immutable decoded audio buffer and metadata for one loaded sample.
 * Built completely off the real-time audio thread; once published into a slot,
 * its sample buffer is strictly read-only.
 */
struct SampleData
{
    juce::AudioBuffer<float> buffer;
    double sampleRate        = 44100.0;
    juce::String fileName;
    juce::String fullPath;
    int numChannels          = 0;
    int numSamples           = 0;
    double durationSeconds   = 0.0;
    float peakAmplitude      = 0.0f;
};

/**
 * Thread-safe, lock-free sample manager for the dual-layer engine.
 *
 * Design guarantees:
 * 1. Disk I/O, format decoding (WAV/AIFF/FLAC), and heap allocations NEVER run
 *    on the real-time audio thread.
 * 2. Audio thread access (`acquireSampleForAudioThread`) uses atomic slot indices
 *    and atomic reader reference counts: zero locks, zero allocations, and zero
 *    deallocations (`free`) on the real-time thread.
 * 3. Old sample buffers are reclaimed exclusively on the loader thread once
 *    all real-time audio readers have released their lease.
 */
class SampleManager final : private juce::TimeSliceClient,
                            private juce::AsyncUpdater
{
public:
    static constexpr std::size_t kNumLayers     = static_cast<std::size_t> (dsp::LayerID::Count);
    static constexpr std::size_t kSlotsPerLayer = 4;

    /** RAII lease held by `processBlock()` while reading a layer's sample buffer. */
    class AudioThreadSampleLease final
    {
    public:
        AudioThreadSampleLease() noexcept = default;

        AudioThreadSampleLease (const SampleData* samplePtr,
                                std::atomic<int>* readerCounter) noexcept
            : data (samplePtr), counter (readerCounter)
        {
        }

        AudioThreadSampleLease (AudioThreadSampleLease&& other) noexcept
            : data (other.data), counter (other.counter)
        {
            other.data    = nullptr;
            other.counter = nullptr;
        }

        AudioThreadSampleLease& operator= (AudioThreadSampleLease&& other) noexcept
        {
            if (this != &other)
            {
                release();
                data          = other.data;
                counter       = other.counter;
                other.data    = nullptr;
                other.counter = nullptr;
            }
            return *this;
        }

        AudioThreadSampleLease (const AudioThreadSampleLease&)            = delete;
        AudioThreadSampleLease& operator= (const AudioThreadSampleLease&) = delete;

        ~AudioThreadSampleLease() noexcept
        {
            release();
        }

        bool isValid() const noexcept            { return data != nullptr; }
        explicit operator bool() const noexcept  { return isValid(); }
        const SampleData* get() const noexcept   { return data; }
        const SampleData* operator->() const noexcept { return data; }

    private:
        void release() noexcept
        {
            if (counter != nullptr)
            {
                counter->fetch_sub (1, std::memory_order_release);
                counter = nullptr;
                data    = nullptr;
            }
        }

        const SampleData* data    = nullptr;
        std::atomic<int>* counter = nullptr;
    };

    /** Listener notified on the JUCE Message Thread whenever a layer sample changes or fails. */
    class Listener
    {
    public:
        virtual ~Listener() = default;
        virtual void sampleLoadedOnMessageThread (dsp::LayerID layer) = 0;
        virtual void sampleLoadFailedOnMessageThread (dsp::LayerID layer,
                                                      const juce::String& errorMessage) = 0;
    };

    SampleManager();
    ~SampleManager() override;

    SampleManager (const SampleManager&)            = delete;
    SampleManager& operator= (const SampleManager&) = delete;

    /** Checks whether a file extension is supported (.wav, .aiff, .aif, .flac). */
    bool isSupportedAudioFile (const juce::File& file) const;

    /** Wildcard filter string suitable for juce::FileChooser (e.g. "*.wav;*.aiff;*.aif;*.flac"). */
    juce::String getWildcardForSupportedFormats() const;

    /**
     * Synchronously decodes and publishes an audio file for `layer`.
     * MUST ONLY be called off the real-time audio thread (e.g. background worker or unit tests).
     */
    bool loadSampleFromFileSync (dsp::LayerID layer,
                                 const juce::File& file,
                                 juce::String* errorMessageOut = nullptr);

    /**
     * Queues asynchronous loading on the dedicated background `TimeSliceThread`.
     * Safe to call directly from UI drag-and-drop or button callbacks without blocking UI or audio.
     */
    void loadSampleFromFileAsync (dsp::LayerID layer, const juce::File& file);

    /** Clears the active sample on a layer safely from a non-audio thread. */
    void clearLayerSample (dsp::LayerID layer);

    /**
     * Lock-free, real-time safe sample acquisition for `processBlock()`.
     * Never blocks, allocates, or frees memory.
     */
    AudioThreadSampleLease acquireSampleForAudioThread (dsp::LayerID layer) noexcept;

    /** Non-RT snapshot accessor for UI waveform rendering and state serialization. */
    std::shared_ptr<const SampleData> getSampleSnapshotForUI (dsp::LayerID layer) const;

    /** Returns the last error message recorded for `layer` (non-RT). */
    juce::String getLastErrorForLayer (dsp::LayerID layer) const;

    void addListener (Listener* listener);
    void removeListener (Listener* listener);

private:
    struct SampleSlot
    {
        std::atomic<int> activeAudioReaders { 0 };
        std::shared_ptr<const SampleData> payload;
    };

    struct LayerBank
    {
        std::array<SampleSlot, kSlotsPerLayer> slots;
        std::atomic<int> activeSlotIndex { -1 };

        juce::CriticalSection writerLock; ///< Serializes non-RT writers ONLY; never touched by audio thread!
        juce::File pendingFile;
        std::atomic<bool> hasPendingRequest { false };

        std::atomic<bool> notifyLoaded { false };
        std::atomic<bool> notifyFailed { false };
        juce::String lastErrorMessage;
    };

    int useTimeSlice() override;
    void handleAsyncUpdate() override;

    std::shared_ptr<SampleData> decodeFileToSampleData (const juce::File& file,
                                                        juce::String& errorOut) const;
    bool publishDecodedSample (dsp::LayerID layer,
                               std::shared_ptr<const SampleData> decoded,
                               juce::String& errorOut);
    void reclaimInactiveSlotsLocked (LayerBank& bank, int keepSlotIndex) noexcept;

    static constexpr std::size_t toLayerIndex (dsp::LayerID layer) noexcept
    {
        return static_cast<std::size_t> (layer);
    }

    mutable juce::AudioFormatManager formatManager;
    std::array<LayerBank, kNumLayers> layers;
    juce::TimeSliceThread loaderThread { "DonKeySampler-SampleLoader" };

    juce::ListenerList<Listener> listeners;
};

} // namespace donkey::core
