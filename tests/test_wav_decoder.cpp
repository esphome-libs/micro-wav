// Copyright 2026 Kevin Ahrendt
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "micro_wav/wav_decoder.h"
#include "wav_test_data.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace micro_wav;

static int tests_run = 0;
static int tests_passed = 0;

#define CHECK(cond, msg)                                                                        \
    do {                                                                                        \
        const bool check_ok_ = (cond);                                                          \
        if (!check_ok_) {                                                                       \
            fprintf(stderr, "  FAIL: %s (line %d)\n    condition: %s\n", msg, __LINE__, #cond); \
            return false;                                                                       \
        }                                                                                       \
    } while (0)

#define RUN_TEST(fn)            \
    do {                        \
        tests_run++;            \
        printf("  %-60s", #fn); \
        if (fn()) {             \
            tests_passed++;     \
            printf("PASS\n");   \
        } else {                \
            printf("FAIL\n");   \
        }                       \
    } while (0)

// ---------------------------------------------------------------------------
// Helper: decode header from entire buffer in one call
// ---------------------------------------------------------------------------
static WAVDecoderResult decode_header(WAVDecoder& decoder, const uint8_t* data, size_t len) {
    size_t consumed = 0;
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (consumed < len && result == WAV_DECODER_NEED_MORE_DATA) {
        size_t ate = 0;
        size_t decoded = 0;
        result = decoder.decode(data + consumed, len - consumed, nullptr, 0, ate, decoded);
        consumed += ate;
    }
    return result;
}

// ---------------------------------------------------------------------------
// Helper: decode header by feeding chunk_size bytes at a time (streaming test)
// ---------------------------------------------------------------------------
static WAVDecoderResult decode_header_chunked(WAVDecoder& decoder, const uint8_t* data, size_t len,
                                              size_t chunk_size) {
    size_t pos = 0;
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (pos < len && result == WAV_DECODER_NEED_MORE_DATA) {
        size_t remaining = len - pos;
        size_t feed = remaining < chunk_size ? remaining : chunk_size;
        size_t ate = 0;
        size_t decoded = 0;
        result = decoder.decode(data + pos, feed, nullptr, 0, ate, decoded);
        pos += ate;
    }
    return result;
}

// ---------------------------------------------------------------------------
// Helper: decode header then all audio in one call
// ---------------------------------------------------------------------------
static WAVDecoderResult decode_all(WAVDecoder& decoder, const uint8_t* data, size_t len,
                                   uint8_t* output, size_t output_size, size_t& total_samples) {
    size_t pos = 0;
    total_samples = 0;

    // Header phase
    while (pos < len) {
        size_t consumed = 0;
        size_t decoded = 0;
        WAVDecoderResult result =
            decoder.decode(data + pos, len - pos, nullptr, 0, consumed, decoded);
        pos += consumed;
        if (result == WAV_DECODER_HEADER_READY) {
            break;
        }
        if (result != WAV_DECODER_NEED_MORE_DATA) {
            return result;
        }
    }

    // Audio decode phase
    WAVDecoderResult last_result = WAV_DECODER_SUCCESS;
    while (pos < len && last_result == WAV_DECODER_SUCCESS) {
        size_t consumed = 0;
        size_t decoded = 0;
        last_result = decoder.decode(
            data + pos, len - pos, output + total_samples * decoder.get_bits_per_sample() / 8,
            output_size - total_samples * decoder.get_bits_per_sample() / 8, consumed, decoded);
        pos += consumed;
        total_samples += decoded;
    }
    return last_result;
}

// ============================================================================
// Header tests
// ============================================================================

static bool test_pcm_16bit_mono_16000hz() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::pcm_16bit_mono_16000hz,
                                            test_data::pcm_16bit_mono_16000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 16000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 1000, "data chunk size");
    return true;
}

static bool test_pcm_16bit_stereo_44100hz() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::pcm_16bit_stereo_44100hz,
                                            test_data::pcm_16bit_stereo_44100hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format");
    CHECK(decoder.get_channels() == 2, "channels");
    CHECK(decoder.get_sample_rate() == 44100, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 8820, "data chunk size");
    return true;
}

static bool test_pcm_32bit_mono_48000hz() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::pcm_32bit_mono_48000hz,
                                            test_data::pcm_32bit_mono_48000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 48000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 32, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 4800, "data chunk size");
    return true;
}

static bool test_float_32bit_stereo_48000hz() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::float_32bit_stereo_48000hz,
                                            test_data::float_32bit_stereo_48000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_IEEE_FLOAT, "audio format");
    CHECK(decoder.get_channels() == 2, "channels");
    CHECK(decoder.get_sample_rate() == 48000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 32, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 3200, "data chunk size");
    return true;
}

static bool test_alaw_8bit_mono_8000hz() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::alaw_8bit_mono_8000hz,
                                            test_data::alaw_8bit_mono_8000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_ALAW, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 8000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample (after decode setup)");
    CHECK(decoder.get_data_chunk_size() == 2000, "data chunk size");
    return true;
}

static bool test_mulaw_8bit_mono_8000hz() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::mulaw_8bit_mono_8000hz,
                                            test_data::mulaw_8bit_mono_8000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_MULAW, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 8000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample (after decode setup)");
    CHECK(decoder.get_data_chunk_size() == 2000, "data chunk size");
    return true;
}

static bool test_unknown_chunk_before_fmt() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::pcm_with_unknown_chunk,
                                            test_data::pcm_with_unknown_chunk_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 16000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 1000, "data chunk size");
    return true;
}

static bool test_unknown_chunk_after_fmt() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::pcm_with_unknown_after_fmt,
                                            test_data::pcm_with_unknown_after_fmt_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 16000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 1000, "data chunk size");
    return true;
}

static bool test_extensible_pcm_24bit() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::extensible_pcm_24bit_stereo_96000hz,
                                            test_data::extensible_pcm_24bit_stereo_96000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format (from subformat)");
    CHECK(decoder.get_channels() == 2, "channels");
    CHECK(decoder.get_sample_rate() == 96000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 24, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 5760, "data chunk size");
    return true;
}

static bool test_extensible_float_32bit() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::extensible_float_32bit_mono_44100hz,
                                            test_data::extensible_float_32bit_mono_44100hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_IEEE_FLOAT, "audio format (from subformat)");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 44100, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 32, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 4410, "data chunk size");
    return true;
}

static bool test_fmt_size_18() {
    WAVDecoder decoder;
    WAVDecoderResult result =
        decode_header(decoder, test_data::pcm_fmt_size_18, test_data::pcm_fmt_size_18_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "decode result");
    CHECK(decoder.get_audio_format() == WAV_FORMAT_PCM, "audio format");
    CHECK(decoder.get_channels() == 1, "channels");
    CHECK(decoder.get_sample_rate() == 16000, "sample rate");
    CHECK(decoder.get_bits_per_sample() == 16, "bits per sample");
    CHECK(decoder.get_data_chunk_size() == 1000, "data chunk size");
    return true;
}

// ============================================================================
// Error tests
// ============================================================================

static bool test_error_no_riff() {
    WAVDecoder decoder;
    WAVDecoderResult result =
        decode_header(decoder, test_data::error_no_riff, test_data::error_no_riff_len);
    CHECK(result == WAV_DECODER_ERROR_NO_RIFF, "expected NO_RIFF error");
    return true;
}

