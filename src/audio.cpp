#include "audio.h"

// Windows : <windows.h> (inclus par miniaudio) definit des macros `min` et `max` qui cassent std::min / std::max.
// NOMINMAX les desactive ; et partout ici on ecrit (std::max)(...) : avec les parentheses, meme une macro ne s'applique pas.
#if defined(_WIN32) && !defined(NOMINMAX)
#   define NOMINMAX
#endif
#define MINIAUDIO_IMPLEMENTATION
// Les avertissements du code de miniaudio ne nous concernent pas : on les coupe le temps de l'inclusion.
#if defined(_MSC_VER)
#   pragma warning(push, 0)
#elif defined(__GNUC__) || defined(__clang__)
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wunused-function"
#   pragma GCC diagnostic ignored "-Wunused-parameter"
#   pragma GCC diagnostic ignored "-Wsign-compare"
#   pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#   pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#   pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#   pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#   pragma GCC diagnostic ignored "-Wcast-function-type"
#   pragma GCC diagnostic ignored "-Wdeprecated-copy"
#   pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
#include <miniaudio.h>
#if defined(_MSC_VER)
#   pragma warning(pop)
#elif defined(__GNUC__) || defined(__clang__)
#   pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kSampleRate = 44100;
constexpr float    kPi         = 3.14159265358979f;

const char* const kSoundNames[static_cast<int>(Sound::Count)] = {"shot", "impact", "break", "step", "land"};
constexpr int     kVoicesPerSound[static_cast<int>(Sound::Count)] = {6, 12, 6, 4, 4};

// ------------------------------------------------------------------ Sons generes par le code
struct Noise { // bruit blanc reproductible (xorshift) : les sons sont identiques a chaque lancement
    uint32_t s = 0x1234abcdu;
    float next() {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return static_cast<float>(s & 0xFFFFFF) / static_cast<float>(0x7FFFFF) - 1.0f; // -1..1
    }
};

void normalize(std::vector<float>& pcm, float peak) {
    float mx = 0.0f;
    for (float v : pcm) mx = (std::max)(mx, std::fabs(v));
    if (mx > 0.0f) for (float& v : pcm) v *= peak / mx;
}

// Corps grave dont la hauteur chute : la "claque" d'un impact ou d'un tir.
float thump(float t, float f0, float f1, float fallTime, float decay, float& phase) {
    const float f = f1 + (f0 - f1) * std::exp(-t / fallTime);
    phase += 2.0f * kPi * f / static_cast<float>(kSampleRate);
    return std::sin(phase) * std::exp(-t / decay);
}

std::vector<float> makeShot() {
    std::vector<float> pcm(static_cast<size_t>(0.40f * kSampleRate));
    Noise n; float lp = 0.0f, phase = 0.0f;
    for (size_t i = 0; i < pcm.size(); ++i) {
        const float t = static_cast<float>(i) / kSampleRate;
        const float white = n.next();
        lp += (white - lp) * 0.30f;                                         // bruit un peu adouci
        const float body  = lp * std::exp(-t / 0.07f) * 0.9f;               // souffle
        const float crack = white * std::exp(-t / 0.004f) * 0.7f;           // claquement sec du depart
        const float boom  = thump(t, 190.0f, 48.0f, 0.05f, 0.14f, phase);  // grave
        pcm[i] = std::tanh(1.3f * (body + crack + boom));
    }
    normalize(pcm, 0.85f);
    return pcm;
}

std::vector<float> makeImpact(float f0, float f1, float length, float noiseAmount) {
    std::vector<float> pcm(static_cast<size_t>(length * kSampleRate));
    Noise n; n.s = 0x9e3779b9u; float lp = 0.0f, phase = 0.0f;
    for (size_t i = 0; i < pcm.size(); ++i) {
        const float t = static_cast<float>(i) / kSampleRate;
        lp += (n.next() - lp) * 0.12f;
        pcm[i] = thump(t, f0, f1, 0.04f, 0.07f, phase) + lp * std::exp(-t / 0.03f) * noiseAmount;
    }
    normalize(pcm, 0.8f);
    return pcm;
}

std::vector<float> makeBreak() { // objet detruit : craquements successifs et grondement
    std::vector<float> pcm(static_cast<size_t>(0.65f * kSampleRate));
    Noise n; n.s = 0x7f4a7c15u; float lp = 0.0f, phase = 0.0f, gate = 1.0f;
    for (size_t i = 0; i < pcm.size(); ++i) {
        const float t = static_cast<float>(i) / kSampleRate;
        if (i % 600 == 0) gate = 0.25f + 0.75f * std::fabs(n.next());       // un "craquement" toutes les ~14 ms
        lp += (n.next() - lp) * 0.35f;
        pcm[i] = lp * gate * std::exp(-t / 0.20f) + thump(t, 90.0f, 40.0f, 0.1f, 0.25f, phase) * 0.8f;
    }
    normalize(pcm, 0.85f);
    return pcm;
}

