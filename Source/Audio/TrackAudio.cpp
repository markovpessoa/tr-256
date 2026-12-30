#include "TrackAudio.h"

#include <algorithm>
#include <cmath>

namespace tr256
{

std::vector<std::unique_ptr<float[]>> TrackAudio::allocateZeroedChunks (int count)
{
    std::vector<std::unique_ptr<float[]>> result;
    count = juce::jlimit (0, maxChunks, count);
    result.reserve ((size_t) count);

    for (int i = 0; i < count; ++i)
    {
        auto data = std::make_unique<float[]> ((size_t) chunkSamples * 2);
        std::fill (data.get(), data.get() + (size_t) chunkSamples * 2, 0.0f);
        result.push_back (std::move (data));
    }

    return result;
}

void TrackAudio::appendChunks (std::vector<std::unique_ptr<float[]>>&& extra)
{
    for (auto& chunk : extra)
    {
        if ((int) chunks.size() >= maxChunks)
            break;

        chunks.push_back (std::move (chunk));
    }
}

void TrackAudio::clear()
{
    chunks.clear();
    chunks.shrink_to_fit();
    lengthSamples.store (0, std::memory_order_relaxed);
}

void TrackAudio::ensureCapacity (juce::int64 samples)
{
    const auto needed = (int) juce::jlimit ((juce::int64) 0, (juce::int64) maxChunks * chunkSamples,
                                            juce::jmax ((juce::int64) 0, samples) + chunkSamples - 1)
                        / chunkSamples;

    while ((int) chunks.size() < needed && (int) chunks.size() < maxChunks)
    {
        auto data = std::make_unique<float[]> ((size_t) chunkSamples * 2);
        std::fill (data.get(), data.get() + (size_t) chunkSamples * 2, 0.0f);
        chunks.push_back (std::move (data));
    }
}

int TrackAudio::writeBlock (juce::int64 startSample, const float* left, const float* right,
                            int numSamples) noexcept
{
    if (numSamples <= 0 || left == nullptr || right == nullptr)
        return 0;

    const int availableChunks = (int) chunks.size();
    const auto capacity = (juce::int64) availableChunks * chunkSamples;
    const auto end = juce::jmin (capacity, startSample + numSamples);

    if (end <= startSample)
        return 0;

    int i = 0;

    if (startSample < 0)
        i = (int) juce::jmin ((juce::int64) numSamples, -startSample);

    for (; i < numSamples; ++i)
    {
        const auto index = startSample + i;

        if (index < 0)
            continue;

        if (index >= capacity)
            break;

        const auto ci = (int) (index / chunkSamples);
        const auto off = (int) (index % chunkSamples);
        auto* data = chunks[(size_t) ci].get();
        data[off] = left[i];
        data[chunkSamples + off] = right[i];
    }

    const int written = (int) juce::jmax ((juce::int64) 0, end - juce::jmax ((juce::int64) 0, startSample));
    const auto newLength = juce::jmin (capacity, startSample + numSamples);

    if (newLength > getLengthSamples())
        lengthSamples.store (newLength, std::memory_order_relaxed);

    return written;
}

void TrackAudio::readBlock (juce::int64 startSample, float* dstL, float* dstR,
                            int numSamples) const noexcept
{
    if (numSamples <= 0 || dstL == nullptr || dstR == nullptr)
        return;

    const auto length = getLengthSamples();

    for (int i = 0; i < numSamples; ++i)
    {
        const auto index = startSample + i;

        if (index < 0 || index >= length)
        {
            dstL[i] = 0.0f;
            dstR[i] = 0.0f;
            continue;
        }

        const auto ci = (int) (index / chunkSamples);
        const auto off = (int) (index % chunkSamples);

        if (ci >= (int) chunks.size())
        {
            dstL[i] = 0.0f;
            dstR[i] = 0.0f;
            continue;
        }

        const auto* data = chunks[(size_t) ci].get();
        dstL[i] = data[off];
        dstR[i] = data[chunkSamples + off];
    }
}

std::unique_ptr<TrackAudio> TrackAudio::clone() const
{
    auto copy = std::make_unique<TrackAudio>();

    if (lengthSamples.load (std::memory_order_relaxed) <= 0)
        return copy;

    const auto length = lengthSamples.load (std::memory_order_relaxed);
    const int chunkCount = (int) ((length + chunkSamples - 1) / chunkSamples);
    copy->setSampleRate (sampleRate);
    copy->chunks.reserve ((size_t) chunkCount);

    for (int ci = 0; ci < chunkCount; ++ci)
    {
        auto data = std::make_unique<float[]> ((size_t) chunkSamples * 2);

        if (ci < (int) chunks.size())
            std::copy (chunks[(size_t) ci].get(),
                       chunks[(size_t) ci].get() + (size_t) chunkSamples * 2,
                       data.get());
        else
            std::fill (data.get(), data.get() + (size_t) chunkSamples * 2, 0.0f);

        copy->chunks.push_back (std::move (data));
    }

    copy->lengthSamples.store (length, std::memory_order_relaxed);
    return copy;
}

bool TrackAudio::contentEquals (const TrackAudio& other) const noexcept
{
    const auto length = getLengthSamples();

    if (length != other.getLengthSamples())
        return false;

    if (length <= 0)
        return true;

    if (sampleRate > 0.0 && other.sampleRate > 0.0
        && std::abs (sampleRate - other.sampleRate) > 1.0e-3)
        return false;

    const int chunkCount = (int) ((length + chunkSamples - 1) / chunkSamples);

    for (int ci = 0; ci < chunkCount; ++ci)
    {
        const int count = (int) juce::jmin ((juce::int64) chunkSamples,
                                           length - (juce::int64) ci * chunkSamples);
        const float* mine = ci < (int) chunks.size() ? chunks[(size_t) ci].get() : nullptr;
        const float* theirs = ci < (int) other.chunks.size()
                                  ? other.chunks[(size_t) ci].get()
                                  : nullptr;

        if (mine == nullptr && theirs == nullptr)
            continue;

        for (int i = 0; i < count; ++i)
        {
            const float aL = mine != nullptr ? mine[i] : 0.0f;
            const float bL = theirs != nullptr ? theirs[i] : 0.0f;
            const float aR = mine != nullptr ? mine[chunkSamples + i] : 0.0f;
            const float bR = theirs != nullptr ? theirs[chunkSamples + i] : 0.0f;

            if (aL != bL || aR != bR)
                return false;
        }
    }

    return true;
}

void TrackAudio::clearRange (juce::int64 startSample, juce::int64 endSample) noexcept
{
    const auto length = getLengthSamples();
    const auto from = juce::jlimit ((juce::int64) 0, length, startSample);
    const auto to = juce::jlimit (from, length, endSample);

    if (to <= from || chunks.empty())
        return;

    const int firstChunk = (int) (from / chunkSamples);
    const int lastChunk = (int) ((to - 1) / chunkSamples);

    for (int ci = firstChunk; ci <= lastChunk; ++ci)
    {
        if (ci < 0 || ci >= (int) chunks.size())
            break;

        const auto chunkStart = (juce::int64) ci * chunkSamples;
        const int firstOffset = (int) juce::jmax ((juce::int64) 0, from - chunkStart);
        const int lastOffset = (int) juce::jmin ((juce::int64) chunkSamples, to - chunkStart);

        if (lastOffset <= firstOffset)
            continue;

        auto* data = chunks[(size_t) ci].get();
        juce::FloatVectorOperations::clear (data + firstOffset, lastOffset - firstOffset);
        juce::FloatVectorOperations::clear (data + chunkSamples + firstOffset, lastOffset - firstOffset);
    }
}

void TrackAudio::resampleTo (double newSampleRate)
{
    if (newSampleRate < 1000.0)
        newSampleRate = 48000.0;

    const auto oldLength = getLengthSamples();
    const double oldRate = sampleRate;

    if (oldLength <= 0 || std::abs (oldRate - newSampleRate) < 1.0e-6)
    {
        sampleRate = newSampleRate;
        return;
    }

    const auto newLength = juce::jmax ((juce::int64) 1,
                                       (juce::int64) std::llround ((double) oldLength * newSampleRate / oldRate));
    const int newChunkCount = (int) ((newLength + chunkSamples - 1) / chunkSamples);

    std::vector<std::unique_ptr<float[]>> newChunks;
    newChunks.reserve ((size_t) newChunkCount);

    for (int ci = 0; ci < newChunkCount; ++ci)
    {
        auto data = std::make_unique<float[]> ((size_t) chunkSamples * 2);
        std::fill (data.get(), data.get() + (size_t) chunkSamples * 2, 0.0f);
        newChunks.push_back (std::move (data));
    }

    const double step = oldRate / newSampleRate;

    for (juce::int64 n = 0; n < newLength; ++n)
    {
        const double position = (double) n * step;
        const auto i0 = (juce::int64) std::floor (position);
        const auto i1 = juce::jmin (i0 + 1, oldLength - 1);
        const float fraction = (float) (position - (double) i0);
        const auto ci = (int) (n / chunkSamples);
        const auto off = (int) (n % chunkSamples);
        auto* data = newChunks[(size_t) ci].get();

        for (int channel = 0; channel < 2; ++channel)
        {
            const float s0 = i0 < oldLength ? sampleAt (channel, i0) : 0.0f;
            const float s1 = i1 >= 0 ? sampleAt (channel, i1) : 0.0f;
            data[channel * chunkSamples + off] = s0 + (s1 - s0) * fraction;
        }
    }

    chunks = std::move (newChunks);
    lengthSamples.store (newLength, std::memory_order_relaxed);
    sampleRate = newSampleRate;
}

bool TrackAudio::loadWav (const juce::File& file, double targetSampleRate, juce::String& error)
{
    clear();
    setSampleRate (targetSampleRate);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        error = "Could not read the file: " + file.getFileName();
        return false;
    }

