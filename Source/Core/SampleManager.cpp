/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/SampleManager.h"

#include <algorithm>
#include <limits>

namespace donkey::core
{

namespace
{
    // Cap single sample length to ~10 minutes at 96 kHz to protect against corrupt headers.
    constexpr juce::int64 kMaxAllowedSamples = 96000LL * 600LL;
}

SampleManager::SampleManager()
{
    formatManager.registerBasicFormats();
    loaderThread.addTimeSliceClient (this);
    loaderThread.startThread (juce::Thread::Priority::normal);
}

SampleManager::~SampleManager()
{
    cancelPendingUpdate();
    loaderThread.removeTimeSliceClient (this);
    loaderThread.stopThread (2000);
}

bool SampleManager::isSupportedAudioFile (const juce::File& file) const
{
    if (! file.existsAsFile())
        return false;

    const juce::String wildcard = formatManager.getWildcardForAllFormats();
    juce::StringArray tokens;
    tokens.addTokens (wildcard, ";,", "\"");

    const juce::String ext = file.getFileExtension().toLowerCase();
    if (ext.isEmpty())
        return false;

    for (const auto& token : tokens)
    {
        if (token.trim().toLowerCase().endsWith (ext))
            return true;
    }

    return false;
}

juce::String SampleManager::getWildcardForSupportedFormats() const
{
    return formatManager.getWildcardForAllFormats();
}

bool SampleManager::loadSampleFromFileSync (dsp::LayerID layer,
                                            const juce::File& file,
                                            juce::String* errorMessageOut)
{
    juce::String error;
    auto decoded = decodeFileToSampleData (file, error);

    auto& bank = layers[toLayerIndex (layer)];

    if (decoded == nullptr)
    {
        {
            const juce::ScopedLock sl (bank.writerLock);
            bank.lastErrorMessage = error;
        }
        if (errorMessageOut != nullptr)
            *errorMessageOut = error;

        bank.notifyFailed.store (true, std::memory_order_release);
        triggerAsyncUpdate();
        return false;
    }

    if (! publishDecodedSample (layer, std::move (decoded), error))
    {
        if (errorMessageOut != nullptr)
            *errorMessageOut = error;

        bank.notifyFailed.store (true, std::memory_order_release);
        triggerAsyncUpdate();
        return false;
    }

    bank.notifyLoaded.store (true, std::memory_order_release);
    triggerAsyncUpdate();
    return true;
}

void SampleManager::loadSampleFromFileAsync (dsp::LayerID layer, const juce::File& file)
{
    auto& bank = layers[toLayerIndex (layer)];
    {
        const juce::ScopedLock sl (bank.writerLock);
        bank.pendingFile = file;
        bank.hasPendingRequest.store (true, std::memory_order_release);
    }
    loaderThread.notify();
}

void SampleManager::clearLayerSample (dsp::LayerID layer)
{
    auto& bank = layers[toLayerIndex (layer)];
    {
        const juce::ScopedLock sl (bank.writerLock);
        bank.activeSlotIndex.store (-1, std::memory_order_release);
        reclaimInactiveSlotsLocked (bank, -1);
    }
    bank.notifyLoaded.store (true, std::memory_order_release);
    triggerAsyncUpdate();
}

SampleManager::AudioThreadSampleLease
SampleManager::acquireSampleForAudioThread (dsp::LayerID layer) noexcept
{
    auto& bank = layers[toLayerIndex (layer)];

    const int slotIdx = bank.activeSlotIndex.load (std::memory_order_acquire);
    if (slotIdx < 0 || static_cast<std::size_t> (slotIdx) >= kSlotsPerLayer)
        return {};

    auto& slot = bank.slots[static_cast<std::size_t> (slotIdx)];
    slot.activeAudioReaders.fetch_add (1, std::memory_order_acquire);

    // Re-verify activeSlotIndex after registering our reader count so a concurrent
    // non-RT reclamation check cannot miss us.
    if (bank.activeSlotIndex.load (std::memory_order_acquire) != slotIdx || slot.payload == nullptr)
    {
        slot.activeAudioReaders.fetch_sub (1, std::memory_order_release);
        return {};
    }

    return AudioThreadSampleLease (slot.payload.get(), &slot.activeAudioReaders);
}

std::shared_ptr<const SampleData> SampleManager::getSampleSnapshotForUI (dsp::LayerID layer) const
{
    const auto& bank = layers[toLayerIndex (layer)];
    const juce::ScopedLock sl (bank.writerLock);

    const int slotIdx = bank.activeSlotIndex.load (std::memory_order_acquire);
    if (slotIdx < 0 || static_cast<std::size_t> (slotIdx) >= kSlotsPerLayer)
        return nullptr;

    return bank.slots[static_cast<std::size_t> (slotIdx)].payload;
}

juce::String SampleManager::getLastErrorForLayer (dsp::LayerID layer) const
{
    const auto& bank = layers[toLayerIndex (layer)];
    const juce::ScopedLock sl (bank.writerLock);
    return bank.lastErrorMessage;
}

void SampleManager::addListener (Listener* listener)
{
    listeners.add (listener);
}

void SampleManager::removeListener (Listener* listener)
{
    listeners.remove (listener);
}

int SampleManager::useTimeSlice()
{
    bool didWork = false;

    for (std::size_t idx = 0; idx < kNumLayers; ++idx)
    {
        auto& bank = layers[idx];

        if (bank.hasPendingRequest.exchange (false, std::memory_order_acq_rel))
        {
            juce::File fileToLoad;
            {
                const juce::ScopedLock sl (bank.writerLock);
                fileToLoad = bank.pendingFile;
            }

            loadSampleFromFileSync (static_cast<dsp::LayerID> (idx), fileToLoad, nullptr);
            didWork = true;
        }
        else
        {
            // Periodically sweep retired slots whose audio reader counts dropped to 0.
            const juce::ScopedTryLock tryLock (bank.writerLock);
            if (tryLock.isLocked())
            {
                const int activeIdx = bank.activeSlotIndex.load (std::memory_order_acquire);
                reclaimInactiveSlotsLocked (bank, activeIdx);
            }
        }
    }

    return didWork ? 5 : 150;
}

void SampleManager::handleAsyncUpdate()
{
    for (std::size_t idx = 0; idx < kNumLayers; ++idx)
    {
        const auto layerId = static_cast<dsp::LayerID> (idx);
        auto& bank         = layers[idx];

        if (bank.notifyLoaded.exchange (false, std::memory_order_acq_rel))
        {
            listeners.call ([layerId] (Listener& l)
            {
                l.sampleLoadedOnMessageThread (layerId);
            });
        }

        if (bank.notifyFailed.exchange (false, std::memory_order_acq_rel))
        {
            const juce::String err = getLastErrorForLayer (layerId);
            listeners.call ([layerId, &err] (Listener& l)
            {
                l.sampleLoadFailedOnMessageThread (layerId, err);
            });
        }
    }
}

std::shared_ptr<SampleData> SampleManager::decodeFileToSampleData (const juce::File& file,
                                                                   juce::String& errorOut) const
{
    if (! file.existsAsFile())
    {
        errorOut = "El archivo no existe: " + file.getFullPathName();
        return nullptr;
    }

    std::unique_ptr<juce::AudioFormatReader> reader;
    {
        // AudioFormatManager is read-mostly, createReaderFor is safe off the RT thread.
        reader.reset (formatManager.createReaderFor (file));
    }

    if (reader == nullptr)
    {
        errorOut = "Formato de audio no compatible o archivo corrupto: " + file.getFileName();
        return nullptr;
    }

    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        errorOut = "El archivo de audio está vacío: " + file.getFileName();
        return nullptr;
    }

