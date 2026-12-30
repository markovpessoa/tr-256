#include "TrackAudio.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace tr256
{

namespace
{
    inline juce::uint16 readU16 (const juce::uint8* p) noexcept
    {
        return (juce::uint16) ((juce::uint16) p[0] | ((juce::uint16) p[1] << 8));
    }

    inline juce::uint32 readU32 (const juce::uint8* p) noexcept
    {
        return (juce::uint32) p[0] | ((juce::uint32) p[1] << 8)
               | ((juce::uint32) p[2] << 16) | ((juce::uint32) p[3] << 24);
    }

    inline float decodePcmSample (const juce::uint8* p, int bits) noexcept
    {
        if (bits == 16)
        {
            const auto v = (juce::int16) readU16 (p);
            return (float) v * (1.0f / 32768.0f);
        }

        if (bits == 24)
        {
            juce::int32 v = (juce::int32) p[0] | ((juce::int32) p[1] << 8)
                            | ((juce::int32) p[2] << 16);

            if ((v & 0x800000) != 0)
                v |= ~0xFFFFFF;

            return (float) v * (1.0f / 8388608.0f);
        }

        const auto v = (juce::int32) readU32 (p);
        return (float) ((double) v / 2147483648.0);
    }
}

struct TrackAudio::MappedWav
{
    explicit MappedWav (const juce::File& sourceFile)
        : file (sourceFile),
          mapping (sourceFile, juce::MemoryMappedFile::readOnly)
    {
        data = static_cast<const juce::uint8*> (mapping.getData());
        mapSize = mapping.getSize();
    }

    juce::File file;
    juce::MemoryMappedFile mapping;
    const juce::uint8* data { nullptr };
    size_t mapSize { 0 };
    size_t dataOffset { 0 };
    size_t dataSize { 0 };
    int channels { 2 };
    int bitsPerSample { 24 };
    int blockAlign { 6 };
    juce::int64 lengthSamples { 0 };
    double sampleRate { 48000.0 };
};

TrackAudio::~TrackAudio() = default;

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
    if (mapped != nullptr)
        materializeMapped();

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
    mapped.reset();
    lengthSamples.store (0, std::memory_order_relaxed);
}

