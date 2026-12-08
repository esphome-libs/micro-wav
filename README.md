# microWAV - Streaming WAV Decoder

[![CI](https://github.com/esphome-libs/micro-wav/actions/workflows/ci.yml/badge.svg)](https://github.com/esphome-libs/micro-wav/actions/workflows/ci.yml)
[![Component Registry](https://components.espressif.com/components/esphome/micro-wav/badge.svg)](https://components.espressif.com/components/esphome/micro-wav)

Streaming WAV parser and decoder for embedded devices. Extracts audio from WAV containers byte-by-byte with a 4-byte internal accumulator. No external buffering required.

[![A project from the Open Home Foundation](https://www.openhomefoundation.org/badges/ohf-project.png)](https://www.openhomefoundation.org/)

## Features

- **Wide format support**: PCM (8/16/24/32-bit), G.711 A-law/mu-law, and IEEE float 32-bit
- **Byte-by-byte streaming**: Feed data in any chunk size
- **Whole-frame partial output**: Fills any output buffer of one frame or more; every call writes a whole number of frames
- **Single API**: One `decode()` call for both header parsing and audio decoding
- **Chunk-aware**: Automatically skips unknown chunks (LIST, INFO, etc.)
- **Extensible headers**: Handles standard and extended fmt chunks (WAVE_FORMAT_EXTENSIBLE)
- **No dynamic allocation**: Zero heap usage

## Usage Example

### ESP-IDF Component Manager

```yaml
dependencies:
  esphome/micro-wav: "*"
```

### PlatformIO

```ini
lib_deps = https://github.com/esphome-libs/micro-wav.git
```

### CMake Subdirectory

```cmake
add_subdirectory(micro-wav)
target_link_libraries(your_target PRIVATE micro_wav)
```

### Decoding

```cpp
#include "micro_wav/wav_decoder.h"

micro_wav::WAVDecoder decoder;
uint8_t input[512];
uint8_t output[1024];

// Feed chunks as they arrive from a file, socket, ring buffer, etc.
for (;;) {
    size_t got = read_chunk(input, sizeof(input));  // 0 at end of input
    size_t len = got;
    const uint8_t* p = input;
    bool done = false;

    // A frame split across chunks is buffered internally, so just advance by
    // bytes_consumed; nothing needs to be carried over between reads.
    for (;;) {
        size_t bytes_consumed = 0;
        size_t samples_decoded = 0;
        auto result = decoder.decode(len ? p : nullptr, len, output, sizeof(output),
                                     bytes_consumed, samples_decoded);
        p += bytes_consumed;
        len -= bytes_consumed;

        if (result == micro_wav::WAV_DECODER_HEADER_READY) {
            // Header parsed, stream info now available.
            uint32_t rate = decoder.get_sample_rate();
            uint16_t channels = decoder.get_channels();
            uint16_t bps = decoder.get_bits_per_sample();
            continue;  // the same chunk now holds audio
        } else if (result == micro_wav::WAV_DECODER_SUCCESS) {
            // output holds samples_decoded samples: always a whole number of frames.
            process_audio(output, samples_decoded);
            continue;
        } else if (result == micro_wav::WAV_DECODER_NEED_MORE_DATA) {
            break;  // chunk drained; read the next one
        } else {    // END_OF_STREAM or an error: stop (advance by bytes_consumed as usual)
            if (result < 0) {
                handle_error(result);
            }
            done = true;
            break;
        }
    }
    if (done || got == 0) {
        break;  // finished, errored, or input is exhausted
    }
}
```

The output buffer must hold at least one frame
(`get_channels() * get_bytes_per_output_sample()` bytes); a smaller buffer
returns `WAV_DECODER_WARNING_OUTPUT_TOO_SMALL` and consumes nothing. Each call
writes a whole number of frames (as many as the input, the output buffer and
the remaining data allow), so output is never split mid-frame. Input may be fed
in any chunk size, down to one byte: when a chunk ends partway through a frame
the leftover bytes are buffered internally and the frame is completed on a later
call, so the caller only advances by `bytes_consumed` and never has to realign a
frame that straddles a chunk (for example at the wrap of a ring buffer). Because
that internal buffer is a fixed size, streams with more than 32 channels are
rejected with `WAV_DECODER_ERROR_UNSUPPORTED` when the header completes. Stop on
a negative result, advancing by `bytes_consumed` first as on any call (a rejected
header still reports the bytes it read); only
`WAV_DECODER_WARNING_OUTPUT_TOO_SMALL` consumes nothing, so a loop that retries it
without a larger buffer would spin. A trailing partial frame at the end of the
data chunk is discarded.

## API Reference

### Methods

| Method | Description |
| --- | --- |
| `decode(input, input_len, output, output_size, bytes_consumed, samples_decoded)` | Feed input bytes; parses header or decodes audio samples |
| `reset()` | Reset decoder to initial state for a new stream |
| `get_sample_rate()` | Sample rate in Hz |
| `get_channels()` | Number of audio channels |
| `get_bits_per_sample()` | Output bit depth per sample |
| `get_audio_format()` | Audio format tag (`WAVAudioFormat`) |
| `get_data_chunk_size()` | Size of the data chunk in bytes |
| `get_bytes_per_output_sample()` | Bytes per decoded output sample |
| `get_bytes_remaining()` | Audio data bytes remaining to decode |
| `is_header_ready()` | Whether header parsing is complete |

### Result Codes

`decode()` returns `WAVDecoderResult`: non-negative values indicate success/informational states, negative values indicate errors or warnings.

| Value | Description |
| --- | --- |
| `WAV_DECODER_SUCCESS` | Samples decoded (check `samples_decoded`) |
| `WAV_DECODER_HEADER_READY` | Header fully parsed; stream info available |
| `WAV_DECODER_END_OF_STREAM` | All data chunk bytes consumed |
| `WAV_DECODER_NEED_MORE_DATA` | More bytes needed; call `decode()` again with additional data |
| `WAV_DECODER_WARNING_OUTPUT_TOO_SMALL` | Output buffer is null or too small for one frame |
| `WAV_DECODER_WARNING_INVALID_INPUT` | Input pointer is null but input length is non-zero |
| `WAV_DECODER_ERROR_UNSUPPORTED` | Format, bit depth, or channel count not supported; e.g., 64-bit float, unknown codec, more than 32 channels |
| `WAV_DECODER_ERROR_FAILED` | Generic decode failure; e.g., malformed chunk |
| `WAV_DECODER_ERROR_NO_WAVE` | RIFF container found but missing WAVE identifier |
| `WAV_DECODER_ERROR_NO_RIFF` | Input does not start with a RIFF tag |

### Audio Formats

`get_audio_format()` returns `WAVAudioFormat` after the header is parsed. Unrecognized tags return `WAV_FORMAT_UNKNOWN`.

| Value | Description |
| --- | --- |
| `WAV_FORMAT_PCM` | Uncompressed integer PCM |
| `WAV_FORMAT_IEEE_FLOAT` | IEEE 754 floating-point |
| `WAV_FORMAT_ALAW` | A-law companded |
| `WAV_FORMAT_MULAW` | mu-law companded |
| `WAV_FORMAT_UNKNOWN` | Unrecognized format tag |

## Testing

The decoder is covered by a ctest suite (`tests/`) that runs hand-constructed WAV fixtures through `decode()` and checks the output against expected values: header parsing for PCM (8/16/24/32-bit), G.711 A-law/mu-law, IEEE float 32-bit, and `WAVE_FORMAT_EXTENSIBLE` headers; unknown-chunk skipping before and after the fmt chunk; error paths (missing RIFF, missing WAVE, undersized fmt chunk); decode accuracy per format; chunked streaming at adversarial chunk sizes (byte-by-byte through five bytes); whole-frame partial output across every format and channel count at output buffers of one, seven, and one hundred frames (verified byte-identical to a whole-buffer decode), including a truncated final frame; reset and reuse; and the zero-length `data` chunk streaming sentinel.

```bash
cmake -B build -DENABLE_TESTS=ON -DENABLE_SANITIZERS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Fixtures are hand-constructed WAV headers in `tests/wav_test_data.h`, validated against `sox`/`soxi`; rebuild the validation writer with `-DBUILD_TEST_WAV_WRITER=ON` to regenerate the files for re-checking. Add `-DENABLE_WERROR=ON` to the cmake command to treat warnings as errors (off by default). A libFuzzer harness lives in [tests/fuzz/](tests/fuzz/) and drives `decode()` with mutated WAV bytes under AddressSanitizer and UBSan, asserting structural invariants (bounded output writes, consistent reported geometry) on every call; see its README for build and run instructions.

## Known Limitations

- IEEE float decoding assumes the host platform uses little-endian IEEE 754 floats. This is true for all common targets (`ESP32`, `x86`, `ARM Cortex`) but will produce incorrect results on big-endian platforms.
- Up to 32 channels. A frame split across calls is completed in a fixed-size internal buffer, so streams with more than 32 channels are rejected with `WAV_DECODER_ERROR_UNSUPPORTED`.

## License

Apache 2.0

## Links

- [Wave File Specifications](https://www.mmsp.ece.mcgill.ca/Documents/AudioFormats/WAVE/WAVE.html) - McGill University WAV format reference
- [wav-decoder](https://github.com/synesthesiam/wav-decoder) - WAV decoder by Mike Hansen