static bool test_error_no_wave() {
    WAVDecoder decoder;
    WAVDecoderResult result =
        decode_header(decoder, test_data::error_no_wave, test_data::error_no_wave_len);
    CHECK(result == WAV_DECODER_ERROR_NO_WAVE, "expected NO_WAVE error");
    return true;
}

static bool test_error_fmt_too_small() {
    WAVDecoder decoder;
    WAVDecoderResult result =
        decode_header(decoder, test_data::error_fmt_too_small, test_data::error_fmt_too_small_len);
    CHECK(result == WAV_DECODER_ERROR_FAILED, "expected FAILED error");
    return true;
}

static bool test_error_extensible_too_small() {
    WAVDecoder decoder;
    WAVDecoderResult result = decode_header(decoder, test_data::error_extensible_too_small,
                                            test_data::error_extensible_too_small_len);
    CHECK(result == WAV_DECODER_ERROR_FAILED, "expected FAILED error");
    return true;
}

// ============================================================================
// Decode tests
// ============================================================================

static bool test_decode_pcm_8bit() {
    WAVDecoder decoder;
    uint8_t output[4];
    size_t total = 0;
    WAVDecoderResult result =
        decode_all(decoder, test_data::decode_pcm_8bit_mono, test_data::decode_pcm_8bit_mono_len,
                   output, sizeof(output), total);
    CHECK(result == WAV_DECODER_END_OF_STREAM || result == WAV_DECODER_SUCCESS, "decode result");
    CHECK(total == 4, "4 samples decoded");
    CHECK(decoder.get_bits_per_sample() == 8, "output bps = 8");
    // 0x00 unsigned -> 0x80 signed, 0x80->0x00, 0xFF->0x7F, 0x40->0xC0
    CHECK(output[0] == 0x80, "sample 0");
    CHECK(output[1] == 0x00, "sample 1");
    CHECK(output[2] == 0x7F, "sample 2");
    CHECK(output[3] == 0xC0, "sample 3");
    return true;
}

static bool test_decode_pcm_16bit() {
    WAVDecoder decoder;
    uint8_t output[6];
    size_t total = 0;
    WAVDecoderResult result =
        decode_all(decoder, test_data::decode_pcm_16bit_mono, test_data::decode_pcm_16bit_mono_len,
                   output, sizeof(output), total);
    CHECK(result == WAV_DECODER_END_OF_STREAM || result == WAV_DECODER_SUCCESS, "decode result");
    CHECK(total == 3, "3 samples decoded");
    CHECK(decoder.get_bits_per_sample() == 16, "output bps = 16");
    // Pass-through: bytes should match input audio
    CHECK(output[0] == 0x00 && output[1] == 0x00, "sample 0 = 0");
    CHECK(output[2] == 0xFF && output[3] == 0x7F, "sample 1 = 32767");
    CHECK(output[4] == 0x00 && output[5] == 0x80, "sample 2 = -32768");
    return true;
}

static bool test_decode_pcm_24bit() {
    WAVDecoder decoder;
    uint8_t output[6];
    size_t total = 0;
    WAVDecoderResult result =
        decode_all(decoder, test_data::decode_pcm_24bit_mono, test_data::decode_pcm_24bit_mono_len,
                   output, sizeof(output), total);
    CHECK(result == WAV_DECODER_END_OF_STREAM || result == WAV_DECODER_SUCCESS, "decode result");
    CHECK(total == 2, "2 samples decoded");
    CHECK(decoder.get_bits_per_sample() == 24, "output bps = 24");
    // Pass-through
    CHECK(output[0] == 0x01 && output[1] == 0x02 && output[2] == 0x03, "sample 0");
    CHECK(output[3] == 0x04 && output[4] == 0x05 && output[5] == 0x06, "sample 1");
    return true;
}

static int16_t read_le16(const uint8_t* p) {
    return static_cast<int16_t>(static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8));
}

static int32_t read_le32(const uint8_t* p) {
    return static_cast<int32_t>(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                                (static_cast<uint32_t>(p[2]) << 16) |
                                (static_cast<uint32_t>(p[3]) << 24));
}

static bool test_decode_alaw() {
    WAVDecoder decoder;
    uint8_t output[8];  // 4 samples x 2 bytes
    size_t total = 0;
    WAVDecoderResult result =
        decode_all(decoder, test_data::decode_alaw_mono, test_data::decode_alaw_mono_len, output,
                   sizeof(output), total);
    CHECK(result == WAV_DECODER_END_OF_STREAM || result == WAV_DECODER_SUCCESS, "decode result");
    CHECK(total == 4, "4 samples decoded");
    CHECK(decoder.get_bits_per_sample() == 16, "output bps = 16");
    CHECK(read_le16(output + 0) == 8, "sample 0 = +8");
    CHECK(read_le16(output + 2) == -8, "sample 1 = -8");
    CHECK(read_le16(output + 4) == -32256, "sample 2 = -32256");
    CHECK(read_le16(output + 6) == 32256, "sample 3 = +32256");
    return true;
}

static bool test_decode_mulaw() {
    WAVDecoder decoder;
    uint8_t output[8];  // 4 samples x 2 bytes
    size_t total = 0;
    WAVDecoderResult result =
        decode_all(decoder, test_data::decode_mulaw_mono, test_data::decode_mulaw_mono_len, output,
                   sizeof(output), total);
    CHECK(result == WAV_DECODER_END_OF_STREAM || result == WAV_DECODER_SUCCESS, "decode result");
    CHECK(total == 4, "4 samples decoded");
    CHECK(decoder.get_bits_per_sample() == 16, "output bps = 16");
    CHECK(read_le16(output + 0) == 0, "sample 0 = 0");
    CHECK(read_le16(output + 2) == 0, "sample 1 = 0");
    CHECK(read_le16(output + 4) == -32124, "sample 2 = -32124");
    CHECK(read_le16(output + 6) == 32124, "sample 3 = +32124");
    return true;
}

static bool test_decode_float() {
    WAVDecoder decoder;
    uint8_t output[8];  // 2 samples x 4 bytes
    size_t total = 0;
    WAVDecoderResult result =
        decode_all(decoder, test_data::decode_float_mono, test_data::decode_float_mono_len, output,
                   sizeof(output), total);
    CHECK(result == WAV_DECODER_END_OF_STREAM || result == WAV_DECODER_SUCCESS, "decode result");
    CHECK(total == 2, "2 samples decoded");
    CHECK(decoder.get_bits_per_sample() == 32, "output bps = 32");
    CHECK(read_le32(output + 0) == 0, "sample 0 = 0");
    // 0.5 * 2^31 = 1073741824 (exact)
    CHECK(read_le32(output + 4) == 1073741824, "sample 1 = 1073741824");
    return true;
}

static bool test_decode_end_of_stream() {
    WAVDecoder decoder;
    uint8_t output[6];
    size_t total = 0;
    decode_all(decoder, test_data::decode_pcm_16bit_mono, test_data::decode_pcm_16bit_mono_len,
               output, sizeof(output), total);

    // Next call should return END_OF_STREAM
    size_t consumed = 0;
    size_t decoded = 0;
    uint8_t dummy[2];
    WAVDecoderResult result = decoder.decode(nullptr, 0, dummy, sizeof(dummy), consumed, decoded);
    CHECK(result == WAV_DECODER_END_OF_STREAM, "end of stream after all data consumed");
    CHECK(decoded == 0, "no samples decoded");
    return true;
}