    if (reader->numChannels < 1 || reader->lengthInSamples <= 0)
    {
        error = "Empty audio file: " + file.getFileName();
        return false;
    }

    const double fileRate = reader->sampleRate > 1000.0 ? reader->sampleRate : 48000.0;
    const auto total = reader->lengthInSamples;
    setSampleRate (fileRate);
    ensureCapacity (total + chunkSamples);

    const int channels = juce::jmin (2, (int) reader->numChannels);
    juce::AudioBuffer<float> buffer (channels, chunkSamples);
    juce::int64 position = 0;

    while (position < total)
    {
        const int count = (int) juce::jmin ((juce::int64) chunkSamples, total - position);
        buffer.clear();

        if (! reader->read (&buffer, 0, count, position, true, true))
            break;

        if (channels == 1)
            writeBlock (position, buffer.getReadPointer (0), buffer.getReadPointer (0), count);
        else
            writeBlock (position, buffer.getReadPointer (0), buffer.getReadPointer (1), count);

        position += count;
    }

    setLengthSamples (position);

    if (std::abs (fileRate - targetSampleRate) > 1.0e-6)
        resampleTo (targetSampleRate);
    else
        setSampleRate (targetSampleRate);

    return getLengthSamples() > 0;
}

float TrackAudio::peakInRange (juce::int64 startSample, juce::int64 endSample, int maxProbe) const noexcept
{
    const auto length = getLengthSamples();
    const auto from = juce::jlimit ((juce::int64) 0, length, startSample);
    const auto to = juce::jlimit ((juce::int64) 0, length, endSample);

    if (to <= from || chunks.empty() || length <= 0)
        return 0.0f;

    const auto span = to - from;
    const auto probes = (juce::int64) juce::jmax (1, maxProbe);
    const auto stride = juce::jmax ((juce::int64) 1, span / probes);
    float peak = 0.0f;

    for (juce::int64 pos = from; pos < to; pos += stride)
    {
        const auto ci = (int) (pos / chunkSamples);

        if (ci >= (int) chunks.size())
            break;

        const auto off = (int) (pos % chunkSamples);
        const auto* data = chunks[(size_t) ci].get();
        peak = juce::jmax (peak, std::abs (data[off]), std::abs (data[chunkSamples + off]));
    }

    return peak;
}

} // namespace tr256