void TrackAudio::ensureCapacity (juce::int64 samples)
{
    if (mapped != nullptr)
        materializeMapped();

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

juce::File TrackAudio::getSourceFile() const noexcept
{
    return mapped != nullptr ? mapped->file : juce::File();
}

bool TrackAudio::loadWavMapped (const juce::File& file, double targetSampleRate,
                                juce::String& error)
{
    clear();

    if (! file.existsAsFile() || file.getSize() < 44)
    {
        error = "Could not read the file: " + file.getFileName();
        return false;
    }

    auto info = std::make_shared<MappedWav> (file);

    if (info->data == nullptr || info->mapSize < 44)
    {
        error = "Could not map the file: " + file.getFileName();
        return false;
    }

    const auto* data = info->data;
    const auto size = info->mapSize;

    if (std::memcmp (data, "RIFF", 4) != 0 || std::memcmp (data + 8, "WAVE", 4) != 0)
        return false;

    size_t offset = 12;
    bool haveFmt = false;
    bool haveData = false;
    juce::uint16 format = 0;
    juce::uint16 channels = 0;
    juce::uint32 rate = 0;
    juce::uint16 blockAlign = 0;
    juce::uint16 bits = 0;
    size_t dataOffset = 0;
    size_t dataSize = 0;

    while (offset + 8 <= size)
    {
        const auto* header = data + offset;
        const auto chunkSize = (size_t) readU32 (header + 4);
        const size_t chunkData = offset + 8;

        if (chunkSize > size - chunkData)
            break;

        if (std::memcmp (header, "fmt ", 4) == 0 && chunkSize >= 16)
        {
            format = readU16 (data + chunkData);
            channels = readU16 (data + chunkData + 2);
            rate = readU32 (data + chunkData + 4);
            blockAlign = readU16 (data + chunkData + 12);
            bits = readU16 (data + chunkData + 14);

            if (format == 0xFFFE)
            {
                if (chunkSize < 40)
                    return false;

                format = readU16 (data + chunkData + 24);
            }

            haveFmt = true;
        }
        else if (std::memcmp (header, "data", 4) == 0)
        {
            dataOffset = chunkData;
            dataSize = chunkSize;
            haveData = true;
        }

        const size_t advance = chunkSize + (chunkSize & 1u);

        if (advance > size - chunkData)
            break;

        offset = chunkData + advance;
    }

    if (! haveFmt || ! haveData || format != 1)
        return false;

    if ((channels != 1 && channels != 2)
        || (bits != 16 && bits != 24 && bits != 32))
        return false;

    const auto bytesPerSample = (int) bits / 8;

    if ((int) blockAlign != (int) channels * bytesPerSample || rate < 1000)
        return false;

    if (std::abs ((double) rate - targetSampleRate) > 1.0)
        return false;

    if (dataSize == 0 || dataOffset > size || dataSize > size - dataOffset)
        return false;

    const auto frames = (juce::int64) (dataSize / (size_t) blockAlign);

    if (frames <= 0)
        return false;

    info->dataOffset = dataOffset;
    info->dataSize = dataSize;
    info->channels = (int) channels;
    info->bitsPerSample = (int) bits;
    info->blockAlign = (int) blockAlign;
    info->lengthSamples = frames;
    info->sampleRate = (double) rate;

    mapped = std::move (info);
    sampleRate = targetSampleRate > 1000.0 ? targetSampleRate : (double) rate;
    lengthSamples.store (frames, std::memory_order_relaxed);
    return true;
}

float TrackAudio::sampleAt (int channel, juce::int64 index) const noexcept
{
    if (mapped != nullptr)
    {
        if (index < 0 || index >= mapped->lengthSamples)
            return 0.0f;

        const auto* frame = mapped->data + mapped->dataOffset
                            + (size_t) index * (size_t) mapped->blockAlign;
        const int sourceChannel = mapped->channels == 1 ? 0 : juce::jlimit (0, 1, channel);
        return decodePcmSample (frame + (size_t) sourceChannel * (size_t) (mapped->bitsPerSample / 8),
                                mapped->bitsPerSample);
    }

    const auto ci = (int) (index / chunkSamples);
    const auto off = (int) (index % chunkSamples);

    if (ci < 0 || ci >= (int) chunks.size())
        return 0.0f;

    return chunks[(size_t) ci].get()[channel * chunkSamples + off];
}

void TrackAudio::materializeMapped()
{
    if (mapped == nullptr)
        return;

    const auto source = mapped;
    const auto maxSamples = (juce::int64) maxChunks * (juce::int64) chunkSamples;
    const auto length = juce::jmin (source->lengthSamples, maxSamples);
    const int chunkCount = (int) ((length + chunkSamples - 1) / chunkSamples);

    std::vector<std::unique_ptr<float[]>> newChunks;
    newChunks.reserve ((size_t) chunkCount);

    for (int ci = 0; ci < chunkCount; ++ci)
    {
        auto data = std::make_unique<float[]> ((size_t) chunkSamples * 2);
        std::fill (data.get(), data.get() + (size_t) chunkSamples * 2, 0.0f);
        const auto start = (juce::int64) ci * chunkSamples;
        const int count = (int) juce::jmin ((juce::int64) chunkSamples, length - start);

        for (int i = 0; i < count; ++i)
        {
            const auto* frame = source->data + source->dataOffset
                                + (size_t) (start + i) * (size_t) source->blockAlign;
            const auto bytesPerSample = (size_t) (source->bitsPerSample / 8);
            data[(size_t) i] = decodePcmSample (frame, source->bitsPerSample);
            data[(size_t) chunkSamples + (size_t) i]
                = decodePcmSample (frame + (source->channels == 2 ? bytesPerSample : 0),
                                   source->bitsPerSample);
        }

        newChunks.push_back (std::move (data));
    }

    chunks = std::move (newChunks);
    mapped.reset();
    lengthSamples.store (length, std::memory_order_relaxed);
}

int TrackAudio::writeBlock (juce::int64 startSample, const float* left, const float* right,
                            int numSamples) noexcept
{
    if (mapped != nullptr)
        materializeMapped();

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

    if (mapped != nullptr)
    {
        const auto& info = *mapped;
        const auto bytesPerSample = (size_t) (info.bitsPerSample / 8);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto index = startSample + i;

            if (index < 0 || index >= length)
            {
                dstL[i] = 0.0f;
                dstR[i] = 0.0f;
                continue;
            }

            const auto* frame = info.data + info.dataOffset
                                + (size_t) index * (size_t) info.blockAlign;
            dstL[i] = decodePcmSample (frame, info.bitsPerSample);
            dstR[i] = decodePcmSample (frame + (info.channels == 2 ? bytesPerSample : 0),
                                       info.bitsPerSample);
        }

        return;
    }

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
    const auto length = lengthSamples.load (std::memory_order_relaxed);

    if (mapped != nullptr)
    {
        copy->mapped = mapped;
        copy->sampleRate = sampleRate;
        copy->lengthSamples.store (length, std::memory_order_relaxed);
        return copy;
    }

    if (length <= 0)
        return copy;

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

    if (mapped != nullptr && other.mapped == mapped)
        return true;

    constexpr int block = 2048;
    float aL[block], aR[block], bL[block], bR[block];

    for (juce::int64 position = 0; position < length; position += block)
    {
        const int count = (int) juce::jmin ((juce::int64) block, length - position);
        readBlock (position, aL, aR, count);
        other.readBlock (position, bL, bR, count);

        for (int i = 0; i < count; ++i)
            if (aL[i] != bL[i] || aR[i] != bR[i])
                return false;
    }

    return true;
}