static bool test_decode_streaming() {
    // Feed the PCM 16-bit file one byte at a time through decode
    WAVDecoder decoder;
    const uint8_t* data = test_data::decode_pcm_16bit_mono;
    size_t len = test_data::decode_pcm_16bit_mono_len;
    size_t pos = 0;

    // Header phase: feed byte by byte
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (pos < len && result == WAV_DECODER_NEED_MORE_DATA) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(data + pos, 1, nullptr, 0, consumed, decoded);
        pos += consumed;
    }
    CHECK(result == WAV_DECODER_HEADER_READY, "header ready after streaming");
    CHECK(decoder.get_bits_per_sample() == 16, "output bps = 16");

    // Audio phase: feed one byte at a time with a throwaway window (advance by
    // bytes_consumed, never re-present). A 16-bit mono frame is 2 bytes, so the
    // decoder buffers the first byte internally and completes the frame when the
    // second arrives; the caller retains nothing.
    uint8_t output[6];
    size_t total = 0;
    while (pos < len) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(data + pos, 1, output + total * 2, sizeof(output) - total * 2,
                                consumed, decoded);
        pos += consumed;
        total += decoded;
        if (result == WAV_DECODER_END_OF_STREAM) {
            break;
        }
    }
    CHECK(total == 3, "3 samples decoded via streaming");
    CHECK(output[0] == 0x00 && output[1] == 0x00, "stream sample 0");
    CHECK(output[2] == 0xFF && output[3] == 0x7F, "stream sample 1");
    CHECK(output[4] == 0x00 && output[5] == 0x80, "stream sample 2");
    return true;
}

static bool test_decode_streaming_8bit() {
    // Feed the PCM 8-bit file one byte at a time. 8-bit samples are atomic, so they are
    // never buffered as partial; this covers the inline unsigned->signed conversion under
    // byte-by-byte feeding.
    WAVDecoder decoder;
    const uint8_t* data = test_data::decode_pcm_8bit_mono;
    size_t len = test_data::decode_pcm_8bit_mono_len;
    size_t pos = 0;

    // Header phase: feed byte by byte
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (pos < len && result == WAV_DECODER_NEED_MORE_DATA) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(data + pos, 1, nullptr, 0, consumed, decoded);
        pos += consumed;
    }
    CHECK(result == WAV_DECODER_HEADER_READY, "header ready after streaming");
    CHECK(decoder.get_bits_per_sample() == 8, "output bps = 8");

    // Audio phase: feed byte by byte
    uint8_t output[4];
    size_t total = 0;
    while (pos < len) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(data + pos, 1, output + total, sizeof(output) - total, consumed,
                                decoded);
        pos += consumed;
        total += decoded;
        if (result == WAV_DECODER_END_OF_STREAM) {
            break;
        }
    }
    CHECK(total == 4, "4 samples decoded via streaming");
    // 0x00 unsigned -> 0x80 signed, 0x80->0x00, 0xFF->0x7F, 0x40->0xC0
    CHECK(output[0] == 0x80, "stream sample 0");
    CHECK(output[1] == 0x00, "stream sample 1");
    CHECK(output[2] == 0x7F, "stream sample 2");
    CHECK(output[3] == 0xC0, "stream sample 3");
    return true;
}

// ============================================================================
// Streaming header tests: feed each valid header 1 byte at a time
// ============================================================================

struct StreamingTestCase {
    const char* name;
    const uint8_t* data;
    size_t len;
    WAVAudioFormat expected_format;
    uint16_t expected_channels;
    uint32_t expected_sample_rate;
    uint16_t expected_bits;
    uint32_t expected_data_size;
};

static const StreamingTestCase STREAMING_CASES[] = {
    {"pcm_16bit_mono_16000hz", test_data::pcm_16bit_mono_16000hz,
     test_data::pcm_16bit_mono_16000hz_len, WAV_FORMAT_PCM, 1, 16000, 16, 1000},
    {"pcm_16bit_stereo_44100hz", test_data::pcm_16bit_stereo_44100hz,
     test_data::pcm_16bit_stereo_44100hz_len, WAV_FORMAT_PCM, 2, 44100, 16, 8820},
    {"pcm_32bit_mono_48000hz", test_data::pcm_32bit_mono_48000hz,
     test_data::pcm_32bit_mono_48000hz_len, WAV_FORMAT_PCM, 1, 48000, 32, 4800},
    {"float_32bit_stereo_48000hz", test_data::float_32bit_stereo_48000hz,
     test_data::float_32bit_stereo_48000hz_len, WAV_FORMAT_IEEE_FLOAT, 2, 48000, 32, 3200},
    {"alaw_8bit_mono_8000hz", test_data::alaw_8bit_mono_8000hz,
     test_data::alaw_8bit_mono_8000hz_len, WAV_FORMAT_ALAW, 1, 8000, 16, 2000},
    {"mulaw_8bit_mono_8000hz", test_data::mulaw_8bit_mono_8000hz,
     test_data::mulaw_8bit_mono_8000hz_len, WAV_FORMAT_MULAW, 1, 8000, 16, 2000},
    {"pcm_with_unknown_chunk", test_data::pcm_with_unknown_chunk,
     test_data::pcm_with_unknown_chunk_len, WAV_FORMAT_PCM, 1, 16000, 16, 1000},
    {"pcm_with_unknown_after_fmt", test_data::pcm_with_unknown_after_fmt,
     test_data::pcm_with_unknown_after_fmt_len, WAV_FORMAT_PCM, 1, 16000, 16, 1000},
    {"extensible_pcm_24bit", test_data::extensible_pcm_24bit_stereo_96000hz,
     test_data::extensible_pcm_24bit_stereo_96000hz_len, WAV_FORMAT_PCM, 2, 96000, 24, 5760},
    {"extensible_float_32bit", test_data::extensible_float_32bit_mono_44100hz,
     test_data::extensible_float_32bit_mono_44100hz_len, WAV_FORMAT_IEEE_FLOAT, 1, 44100, 32, 4410},
    {"pcm_fmt_size_18", test_data::pcm_fmt_size_18, test_data::pcm_fmt_size_18_len, WAV_FORMAT_PCM,
     1, 16000, 16, 1000},
};

static bool test_streaming_byte_by_byte() {
    for (const auto& tc : STREAMING_CASES) {
        WAVDecoder decoder;
        WAVDecoderResult result = decode_header_chunked(decoder, tc.data, tc.len, 1);
        if (result != WAV_DECODER_HEADER_READY) {
            fprintf(stderr, "  FAIL: streaming byte-by-byte %s: bad result %d\n", tc.name, static_cast<int>(result));
            return false;
        }
        if (decoder.get_audio_format() != tc.expected_format ||
            decoder.get_channels() != tc.expected_channels ||
            decoder.get_sample_rate() != tc.expected_sample_rate ||
            decoder.get_bits_per_sample() != tc.expected_bits ||
            decoder.get_data_chunk_size() != tc.expected_data_size) {
            fprintf(stderr, "  FAIL: streaming byte-by-byte %s: field mismatch\n", tc.name);
            return false;
        }
    }
    return true;
}