std::vector<float> makeFootstep() {
    std::vector<float> pcm(static_cast<size_t>(0.16f * kSampleRate));
    Noise n; n.s = 0x51ed270bu; float lp = 0.0f;
    for (size_t i = 0; i < pcm.size(); ++i) {
        const float t = static_cast<float>(i) / kSampleRate;
        lp += (n.next() - lp) * 0.18f;
        pcm[i] = lp * std::exp(-t / 0.03f) * 0.7f + std::sin(2.0f * kPi * 85.0f * t) * std::exp(-t / 0.045f) * 0.6f;
    }
    normalize(pcm, 0.6f);
    return pcm;
}

std::vector<float> makeSound(Sound id) {
    switch (id) {
    case Sound::Shot:     return makeShot();
    case Sound::Impact:   return makeImpact(120.0f, 60.0f, 0.24f, 0.55f);
    case Sound::Break:    return makeBreak();
    case Sound::Footstep: return makeFootstep();
    case Sound::Land:     return makeImpact(85.0f, 42.0f, 0.30f, 0.35f);
    default:              return {};
    }
}

// Charge `assets/sounds/<nom>.wav` s'il existe (converti en mono, flottant) ; sinon laisse `pcm` vide.
bool loadFile(const std::string& path, std::vector<float>& pcm, uint32_t& sampleRate) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, 0);
    ma_uint64 frames = 0; void* data = nullptr;
    if (ma_decode_file(path.c_str(), &cfg, &frames, &data) != MA_SUCCESS || !data || frames == 0) return false;
    pcm.assign(static_cast<const float*>(data), static_cast<const float*>(data) + frames);
    ma_free(data, nullptr);
    sampleRate = cfg.sampleRate ? cfg.sampleRate : kSampleRate;
    return true;
}

// Notre monde est en repere main gauche (+Z devant) ; miniaudio est en main droite (-Z devant) : on inverse Z,
// sinon la gauche et la droite seraient inversees.
void toAudioSpace(const float in[3], float out[3]) { out[0] = in[0]; out[1] = in[1]; out[2] = -in[2]; }

} // namespace

struct Audio::Impl {
    struct Voice {
        ma_audio_buffer buffer;  // chaque voix a sa propre tete de lecture sur les memes donnees
        ma_sound        sound;
    };
    struct SoundData {
        std::vector<float>                 pcm;
        uint32_t                           sampleRate = kSampleRate;
        std::vector<std::unique_ptr<Voice>> voices;
        size_t                             next = 0; // prochaine voix a couper quand toutes sont occupees
    };

    ma_engine  engine{};
    bool       ready = false;
    SoundData  sounds[static_cast<int>(Sound::Count)];

    Voice* pickVoice(SoundData& sd) {
        for (auto& v : sd.voices)
            if (!ma_sound_is_playing(&v->sound) || ma_sound_at_end(&v->sound)) return v.get();
        Voice* v = sd.voices[sd.next++ % sd.voices.size()].get(); // tout est occupe : on coupe la plus ancienne
        ma_sound_stop(&v->sound);
        return v;
    }

    void trigger(Sound id, const float* position, float volume, float pitch) {
        if (!ready) return;
        SoundData& sd = sounds[static_cast<int>(id)];
        if (sd.voices.empty()) return;
        Voice* v = pickVoice(sd);
        // Remise a zero de la voix : sans stop(), une voix qui a fini de jouer reste "demarree" pour miniaudio et
        // start() ne ferait rien (le son rejoue en silence).
        ma_sound_stop(&v->sound);
        ma_sound_seek_to_pcm_frame(&v->sound, 0);
        ma_sound_set_volume(&v->sound, (std::max)(0.0f, volume));
        ma_sound_set_pitch(&v->sound, (std::max)(0.1f, pitch));
        if (position) {
            float p[3]; toAudioSpace(position, p);
            ma_sound_set_spatialization_enabled(&v->sound, MA_TRUE);
            ma_sound_set_position(&v->sound, p[0], p[1], p[2]);
        } else {
            ma_sound_set_spatialization_enabled(&v->sound, MA_FALSE);
        }
        ma_sound_start(&v->sound);
    }
};

Audio::Audio()  = default;
Audio::~Audio() { shutdown(); }