    const juce::int64 clampedLength = std::min<juce::int64> (reader->lengthInSamples,
                                                             std::min<juce::int64> (kMaxAllowedSamples,
                                                                                    static_cast<juce::int64> (std::numeric_limits<int>::max())));

    const int numSamples  = static_cast<int> (clampedLength);
    const int numChannels = static_cast<int> (std::clamp<unsigned int> (reader->numChannels, 1U, 2U));

    auto asset = std::make_shared<SampleData>();
    asset->buffer.setSize (numChannels, numSamples, false, true, false);

    if (! reader->read (&asset->buffer, 0, numSamples, 0, true, numChannels > 1))
    {
        errorOut = "Error al decodificar los datos PCM de: " + file.getFileName();
        return nullptr;
    }

    asset->sampleRate      = reader->sampleRate;
    asset->fileName        = file.getFileName();
    asset->fullPath        = file.getFullPathName();
    asset->numChannels     = numChannels;
    asset->numSamples      = numSamples;
    asset->durationSeconds = static_cast<double> (numSamples) / reader->sampleRate;

    float peak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        peak = std::max (peak, asset->buffer.getMagnitude (ch, 0, numSamples));

    asset->peakAmplitude = peak;
    return asset;
}

bool SampleManager::publishDecodedSample (dsp::LayerID layer,
                                          std::shared_ptr<const SampleData> decoded,
                                          juce::String& errorOut)
{
    auto& bank = layers[toLayerIndex (layer)];
    const juce::ScopedLock sl (bank.writerLock);

    const int currentIdx = bank.activeSlotIndex.load (std::memory_order_acquire);
    reclaimInactiveSlotsLocked (bank, currentIdx);

    int chosenSlot = -1;
    for (std::size_t s = 0; s < kSlotsPerLayer; ++s)
    {
        if (static_cast<int> (s) == currentIdx)
            continue;

        if (bank.slots[s].activeAudioReaders.load (std::memory_order_acquire) == 0)
        {
            chosenSlot = static_cast<int> (s);
            break;
        }
    }

    if (chosenSlot < 0)
    {
        errorOut              = "No hay ranuras libres de lectura atómica; reintenta cargar la muestra.";
        bank.lastErrorMessage = errorOut;
        return false;
    }

    bank.slots[static_cast<std::size_t> (chosenSlot)].payload = std::move (decoded);
    bank.activeSlotIndex.store (chosenSlot, std::memory_order_release);
    bank.lastErrorMessage.clear();

    // Attempt immediate reclamation of previous inactive slots if no RT readers hold them.
    reclaimInactiveSlotsLocked (bank, chosenSlot);
    return true;
}

void SampleManager::reclaimInactiveSlotsLocked (LayerBank& bank, int keepSlotIndex) noexcept
{
    for (std::size_t s = 0; s < kSlotsPerLayer; ++s)
    {
        if (static_cast<int> (s) == keepSlotIndex)
            continue;

        if (bank.slots[s].payload != nullptr
            && bank.slots[s].activeAudioReaders.load (std::memory_order_acquire) == 0)
        {
            bank.slots[s].payload.reset();
        }
    }
}

} // namespace donkey::core