static bool test_streaming_two_bytes() {
    for (const auto& tc : STREAMING_CASES) {
        WAVDecoder decoder;
        WAVDecoderResult result = decode_header_chunked(decoder, tc.data, tc.len, 2);
        if (result != WAV_DECODER_HEADER_READY) {
            fprintf(stderr, "  FAIL: streaming 2-byte %s: bad result %d\n", tc.name, static_cast<int>(result));
            return false;
        }
        if (decoder.get_audio_format() != tc.expected_format ||
            decoder.get_channels() != tc.expected_channels ||
            decoder.get_sample_rate() != tc.expected_sample_rate ||
            decoder.get_bits_per_sample() != tc.expected_bits ||
            decoder.get_data_chunk_size() != tc.expected_data_size) {
            fprintf(stderr, "  FAIL: streaming 2-byte %s: field mismatch\n", tc.name);
            return false;
        }
    }
    return true;
}

static bool test_streaming_three_bytes() {
    for (const auto& tc : STREAMING_CASES) {
        WAVDecoder decoder;
        WAVDecoderResult result = decode_header_chunked(decoder, tc.data, tc.len, 3);
        if (result != WAV_DECODER_HEADER_READY) {
            fprintf(stderr, "  FAIL: streaming 3-byte %s: bad result %d\n", tc.name, static_cast<int>(result));
            return false;
        }
        if (decoder.get_audio_format() != tc.expected_format ||
            decoder.get_channels() != tc.expected_channels ||
            decoder.get_sample_rate() != tc.expected_sample_rate ||
            decoder.get_bits_per_sample() != tc.expected_bits ||
            decoder.get_data_chunk_size() != tc.expected_data_size) {
            fprintf(stderr, "  FAIL: streaming 3-byte %s: field mismatch\n", tc.name);
            return false;
        }
    }
    return true;
}

static bool test_streaming_five_bytes() {
    for (const auto& tc : STREAMING_CASES) {
        WAVDecoder decoder;
        WAVDecoderResult result = decode_header_chunked(decoder, tc.data, tc.len, 5);
        if (result != WAV_DECODER_HEADER_READY) {
            fprintf(stderr, "  FAIL: streaming 5-byte %s: bad result %d\n", tc.name, static_cast<int>(result));
            return false;
        }
        if (decoder.get_audio_format() != tc.expected_format ||
            decoder.get_channels() != tc.expected_channels ||
            decoder.get_sample_rate() != tc.expected_sample_rate ||
            decoder.get_bits_per_sample() != tc.expected_bits ||
            decoder.get_data_chunk_size() != tc.expected_data_size) {
            fprintf(stderr, "  FAIL: streaming 5-byte %s: field mismatch\n", tc.name);
            return false;
        }
    }
    return true;
}

// ============================================================================
// Reset test
// ============================================================================

static bool test_reset() {
    WAVDecoder decoder;

    // Decode first header
    WAVDecoderResult result = decode_header(decoder, test_data::pcm_16bit_mono_16000hz,
                                            test_data::pcm_16bit_mono_16000hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "first decode");
    CHECK(decoder.get_sample_rate() == 16000, "first sample rate");

    // Reset and decode a different header
    decoder.reset();
    result = decode_header(decoder, test_data::pcm_16bit_stereo_44100hz,
                           test_data::pcm_16bit_stereo_44100hz_len);
    CHECK(result == WAV_DECODER_HEADER_READY, "second decode after reset");
    CHECK(decoder.get_sample_rate() == 44100, "second sample rate");
    CHECK(decoder.get_channels() == 2, "second channels");
    return true;
}

// ============================================================================
// Incomplete data test
// ============================================================================

static bool test_incomplete_data() {
    WAVDecoder decoder;
    // Feed only a partial RIFF header
    static constexpr size_t PARTIAL_HEADER_SIZE = 10;
    size_t consumed = 0;
    size_t decoded = 0;
    WAVDecoderResult result = decoder.decode(test_data::pcm_16bit_mono_16000hz, PARTIAL_HEADER_SIZE,
                                             nullptr, 0, consumed, decoded);
    CHECK(result == WAV_DECODER_NEED_MORE_DATA, "partial feed returns NEED_MORE_DATA");
    return true;
}

// ============================================================================
// Streaming-sentinel test: data chunk size of 0 should be treated as unknown
// length (read until input runs out), not as immediate end-of-stream.
// ============================================================================

// Hand-crafted minimal PCM 16-bit mono 16 kHz WAV with data chunk size = 0
// and three PCM samples (0, +32767, -32768) appended after the header.
static constexpr uint8_t SENTINEL_WAV[] = {
    // RIFF header
    'R',
    'I',
    'F',
    'F',
    0x00,
    0x00,
    0x00,
    0x00,  // RIFF size: also 0; should not affect decoder
    'W',
    'A',
    'V',
    'E',
    // fmt chunk
    'f',
    'm',
    't',
    ' ',
    0x10,
    0x00,
    0x00,
    0x00,  // fmt size = 16
    0x01,
    0x00,  // audio format = 1 (PCM)
    0x01,
    0x00,  // channels = 1
    0x80,
    0x3E,
    0x00,
    0x00,  // sample rate = 16000
    0x00,
    0x7D,
    0x00,
    0x00,  // byte rate = 32000
    0x02,
    0x00,  // block align = 2
    0x10,
    0x00,  // bits per sample = 16
    // data chunk header with sentinel size 0
    'd',
    'a',
    't',
    'a',
    0x00,
    0x00,
    0x00,
    0x00,  // data chunk size = 0 (streaming sentinel)
    // Three 16-bit LE PCM samples: 0, +32767, -32768
    0x00,
    0x00,
    0xFF,
    0x7F,
    0x00,
    0x80,
};
static constexpr size_t SENTINEL_WAV_LEN = sizeof(SENTINEL_WAV);
static constexpr size_t HEADER_LEN = 44;
static constexpr size_t PCM_BYTES = SENTINEL_WAV_LEN - HEADER_LEN;

static bool test_data_chunk_size_zero_streams() {
    WAVDecoder decoder;
    size_t pos = 0;

    // Header phase: feed bytes until HEADER_READY
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (pos < SENTINEL_WAV_LEN) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(SENTINEL_WAV + pos, SENTINEL_WAV_LEN - pos, nullptr, 0, consumed,
                                decoded);
        pos += consumed;
        if (result == WAV_DECODER_HEADER_READY) {
            break;
        }
        CHECK(result == WAV_DECODER_NEED_MORE_DATA, "header phase result");
    }
    CHECK(result == WAV_DECODER_HEADER_READY, "header ready reached");
    // Sentinel zero is normalized to UINT32_MAX so the decoder treats the data
    // section as unbounded instead of immediately ending.
    CHECK(decoder.get_data_chunk_size() == UINT32_MAX, "sentinel zero normalized to UINT32_MAX");

    // Audio phase: decode the trailing PCM samples
    uint8_t output[PCM_BYTES];
    size_t total_decoded = 0;
    while (pos < SENTINEL_WAV_LEN) {
        size_t consumed = 0;
        size_t decoded = 0;
        result =
            decoder.decode(SENTINEL_WAV + pos, SENTINEL_WAV_LEN - pos, output + total_decoded * 2,
                           sizeof(output) - total_decoded * 2, consumed, decoded);
        pos += consumed;
        total_decoded += decoded;
        if (result != WAV_DECODER_SUCCESS) {
            break;
        }
    }
    CHECK(total_decoded == 3, "all three PCM samples decoded (would be 0 if bug present)");
    CHECK(read_le16(output + 0) == 0, "sample 0 = 0");
    CHECK(read_le16(output + 2) == 32767, "sample 1 = +32767");
    CHECK(read_le16(output + 4) == -32768, "sample 2 = -32768");

    // With sentinel-zero, decoder must not signal end-of-stream at input exhaustion;
    // it should keep asking for more data so the caller can supply more or close.
    size_t consumed = 0;
    size_t decoded = 0;
    uint8_t dummy[2];
    result = decoder.decode(nullptr, 0, dummy, sizeof(dummy), consumed, decoded);
    CHECK(result == WAV_DECODER_NEED_MORE_DATA,
          "sentinel-zero stream stays open after input exhausted");
    return true;
}