bool Audio::init(bool useDevice) {
    if (m_impl) return m_impl->ready;
    m_impl = std::make_unique<Impl>();

    ma_engine_config cfg = ma_engine_config_init();
    // Par defaut, miniaudio lisse le volume et le panoramique sur 8 ms : quand une voix est rejouee a un autre endroit,
    // le debut du son (le plus fort) serait donc entendu a l'ancienne position. On reduit a ~0,7 ms.
    cfg.gainSmoothTimeInFrames = 32;
    if (!useDevice) { cfg.noDevice = MA_TRUE; cfg.channels = 2; cfg.sampleRate = kSampleRate; }
    if (ma_engine_init(&cfg, &m_impl->engine) != MA_SUCCESS) {
        std::fprintf(stderr, "Audio : aucun peripherique de sortie, le jeu continue sans son\n");
        m_impl.reset();
        return false;
    }

    for (int i = 0; i < static_cast<int>(Sound::Count); ++i) {
        Impl::SoundData& sd = m_impl->sounds[i];
        if (!loadFile(std::string("assets/sounds/") + kSoundNames[i] + ".wav", sd.pcm, sd.sampleRate)) {
            sd.pcm = makeSound(static_cast<Sound>(i));
            sd.sampleRate = kSampleRate;
        }
        for (int k = 0; k < kVoicesPerSound[i]; ++k) {
            auto voice = std::make_unique<Impl::Voice>();
            ma_audio_buffer_config bc = ma_audio_buffer_config_init(ma_format_f32, 1, sd.pcm.size(), sd.pcm.data(), nullptr);
            bc.sampleRate = sd.sampleRate;
            if (ma_audio_buffer_init(&bc, &voice->buffer) != MA_SUCCESS) continue;
            if (ma_sound_init_from_data_source(&m_impl->engine, &voice->buffer, 0, nullptr, &voice->sound) != MA_SUCCESS) {
                ma_audio_buffer_uninit(&voice->buffer);
                continue;
            }
            ma_sound_set_attenuation_model(&voice->sound, ma_attenuation_model_inverse);
            ma_sound_set_min_distance(&voice->sound, 1.0f);   // plein volume a moins de 1 m
            ma_sound_set_max_distance(&voice->sound, 80.0f);
            ma_sound_set_rolloff(&voice->sound, 1.0f);
            ma_sound_set_doppler_factor(&voice->sound, 0.0f); // pas d'effet Doppler
            sd.voices.push_back(std::move(voice));
        }
    }
    m_impl->ready = true;
    return true;
}

void Audio::shutdown() {
    if (!m_impl) return;
    if (m_impl->ready) {
        for (auto& sd : m_impl->sounds) {
            for (auto& v : sd.voices) {
                ma_sound_uninit(&v->sound);
                ma_audio_buffer_uninit(&v->buffer);
            }
            sd.voices.clear();
        }
        ma_engine_uninit(&m_impl->engine);
    }
    m_impl.reset();
}

bool Audio::initialized() const { return m_impl && m_impl->ready; }

void Audio::setListener(const float position[3], const float forward[3]) {
    if (!initialized()) return;
    float p[3], f[3];
    toAudioSpace(position, p);
    toAudioSpace(forward, f);
    ma_engine_listener_set_position(&m_impl->engine, 0, p[0], p[1], p[2]);
    ma_engine_listener_set_direction(&m_impl->engine, 0, f[0], f[1], f[2]);
    ma_engine_listener_set_world_up(&m_impl->engine, 0, 0.0f, 1.0f, 0.0f);
}

void Audio::play(Sound id, const float position[3], float volume, float pitch) {
    if (m_impl) m_impl->trigger(id, position, volume, pitch);
}

void Audio::play2D(Sound id, float volume, float pitch) {
    if (m_impl) m_impl->trigger(id, nullptr, volume, pitch);
}

void Audio::setMasterVolume(float volume) {
    if (initialized()) ma_engine_set_volume(&m_impl->engine, (std::max)(0.0f, volume));
}

float Audio::masterVolume() const {
    return initialized() ? ma_engine_get_volume(&m_impl->engine) : 0.0f;
}

unsigned Audio::activeVoices() const {
    if (!initialized()) return 0;
    unsigned n = 0;
    for (const auto& sd : m_impl->sounds)
        for (const auto& v : sd.voices)
            if (ma_sound_is_playing(&v->sound) && !ma_sound_at_end(&v->sound)) ++n;
    return n;
}

void Audio::mixOffline(float* stereoOut, uint32_t frames) {
    if (!initialized()) return;
    ma_engine_read_pcm_frames(&m_impl->engine, stereoOut, frames, nullptr);
}