void TrackAudio::clearRange (juce::int64 startSample, juce::int64 endSample) noexcept
{
    const auto length = getLengthSamples();
    const auto from = juce::jlimit ((juce::int64) 0, length, startSample);
    const auto to = juce::jlimit (from, length, endSample);

    if (to <= from)
        return;

    if (mapped != nullptr)
        materializeMapped();

    if (chunks.empty())
        return;

    const int firstChunk = (int) (from / chunkSamples);
    const int lastChunk = (int) ((to - 1) / chunkSamples);

    for (int ci = firstChunk; ci <= lastChunk; ++ci)
    {
        if (ci < 0 || ci >= (int) chunks.size())
            continue;

        const auto chunkStart = (juce::int64) ci * chunkSamples;
        const auto firstOffset = juce::jlimit ((juce::int64) 0, (juce::int64) chunkSamples, from - chunkStart);
        const auto lastOffset = juce::jlimit ((juce::int64) 0, (juce::int64) chunkSamples, to - chunkStart);

        if (lastOffset <= firstOffset)
            continue;

        auto* data = chunks[(size_t) ci].get();
        juce::FloatVectorOperations::clear (data + firstOffset, (int) (lastOffset - firstOffset));
        juce::FloatVectorOperations::clear (data + chunkSamples + firstOffset,
                                            (int) (lastOffset - firstOffset));
    }
}

void TrackAudio::resampleTo (double newSampleRate)
{
    if (newSampleRate < 1000.0)
        newSampleRate = 48000.0;

    if (mapped != nullptr)
        materializeMapped();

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
    if (loadWavMapped (file, targetSampleRate, error))
        return true;

    // Either a format/rate unsupported by the zero-copy path or a bad file:
    // fall back to the full RAM loader (which also resamples if needed).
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
    const auto to = juce::jlimit (from, length, endSample);

    if (to <= from || length <= 0)
        return 0.0f;

    const auto span = to - from;
    const auto probes = (juce::int64) juce::jmax (1, maxProbe);
    const auto stride = juce::jmax ((juce::int64) 1, span / probes);

    if (mapped == nullptr && chunks.empty())
        return 0.0f;

    float peak = 0.0f;

    for (juce::int64 pos = from; pos < to; pos += stride)
    {
        if (mapped == nullptr && pos / chunkSamples >= (juce::int64) chunks.size())
            break;

        peak = juce::jmax (peak, std::abs (sampleAt (0, pos)), std::abs (sampleAt (1, pos)));
    }

    return peak;
}

} // namespace tr256