// Regression test: the sentinel maps data_bytes_remaining_ to UINT32_MAX, and
// decode() counts it down per consumed byte, so a stream running longer than
// UINT32_MAX bytes (~4 GiB) used to falsely return END_OF_STREAM. decode() must
// replenish the countdown at the start of every audio-phase call.
static bool test_data_chunk_size_zero_counter_replenished() {
    WAVDecoder decoder;
    size_t pos = 0;

    // Header phase
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (pos < SENTINEL_WAV_LEN && result == WAV_DECODER_NEED_MORE_DATA) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(SENTINEL_WAV + pos, SENTINEL_WAV_LEN - pos, nullptr, 0, consumed,
                                decoded);
        pos += consumed;
    }
    CHECK(result == WAV_DECODER_HEADER_READY, "header ready");

    // Decode the trailing PCM bytes; the countdown decrements within the call.
    uint8_t output[PCM_BYTES];
    size_t consumed = 0;
    size_t decoded = 0;
    result = decoder.decode(SENTINEL_WAV + pos, SENTINEL_WAV_LEN - pos, output, sizeof(output),
                            consumed, decoded);
    CHECK(result == WAV_DECODER_SUCCESS, "audio decoded");
    CHECK(consumed == PCM_BYTES, "all audio bytes consumed");
    CHECK(decoder.get_bytes_remaining() == UINT32_MAX - PCM_BYTES,
          "countdown decremented within the call");

    // The next call replenishes the countdown before anything else, so the
    // cumulative decrement can never reach zero across calls.
    result = decoder.decode(nullptr, 0, output, sizeof(output), consumed, decoded);
    CHECK(result == WAV_DECODER_NEED_MORE_DATA, "stream stays open");
    CHECK(decoder.get_bytes_remaining() == UINT32_MAX, "countdown replenished on next call");
    return true;
}

// ============================================================================
// Small-buffer / whole-frame partial-output tests
//
// Partial output guarantees: the minimum output buffer is one frame
// (num_channels * bytes_per_output_sample); every call's output is a whole
// number of frames; and output is byte-identical regardless of output buffer
// size or input chunking. These cover every format across mono/stereo/multi-
// channel, output buffers of 1/7/100 frames, and input fed whole, in 37-byte
// chunks, and one byte at a time. The decoder buffers a frame split across calls
// internally, so a chunk that ends mid-frame still decodes correctly; the
// dedicated ring-wrap test below proves it does so without the caller realigning.
// ============================================================================

// Fixed scratch sizes, derived from the widest FORMAT_CASES geometry (at most 4
// channels, at most 4 bytes per sample), so the suite needs no STL containers.
static const uint32_t TEST_SAMPLE_RATE_HZ = 16000;
static const size_t FRAMES_PER_CASE = 10;       // whole frames of audio per case
static const size_t PARTIAL_WHOLE_FRAMES = 5;    // whole frames before a truncated tail
static const size_t WAV_HEADER_BYTES = 44;       // standard RIFF + fmt + data header
static const size_t FMT_CHUNK_SIZE = 16;         // standard fmt chunk body
static const size_t REVEAL_CHUNK_BYTES = 37;     // mid-size streaming granularity
static const size_t MAX_CHANNELS = 4;
static const size_t MAX_BYTES_PER_SAMPLE = 4;
static const size_t MAX_FRAME_BYTES = MAX_CHANNELS * MAX_BYTES_PER_SAMPLE;
static const size_t MAX_AUDIO_BYTES = (FRAMES_PER_CASE + 1) * MAX_FRAME_BYTES;
static const size_t MAX_WAV_BYTES = WAV_HEADER_BYTES + MAX_AUDIO_BYTES;
static const size_t MAX_OUT_FRAMES = 100;        // largest output buffer tested
static const size_t MAX_OUT_BYTES = MAX_OUT_FRAMES * MAX_FRAME_BYTES;
static const size_t MAX_RESULT_BYTES = FRAMES_PER_CASE * MAX_FRAME_BYTES;

static size_t input_bps_for(uint16_t fmt, uint16_t bits) {
    if (fmt == WAV_FORMAT_ALAW || fmt == WAV_FORMAT_MULAW) {
        return 1;
    }
    if (fmt == WAV_FORMAT_IEEE_FLOAT) {
        return 4;
    }
    return bits / 8U;  // PCM
}

static size_t output_bps_for(uint16_t fmt, uint16_t bits) {
    if (fmt == WAV_FORMAT_ALAW || fmt == WAV_FORMAT_MULAW) {
        return 2;  // decoded to 16-bit PCM
    }
    if (fmt == WAV_FORMAT_IEEE_FLOAT) {
        return 4;  // decoded to 32-bit PCM
    }
    return bits / 8U;
}

static size_t wr_u16(uint8_t* p, uint16_t x) {
    p[0] = static_cast<uint8_t>(x & 0xFF);
    p[1] = static_cast<uint8_t>((x >> 8) & 0xFF);
    return 2;
}

