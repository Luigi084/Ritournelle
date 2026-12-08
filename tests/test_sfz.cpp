// sfizz, built from third_party/sfizz (cmake/Sfizz.cmake), from a C++20 program as Ritournelle is: an instrument
// made of one sample written here, played and rendered off line as the engine and the exporter will do it.
#include <sfizz.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

static int checks = 0, failures = 0;
#define CHECK(c)                                                                \
    do {                                                                        \
        ++checks;                                                               \
        if (!(c)) {                                                             \
            ++failures;                                                         \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);            \
        }                                                                       \
    } while (0)

namespace {

const double kPi = 3.14159265358979323846;

// A mono 16-bit WAV file: a sine wave of FREQ Hz, SECONDS long, at RATE.
void writeWav(const std::filesystem::path& path, int rate, double freq, double seconds) {
    const uint32_t frames = static_cast<uint32_t>(rate * seconds);
    std::ofstream f(path, std::ios::binary);
    const auto u32 = [&f](uint32_t v) { f.put(char(v)).put(char(v >> 8)).put(char(v >> 16)).put(char(v >> 24)); };
    const auto u16 = [&f](uint16_t v) { f.put(char(v)).put(char(v >> 8)); };
    f.write("RIFF", 4);
    u32(36 + frames * 2);
    f.write("WAVEfmt ", 8);
    u32(16);
    u16(1);   // PCM
    u16(1);   // mono
    u32(static_cast<uint32_t>(rate));
    u32(static_cast<uint32_t>(rate) * 2);
    u16(2);
    u16(16);
    f.write("data", 4);
    u32(frames * 2);
    for (uint32_t i = 0; i < frames; ++i)
        u16(static_cast<uint16_t>(static_cast<int16_t>(std::lround(16000 * std::sin(2 * kPi * freq * i / rate)))));
}

// The frequency of a signal, from its rising zero crossings.
double frequency(const std::vector<float>& x, int rate) {
    long first = -1, last = -1, n = 0;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0) {
            if (first < 0) first = static_cast<long>(i);
            last = static_cast<long>(i);
            ++n;
        }
    return n > 1 ? (n - 1) * double(rate) / double(last - first) : 0;
}

struct Rendered {
    std::vector<float> left, right;
};

Rendered render(sfz::Sfizz& s, int frames, int block) {
    Rendered r;
    r.left.assign(static_cast<size_t>(frames), 0.f);
    r.right.assign(static_cast<size_t>(frames), 0.f);
    for (int f = 0; f < frames; f += block) {
        const int n = std::min(block, frames - f);
        float* b[2] = {r.left.data() + f, r.right.data() + f};
        s.renderBlock(b, static_cast<size_t>(n));
    }
    return r;
}

float peak(const std::vector<float>& x) {
    float p = 0;
    for (float v : x) p = std::max(p, std::fabs(v));
    return p;
}

}  // namespace

int main() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ritournelle-test-sfz";
    std::filesystem::create_directories(dir);
    // The sample at 48 kHz, played at 44.1 kHz: sfizz converts the rate.
    writeWav(dir / "a440.wav", 48000, 440.0, 2.0);
    const std::string sfz = "<region> sample=a440.wav pitch_keycenter=69 lokey=0 hikey=127 ampeg_release=0.05\n";

    const int rate = 44100, block = 256;
    sfz::Sfizz s;
    s.setSampleRate(rate);
    s.setSamplesPerBlock(block);
    s.enableFreeWheeling();   // off line: every sample read before it is needed
    CHECK(s.loadSfzString((dir / "test.sfz").string(), sfz));
    CHECK(s.getNumRegions() == 1);

    // Each note at its pitch (the sample is A 440), then gone once released.
    for (int note : {69, 81, 57, 76}) {
        s.noteOn(10, note, 100);
        const Rendered r = render(s, rate / 2, block);
        const std::vector<float> mid(r.left.begin() + 2000, r.left.end() - 2000);
        const double want = 440.0 * std::pow(2.0, (note - 69) / 12.0);
        const double got = frequency(mid, rate);
        std::printf("note %d: %.2f Hz (want %.2f), peak %.3f\n", note, got, want, peak(mid));
        CHECK(std::fabs(got - want) < want * 0.002);
        CHECK(peak(mid) > 0.02f && peak(mid) < 1.0f);
        CHECK(s.getNumActiveVoices() == 1);
        s.noteOff(0, note, 0);
        render(s, rate / 4, block);
        CHECK(s.getNumActiveVoices() == 0);
    }

    // A note started inside a block (delay): silent before it, sounding after.
    {
        s.noteOn(100, 69, 127);
        const Rendered r = render(s, block, block);
        float before = 0;
        for (int i = 0; i < 100; ++i) before = std::max(before, std::fabs(r.left[static_cast<size_t>(i)]));
        CHECK(before == 0.f);
        CHECK(peak(r.left) > 0.f);
        s.allSoundOff();
        render(s, block, block);
        CHECK(s.getNumActiveVoices() == 0);
    }

    // A sample that is not there: the instrument still loads, and plays nothing.
    {
        sfz::Sfizz m;
        m.setSampleRate(rate);
        m.setSamplesPerBlock(block);
        m.enableFreeWheeling();
        m.loadSfzString((dir / "missing.sfz").string(), "<region> sample=nothing-here.wav\n");
        m.noteOn(0, 60, 100);
        CHECK(peak(render(m, 4096, block).left) == 0.f);
    }

    std::filesystem::remove_all(dir);
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