static size_t wr_u32(uint8_t* p, uint32_t x) {
    p[0] = static_cast<uint8_t>(x & 0xFF);
    p[1] = static_cast<uint8_t>((x >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((x >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((x >> 24) & 0xFF);
    return 4;
}

// Writes a 4-character RIFF tag (no NUL), returning its length.
static size_t wr_tag(uint8_t* p, const char* tag) {
    p[0] = static_cast<uint8_t>(tag[0]);
    p[1] = static_cast<uint8_t>(tag[1]);
    p[2] = static_cast<uint8_t>(tag[2]);
    p[3] = static_cast<uint8_t>(tag[3]);
    return 4;
}

// Build a minimal standard WAV around `audio` into out[] (>= MAX_WAV_BYTES) and
// return its length. With sentinel_size the data chunk size field is written as 0
// (the unknown-length streaming sentinel).
static size_t make_wav(uint16_t fmt, uint16_t channels, uint16_t bits, const uint8_t* audio,
                       size_t audio_len, bool sentinel_size, uint8_t* out) {
    const size_t in_bps = input_bps_for(fmt, bits);
    const uint16_t block_align = static_cast<uint16_t>(static_cast<size_t>(channels) * in_bps);
    const uint32_t byte_rate = TEST_SAMPLE_RATE_HZ * static_cast<uint32_t>(block_align);
    const uint32_t data_size = sentinel_size ? 0U : static_cast<uint32_t>(audio_len);

    size_t n = 0;
    n += wr_tag(out + n, "RIFF");
    // RIFF size covers everything after its own 8-byte tag+size: here 36 + data.
    n += wr_u32(out + n, static_cast<uint32_t>(WAV_HEADER_BYTES - 8 + audio_len));
    n += wr_tag(out + n, "WAVE");
    n += wr_tag(out + n, "fmt ");
    n += wr_u32(out + n, static_cast<uint32_t>(FMT_CHUNK_SIZE));
    n += wr_u16(out + n, fmt);
    n += wr_u16(out + n, channels);
    n += wr_u32(out + n, TEST_SAMPLE_RATE_HZ);
    n += wr_u32(out + n, byte_rate);
    n += wr_u16(out + n, block_align);
    n += wr_u16(out + n, bits);
    n += wr_tag(out + n, "data");
    n += wr_u32(out + n, data_size);
    if (audio_len > 0) {
        memcpy(out + n, audio, audio_len);
    }
    n += audio_len;
    return n;
}

// Drive decode() over `wav`: header phase, then audio. The output buffer holds
// out_frames frames. Input is revealed `reveal` bytes per step (reveal >= wav_len
// means the whole buffer at once), retaining any unconsumed remainder across
// calls (the decoder buffers split frames itself, so there usually is none).
// Appends decoded output into result[] (>= MAX_RESULT_BYTES) and returns its
// length; sets ok=false if any call broke the whole-frame, fit or bound invariant.
static size_t streamed_decode(const uint8_t* wav, size_t wav_len, uint16_t channels,
                              size_t out_bps, size_t out_frames, size_t reveal, uint8_t* result,
                              bool& ok) {
    ok = true;
    WAVDecoder dec;
    const size_t ch = channels;
    const size_t frame_out = ch * out_bps;
    const size_t out_size = out_frames * frame_out;
    uint8_t out_buf[MAX_OUT_BYTES];
    size_t result_len = 0;
    size_t pos = 0;       // bytes fully consumed
    size_t supplied = 0;  // bytes revealed so far
    bool header_ready = false;
    const size_t guard_max = wav_len * 4 + 4096;

    for (size_t guard = 0; guard < guard_max; ++guard) {
        if (supplied < wav_len) {
            supplied = (reveal >= wav_len - supplied) ? wav_len : supplied + reveal;
        }
        const size_t in_len = supplied - pos;
        size_t consumed = 0;
        size_t decoded = 0;
        WAVDecoderResult r = WAV_DECODER_NEED_MORE_DATA;
        if (in_len == 0) {
            // Nothing new to reveal: feed a null input to drain / confirm status.
            r = dec.decode(nullptr, 0, out_buf, out_size, consumed, decoded);
        } else {
            r = dec.decode(wav + pos, in_len, out_buf, out_size, consumed, decoded);
        }
        pos += consumed;

        if (r == WAV_DECODER_HEADER_READY) {
            header_ready = true;
            continue;
        }
        if (header_ready) {
            // Only SUCCESS produces output (NEED_MORE_DATA / END_OF_STREAM write
            // nothing); internal buffering means consumed need not be frame-aligned.
            if (r != WAV_DECODER_SUCCESS && decoded != 0) {
                ok = false;
                return result_len;
            }
            if (decoded > 0) {
                if (decoded % ch != 0) {  // must be a whole number of frames
                    ok = false;
                    return result_len;
                }
                if (decoded > out_frames * ch) {  // must fit the output buffer
                    ok = false;
                    return result_len;
                }
                if (result_len + decoded * out_bps > MAX_RESULT_BYTES) {  // over-production guard
                    ok = false;
                    return result_len;
                }
                memcpy(result + result_len, out_buf, decoded * out_bps);
                result_len += decoded * out_bps;
            }
        }
        if (r == WAV_DECODER_END_OF_STREAM) {
            break;
        }
        if (r < 0) {
            ok = false;
            return result_len;
        }
        // Input exhausted and no progress (e.g. a truncated final frame, or an
        // unknown-length stream that never signals END_OF_STREAM): the caller
        // stops feeding.
        if (supplied == wav_len && consumed == 0 && decoded == 0) {
            break;
        }
    }
    return result_len;
}

// The ring-buffer / wrap-around feeder. The header is parsed with an ordinary
// sliding feed; then audio is fed in fixed `chunk`-byte slices with a *genuine
// throwaway* window: the feed cursor advances by the whole slice, so anything the
// decoder leaves unconsumed is DROPPED (as a ring buffer drops a straddling
// frame's tail when it wraps). For that to reproduce the input, the decoder must
// consume every audio byte it is handed and complete split frames internally.
// out_frames is sized so output back-pressure never limits a call, so each audio
// call must report consumed == in_len; a decoder that left a sub-frame remainder
// (the regression this design prevents) both trips that check and corrupts the
// output. Returns the decoded output length; ok=false on any broken invariant.
static size_t decode_throwaway(const uint8_t* wav, size_t wav_len, uint16_t channels,
                               size_t out_bps, size_t out_frames, size_t chunk, uint8_t* result,
                               bool& ok) {
    ok = true;
    WAVDecoder dec;
    const size_t ch = channels;
    const size_t out_size = out_frames * ch * out_bps;
    uint8_t out_buf[MAX_OUT_BYTES];
    size_t result_len = 0;
    size_t pos = 0;

    // Phase 1: parse the header with a sliding feed (advance by bytes_consumed).
    WAVDecoderResult r = WAV_DECODER_NEED_MORE_DATA;
    while (pos < wav_len) {
        const size_t avail = wav_len - pos;
        const size_t in_len = chunk < avail ? chunk : avail;
        size_t consumed = 0;
        size_t decoded = 0;
        r = dec.decode(wav + pos, in_len, out_buf, out_size, consumed, decoded);
        pos += consumed;
        if (r == WAV_DECODER_HEADER_READY) {
            break;
        }
        if (r < 0) {
            ok = false;
            return result_len;
        }
    }
    if (r != WAV_DECODER_HEADER_READY) {
        ok = false;
        return result_len;
    }

    // Phase 2: audio, genuine throwaway window (advance by the whole slice).
    const size_t guard_max = wav_len * 4 + 4096;
    for (size_t guard = 0; guard < guard_max; ++guard) {
        const size_t in_len = (pos >= wav_len) ? 0 : (chunk < wav_len - pos ? chunk : wav_len - pos);
        size_t consumed = 0;
        size_t decoded = 0;
        if (in_len == 0) {
            r = dec.decode(nullptr, 0, out_buf, out_size, consumed, decoded);
        } else {
            r = dec.decode(wav + pos, in_len, out_buf, out_size, consumed, decoded);
        }
        // Ring guarantee: with output room to spare, every offered audio byte must
        // be consumed, so the dropped-tail feed below loses nothing.
        if (in_len > 0 && r != WAV_DECODER_END_OF_STREAM && consumed != in_len) {
            ok = false;
            return result_len;
        }
        pos += in_len;  // throwaway: unconsumed bytes are dropped, not re-presented

        if (decoded > 0) {
            if (decoded % ch != 0 || decoded > out_frames * ch ||
                result_len + decoded * out_bps > MAX_RESULT_BYTES) {
                ok = false;
                return result_len;
            }
            memcpy(result + result_len, out_buf, decoded * out_bps);
            result_len += decoded * out_bps;
        }
        if (r == WAV_DECODER_END_OF_STREAM) {
            break;
        }
        if (r < 0) {
            ok = false;
            return result_len;
        }
        if (in_len == 0 && consumed == 0 && decoded == 0) {
            break;  // input exhausted, nothing more to drain
        }
    }
    return result_len;
}

struct FormatCase {
    const char* name;
    uint16_t fmt;
    uint16_t channels;
    uint16_t bits;
};

static const FormatCase FORMAT_CASES[] = {
    {"pcm8_mono", WAV_FORMAT_PCM, 1, 8},       {"pcm8_stereo", WAV_FORMAT_PCM, 2, 8},
    {"pcm8_4ch", WAV_FORMAT_PCM, 4, 8},        {"pcm16_mono", WAV_FORMAT_PCM, 1, 16},
    {"pcm16_stereo", WAV_FORMAT_PCM, 2, 16},   {"pcm16_3ch", WAV_FORMAT_PCM, 3, 16},
    {"pcm24_mono", WAV_FORMAT_PCM, 1, 24},     {"pcm24_stereo", WAV_FORMAT_PCM, 2, 24},
    {"pcm32_mono", WAV_FORMAT_PCM, 1, 32},     {"pcm32_stereo", WAV_FORMAT_PCM, 2, 32},
    {"float_mono", WAV_FORMAT_IEEE_FLOAT, 1, 32},
    {"float_stereo", WAV_FORMAT_IEEE_FLOAT, 2, 32},
    {"alaw_mono", WAV_FORMAT_ALAW, 1, 8},      {"alaw_stereo", WAV_FORMAT_ALAW, 2, 8},
    {"alaw_4ch", WAV_FORMAT_ALAW, 4, 8},       {"mulaw_mono", WAV_FORMAT_MULAW, 1, 8},
    {"mulaw_stereo", WAV_FORMAT_MULAW, 2, 8},
};

// Decode `audio_frames` whole frames plus `extra_bytes` trailing bytes of a
// format, at output buffers of 1/7/100 frames and input fed whole / in 37-byte
// chunks / one byte at a time, and verify every result is byte-identical to a
// whole-buffer, whole-input reference. The reference also fixes the expected
// output length: whole_frames frames (any trailing partial frame is discarded).
static bool run_small_buffer_case(const FormatCase& tc, size_t audio_frames, size_t extra_bytes,
                                  bool sentinel) {
    const char* tag = sentinel ? " (sentinel)" : "";
    const size_t in_bps = input_bps_for(tc.fmt, tc.bits);
    const size_t out_bps = output_bps_for(tc.fmt, tc.bits);
    const size_t frame_in = static_cast<size_t>(tc.channels) * in_bps;
    const size_t audio_len = audio_frames * frame_in + extra_bytes;
    const size_t whole_frames = audio_len / frame_in;

    uint8_t audio[MAX_AUDIO_BYTES] = {};
    for (size_t i = 0; i < audio_len; ++i) {
        audio[i] = static_cast<uint8_t>(i & 0xFFU);  // deterministic
    }
    uint8_t wav[MAX_WAV_BYTES];
    const size_t wav_len = make_wav(tc.fmt, tc.channels, tc.bits, audio, audio_len, sentinel, wav);

    // Reference: one call, a buffer that holds every frame, whole input.
    uint8_t ref[MAX_RESULT_BYTES];
    bool ok = false;
    const size_t ref_len =
        streamed_decode(wav, wav_len, tc.channels, out_bps, whole_frames + 1, wav_len, ref, ok);
    if (!ok) {
        fprintf(stderr, "  FAIL: %s%s reference decode invariant\n", tc.name, tag);
        return false;
    }
    const size_t expected_len = whole_frames * static_cast<size_t>(tc.channels) * out_bps;
    if (ref_len != expected_len) {
        fprintf(stderr, "  FAIL: %s%s reference size %zu, expected %zu\n", tc.name, tag, ref_len,
                expected_len);
        return false;
    }

    const size_t caps[] = {1, 7, MAX_OUT_FRAMES};
    const size_t reveals[] = {wav_len, REVEAL_CHUNK_BYTES, 1};
    for (size_t cap : caps) {
        for (size_t reveal : reveals) {
            uint8_t cur[MAX_RESULT_BYTES];
            bool ok2 = false;
            const size_t cur_len =
                streamed_decode(wav, wav_len, tc.channels, out_bps, cap, reveal, cur, ok2);
            if (!ok2) {
                fprintf(stderr, "  FAIL: %s%s cap=%zu reveal=%zu whole-frame/fit invariant\n",
                        tc.name, tag, cap, reveal);
                return false;
            }
            if (cur_len != ref_len || memcmp(cur, ref, ref_len) != 0) {
                fprintf(stderr, "  FAIL: %s%s cap=%zu reveal=%zu output differs from reference\n",
                        tc.name, tag, cap, reveal);
                return false;
            }
        }
    }
    return true;
}

static bool test_small_buffer_all_formats() {
    for (const auto& tc : FORMAT_CASES) {
        // FRAMES_PER_CASE whole frames: exceeds the 1- and 7-frame buffers,
        // exercising multi-call drains, and fits within the 100-frame buffer.
        if (!run_small_buffer_case(tc, FRAMES_PER_CASE, 0, /*sentinel=*/false)) {
            return false;
        }
    }
    return true;
}

// Data that ends partway through a frame: the trailing partial frame is
// truncated (never output), for every output size and chunking.
static bool test_small_buffer_partial_final_frame() {
    for (const auto& tc : FORMAT_CASES) {
        const size_t frame_in = static_cast<size_t>(tc.channels) * input_bps_for(tc.fmt, tc.bits);
        if (frame_in == 1) {
            continue;  // a 1-byte frame cannot end partway through
        }
        // A partial frame one byte short of complete follows the whole frames.
        if (!run_small_buffer_case(tc, PARTIAL_WHOLE_FRAMES, frame_in - 1, /*sentinel=*/false)) {
            return false;
        }
    }
    return true;
}

// Unknown-length data chunk (size field 0, normalized to UINT32_MAX): output
// must be the same whole frames as a known-length decode of the same audio.
static bool test_small_buffer_unknown_length() {
    for (const auto& tc : FORMAT_CASES) {
        if (!run_small_buffer_case(tc, FRAMES_PER_CASE, 0, /*sentinel=*/true)) {
            return false;
        }
    }
    return true;
}

// An output buffer smaller than one frame is rejected (consuming nothing),
// while a buffer of exactly one frame decodes exactly one frame. Guards against
// a regression to the old one-sample minimum, which would silently return
// NEED_MORE_DATA on a sub-frame buffer and spin a per-sample-sized caller.
static bool test_output_too_small_rejects_below_one_frame() {
    const uint16_t channels = 2;        // stereo 16-bit: one frame is 4 output bytes
    const size_t frame_bytes = 4;
    uint8_t audio[8];                   // two frames
    for (size_t i = 0; i < sizeof(audio); ++i) {
        audio[i] = static_cast<uint8_t>(i & 0xFFU);
    }
    uint8_t wav[MAX_WAV_BYTES];
    const size_t wav_len = make_wav(WAV_FORMAT_PCM, channels, 16, audio, sizeof(audio), false, wav);

    WAVDecoder decoder;
    size_t pos = 0;
    WAVDecoderResult result = WAV_DECODER_NEED_MORE_DATA;
    while (pos < wav_len && result == WAV_DECODER_NEED_MORE_DATA) {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(wav + pos, wav_len - pos, nullptr, 0, consumed, decoded);
        pos += consumed;
    }
    CHECK(result == WAV_DECODER_HEADER_READY, "header ready");

    uint8_t output[8];
    // Buffers of 1..3 bytes are below one 4-byte frame: rejected, nothing consumed.
    for (size_t too_small = 1; too_small < frame_bytes; ++too_small) {
        size_t consumed = 1;  // poison: must be overwritten with 0
        size_t decoded = 1;
        result = decoder.decode(wav + pos, wav_len - pos, output, too_small, consumed, decoded);
        CHECK(result == WAV_DECODER_WARNING_OUTPUT_TOO_SMALL, "sub-frame buffer rejected");
        CHECK(consumed == 0, "sub-frame buffer consumes nothing");
        CHECK(decoded == 0, "sub-frame buffer decodes nothing");
    }
    // A null output buffer is rejected the same way.
    {
        size_t consumed = 1;
        size_t decoded = 1;
        result = decoder.decode(wav + pos, wav_len - pos, nullptr, frame_bytes, consumed, decoded);
        CHECK(result == WAV_DECODER_WARNING_OUTPUT_TOO_SMALL, "null output rejected");
        CHECK(consumed == 0, "null output consumes nothing");
        CHECK(decoded == 0, "null output decodes nothing");
    }
    // Exactly one frame of room decodes exactly one frame.
    {
        size_t consumed = 0;
        size_t decoded = 0;
        result = decoder.decode(wav + pos, wav_len - pos, output, frame_bytes, consumed, decoded);
        CHECK(result == WAV_DECODER_SUCCESS, "one-frame buffer decodes");
        CHECK(decoded == channels, "exactly one frame decoded");
        CHECK(consumed == frame_bytes, "one frame of input consumed");
    }
    return true;
}

// Ring-buffer / wrap-around feeding: fixed, deliberately non-frame-aligned
// chunks fed with a throwaway window (advance by bytes_consumed, never
// re-present). Uses formats whose frame exceeds four bytes, so completing a
// split frame requires the internal frame buffer, not just the old sample
// accumulator. Output must match a whole-buffer reference.
static bool test_chunked_throwaway_window() {
    static const FormatCase CASES[] = {
        {"pcm16_3ch", WAV_FORMAT_PCM, 3, 16},        // 6-byte frame
        {"pcm24_stereo", WAV_FORMAT_PCM, 2, 24},     // 6-byte frame
        {"pcm32_stereo", WAV_FORMAT_PCM, 2, 32},     // 8-byte frame
        {"float_stereo", WAV_FORMAT_IEEE_FLOAT, 2, 32},  // 8-byte input frame
    };
    const size_t chunks[] = {1, 3, 5, 7};  // none a multiple of any frame size here
    for (const auto& tc : CASES) {
        const size_t in_bps = input_bps_for(tc.fmt, tc.bits);
        const size_t out_bps = output_bps_for(tc.fmt, tc.bits);
        const size_t frame_in = static_cast<size_t>(tc.channels) * in_bps;
        const size_t audio_len = FRAMES_PER_CASE * frame_in;

        uint8_t audio[MAX_AUDIO_BYTES] = {};
        for (size_t i = 0; i < audio_len; ++i) {
            audio[i] = static_cast<uint8_t>(i & 0xFFU);
        }
        uint8_t wav[MAX_WAV_BYTES];
        const size_t wav_len = make_wav(tc.fmt, tc.channels, tc.bits, audio, audio_len, false, wav);

        uint8_t ref[MAX_RESULT_BYTES];
        bool ok = false;
        const size_t ref_len = streamed_decode(wav, wav_len, tc.channels, out_bps,
                                               FRAMES_PER_CASE + 1, wav_len, ref, ok);
        if (!ok || ref_len != FRAMES_PER_CASE * static_cast<size_t>(tc.channels) * out_bps) {
            fprintf(stderr, "  FAIL: %s reference\n", tc.name);
            return false;
        }
        for (size_t chunk : chunks) {
            uint8_t cur[MAX_RESULT_BYTES];
            bool ok2 = false;
            const size_t cur_len =
                decode_throwaway(wav, wav_len, tc.channels, out_bps, 7, chunk, cur, ok2);
            if (!ok2 || cur_len != ref_len || memcmp(cur, ref, ref_len) != 0) {
                fprintf(stderr, "  FAIL: %s chunk=%zu throwaway output differs\n", tc.name, chunk);
                return false;
            }
        }
    }
    return true;
}

// The channel count is capped (the partial-frame buffer is a fixed size): a
// stream above the cap is rejected at the header, one at the cap is accepted.
static bool test_channel_cap() {
    const uint16_t at_cap = 32;
    const uint16_t over_cap = 33;
    uint8_t wav[MAX_WAV_BYTES];

    size_t len = make_wav(WAV_FORMAT_PCM, over_cap, 16, nullptr, 0, false, wav);
    WAVDecoder over;
    CHECK(decode_header(over, wav, len) == WAV_DECODER_ERROR_UNSUPPORTED, "over-cap rejected");
    CHECK(!over.is_header_ready(), "over-cap leaves header not ready");

    len = make_wav(WAV_FORMAT_PCM, at_cap, 16, nullptr, 0, false, wav);
    WAVDecoder at;
    CHECK(decode_header(at, wav, len) == WAV_DECODER_HEADER_READY, "at-cap accepted");
    CHECK(at.get_channels() == at_cap, "at-cap channel count");
    return true;
}

// ============================================================================
// main
// ============================================================================

int main() {
    printf("=== Header tests ===\n");
    RUN_TEST(test_pcm_16bit_mono_16000hz);
    RUN_TEST(test_pcm_16bit_stereo_44100hz);
    RUN_TEST(test_pcm_32bit_mono_48000hz);
    RUN_TEST(test_float_32bit_stereo_48000hz);
    RUN_TEST(test_alaw_8bit_mono_8000hz);
    RUN_TEST(test_mulaw_8bit_mono_8000hz);
    RUN_TEST(test_unknown_chunk_before_fmt);
    RUN_TEST(test_unknown_chunk_after_fmt);
    RUN_TEST(test_extensible_pcm_24bit);
    RUN_TEST(test_extensible_float_32bit);
    RUN_TEST(test_fmt_size_18);

    printf("\n=== Error tests ===\n");
    RUN_TEST(test_error_no_riff);
    RUN_TEST(test_error_no_wave);
    RUN_TEST(test_error_fmt_too_small);
    RUN_TEST(test_error_extensible_too_small);

    printf("\n=== Decode tests ===\n");
    RUN_TEST(test_decode_pcm_8bit);
    RUN_TEST(test_decode_pcm_16bit);
    RUN_TEST(test_decode_pcm_24bit);
    RUN_TEST(test_decode_alaw);
    RUN_TEST(test_decode_mulaw);
    RUN_TEST(test_decode_float);
    RUN_TEST(test_decode_end_of_stream);
    RUN_TEST(test_decode_streaming);
    RUN_TEST(test_decode_streaming_8bit);

    printf("\n=== Streaming header tests ===\n");
    RUN_TEST(test_streaming_byte_by_byte);
    RUN_TEST(test_streaming_two_bytes);
    RUN_TEST(test_streaming_three_bytes);
    RUN_TEST(test_streaming_five_bytes);

    printf("\n=== Other tests ===\n");
    RUN_TEST(test_reset);
    RUN_TEST(test_incomplete_data);
    RUN_TEST(test_data_chunk_size_zero_streams);
    RUN_TEST(test_data_chunk_size_zero_counter_replenished);

    printf("\n=== Small-buffer / whole-frame tests ===\n");
    RUN_TEST(test_small_buffer_all_formats);
    RUN_TEST(test_small_buffer_partial_final_frame);
    RUN_TEST(test_small_buffer_unknown_length);
    RUN_TEST(test_output_too_small_rejects_below_one_frame);
    RUN_TEST(test_chunked_throwaway_window);
    RUN_TEST(test_channel_cap);

    printf("\n%d/%d tests passed\n", tests_passed, tests_run);
    return tests_passed == tests_run ? EXIT_SUCCESS : EXIT_FAILURE;
}
