#include "audio/audio_system.hpp"
#include "psp/callbacks.hpp"

#include <pspaudio.h>
#include <pspkernel.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

constexpr int AUDIO_SAMPLES = 512; // Kelipatan 64 sesuai persyaratan PSP sceAudio
constexpr int SAMPLE_RATE = 44100;
constexpr int MAX_VOICES = 10;

struct SynthVoice {
    bool active = false;
    zls::SfxId id = zls::SfxId::None;
    zls::SoundCategory category = zls::SoundCategory::Weapon;
    int priority = 1;
    float elapsed = 0.0f;
    float duration = 0.2f;
    float phase = 0.0f;
    float phase2 = 0.0f;
    float baseFreq = 220.0f;
    float endFreq = 110.0f;
    float noiseMix = 0.0f;
    float gain = 0.5f;
    float muffle = 1.0f;
    uint32_t noiseState = 0x9E3779B9u;
};

struct SharedAudioEngine {
    volatile bool running = false;
    int threadId = -1;
    int hwChannel = -1;

    SynthVoice voices[MAX_VOICES]{};
    zls::AudioVolumes volumes{};
    zls::ContinuousAudioState cont{};

    // Fase osilator kontinyu (mesin kendaraan, hujan, angin, malam, musik, sirine, generator)
    float enginePhase = 0.0f;
    float engineSubPhase = 0.0f;
    float sirenPhase = 0.0f;
    float genPhase = 0.0f;
    float musicPhase1 = 0.0f;
    float musicPhase2 = 0.0f;
    float musicClock = 0.0f;
    float lowpassPrevL = 0.0f;
    float lowpassPrevR = 0.0f;
    uint32_t envNoiseState = 0x12345678u;
};

SharedAudioEngine g_audio;
int16_t __attribute__((aligned(16))) g_pcmOut[AUDIO_SAMPLES * 2];

inline float fastRandSigned(uint32_t& s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return (static_cast<float>(static_cast<int32_t>(s)) / 2147483648.0f);
}

zls::SoundCategory categoryForSfx(zls::SfxId id) {
    using zls::SfxId;
    if (id >= SfxId::ShotPistol && id <= SfxId::WeaponSwitch) return zls::SoundCategory::Weapon;
    if (id >= SfxId::PlayerFootstep && id <= SfxId::PlayerUseItem) return zls::SoundCategory::Ambient;
    if (id >= SfxId::ZombieNormalGroan && id <= SfxId::ZombieFootstepHeavy) return zls::SoundCategory::Zombie;
    if (id >= SfxId::VehStartCar && id <= SfxId::VehLowFuelBeep) return zls::SoundCategory::Vehicle;
    if (id == SfxId::RadioChirp) return zls::SoundCategory::Dialog;
    return zls::SoundCategory::Ambient;
}

float categoryVolume(const zls::AudioVolumes& v, zls::SoundCategory cat) {
    switch (cat) {
        case zls::SoundCategory::Weapon:  return static_cast<float>(v.weapon) / 100.0f;
        case zls::SoundCategory::Zombie:  return static_cast<float>(v.zombie) / 100.0f;
        case zls::SoundCategory::Vehicle: return static_cast<float>(v.vehicle) / 100.0f;
        case zls::SoundCategory::Dialog:  return static_cast<float>(v.dialog) / 100.0f;
        case zls::SoundCategory::Music:   return static_cast<float>(v.music) / 100.0f;
        default:                          return static_cast<float>(v.ambient) / 100.0f;
    }
}

void configureVoicePreset(SynthVoice& v, zls::SfxId id) {
    using zls::SfxId;
    v.baseFreq = 220.0f;
    v.endFreq = 140.0f;
    v.duration = 0.2f;
    v.noiseMix = 0.2f;
    v.gain = 0.55f;

    switch (id) {
        case SfxId::ShotPistol:
            v.baseFreq = 240.0f; v.endFreq = 55.0f; v.duration = 0.16f; v.noiseMix = 0.85f; v.gain = 0.85f; break;
        case SfxId::ShotShotgun:
            v.baseFreq = 160.0f; v.endFreq = 38.0f; v.duration = 0.30f; v.noiseMix = 0.92f; v.gain = 0.95f; break;
        case SfxId::ShotRifle:
            v.baseFreq = 310.0f; v.endFreq = 62.0f; v.duration = 0.18f; v.noiseMix = 0.88f; v.gain = 0.88f; break;
        case SfxId::ShotSoldier:
            v.baseFreq = 280.0f; v.endFreq = 60.0f; v.duration = 0.17f; v.noiseMix = 0.86f; v.gain = 0.78f; break;
        case SfxId::ShotDistantEcho:
            v.baseFreq = 140.0f; v.endFreq = 45.0f; v.duration = 0.38f; v.noiseMix = 0.90f; v.gain = 0.35f; break;
        case SfxId::MeleeSwing:
            v.baseFreq = 340.0f; v.endFreq = 120.0f; v.duration = 0.14f; v.noiseMix = 0.70f; v.gain = 0.50f; break;
        case SfxId::MeleeHit:
            v.baseFreq = 150.0f; v.endFreq = 45.0f; v.duration = 0.13f; v.noiseMix = 0.65f; v.gain = 0.70f; break;
        case SfxId::ShellDrop:
            v.baseFreq = 3400.0f; v.endFreq = 2900.0f; v.duration = 0.08f; v.noiseMix = 0.05f; v.gain = 0.25f; break;
        case SfxId::Reload:
            v.baseFreq = 650.0f; v.endFreq = 1250.0f; v.duration = 0.22f; v.noiseMix = 0.35f; v.gain = 0.50f; break;
        case SfxId::EmptyMag:
            v.baseFreq = 1600.0f; v.endFreq = 900.0f; v.duration = 0.06f; v.noiseMix = 0.15f; v.gain = 0.45f; break;
        case SfxId::WeaponSwitch:
            v.baseFreq = 480.0f; v.endFreq = 720.0f; v.duration = 0.09f; v.noiseMix = 0.25f; v.gain = 0.40f; break;
        case SfxId::PlayerFootstep:
            v.baseFreq = 110.0f; v.endFreq = 50.0f; v.duration = 0.09f; v.noiseMix = 0.80f; v.gain = 0.32f; break;
        case SfxId::PlayerSprintStep:
            v.baseFreq = 135.0f; v.endFreq = 55.0f; v.duration = 0.09f; v.noiseMix = 0.85f; v.gain = 0.45f; break;
        case SfxId::PlayerBreathExhausted:
            v.baseFreq = 220.0f; v.endFreq = 180.0f; v.duration = 0.45f; v.noiseMix = 0.92f; v.gain = 0.42f; break;
        case SfxId::PlayerHurt:
            v.baseFreq = 190.0f; v.endFreq = 95.0f; v.duration = 0.24f; v.noiseMix = 0.45f; v.gain = 0.72f; break;
        case SfxId::PlayerUseItem:
            v.baseFreq = 520.0f; v.endFreq = 780.0f; v.duration = 0.20f; v.noiseMix = 0.15f; v.gain = 0.48f; break;

        // 7 Jenis Zombie + Reaksi
        case SfxId::ZombieNormalGroan:
            v.baseFreq = 125.0f; v.endFreq = 82.0f; v.duration = 0.52f; v.noiseMix = 0.38f; v.gain = 0.65f; break;
        case SfxId::ZombieRunnerGroan:
            v.baseFreq = 240.0f; v.endFreq = 165.0f; v.duration = 0.36f; v.noiseMix = 0.45f; v.gain = 0.70f; break;
        case SfxId::ZombieTankRoar:
            v.baseFreq = 68.0f; v.endFreq = 42.0f; v.duration = 0.78f; v.noiseMix = 0.42f; v.gain = 0.90f; break;
        case SfxId::ZombieScreamerShriek:
            v.baseFreq = 640.0f; v.endFreq = 1120.0f; v.duration = 0.85f; v.noiseMix = 0.30f; v.gain = 0.95f; break;
        case SfxId::ZombieCrawlerHiss:
            v.baseFreq = 175.0f; v.endFreq = 115.0f; v.duration = 0.40f; v.noiseMix = 0.75f; v.gain = 0.60f; break;
        case SfxId::ZombieArmoredClank:
            v.baseFreq = 420.0f; v.endFreq = 180.0f; v.duration = 0.26f; v.noiseMix = 0.35f; v.gain = 0.68f; break;
        case SfxId::ZombieSpecialWarble:
            v.baseFreq = 310.0f; v.endFreq = 520.0f; v.duration = 0.62f; v.noiseMix = 0.35f; v.gain = 0.80f; break;
        case SfxId::ZombieDetect:
            v.baseFreq = 155.0f; v.endFreq = 260.0f; v.duration = 0.35f; v.noiseMix = 0.40f; v.gain = 0.72f; break;
        case SfxId::ZombieAttack:
            v.baseFreq = 210.0f; v.endFreq = 95.0f; v.duration = 0.24f; v.noiseMix = 0.55f; v.gain = 0.78f; break;
        case SfxId::ZombieHurt:
            v.baseFreq = 170.0f; v.endFreq = 85.0f; v.duration = 0.20f; v.noiseMix = 0.50f; v.gain = 0.65f; break;
        case SfxId::ZombieDeath:
            v.baseFreq = 135.0f; v.endFreq = 44.0f; v.duration = 0.55f; v.noiseMix = 0.55f; v.gain = 0.72f; break;
        case SfxId::ZombieFootstepLight:
            v.baseFreq = 95.0f; v.endFreq = 50.0f; v.duration = 0.08f; v.noiseMix = 0.80f; v.gain = 0.32f; break;
        case SfxId::ZombieFootstepHeavy:
            v.baseFreq = 58.0f; v.endFreq = 32.0f; v.duration = 0.16f; v.noiseMix = 0.70f; v.gain = 0.68f; break;

        // Kendaraan
        case SfxId::VehStartCar:
            v.baseFreq = 65.0f; v.endFreq = 125.0f; v.duration = 0.55f; v.noiseMix = 0.35f; v.gain = 0.72f; break;
        case SfxId::VehStartMoto:
            v.baseFreq = 110.0f; v.endFreq = 220.0f; v.duration = 0.45f; v.noiseMix = 0.28f; v.gain = 0.72f; break;
        case SfxId::VehStop:
            v.baseFreq = 115.0f; v.endFreq = 32.0f; v.duration = 0.40f; v.noiseMix = 0.30f; v.gain = 0.60f; break;
        case SfxId::VehDoor:
            v.baseFreq = 190.0f; v.endFreq = 70.0f; v.duration = 0.14f; v.noiseMix = 0.55f; v.gain = 0.65f; break;
        case SfxId::VehHornCar:
            v.baseFreq = 415.0f; v.endFreq = 415.0f; v.duration = 0.32f; v.noiseMix = 0.02f; v.gain = 0.65f; break;
        case SfxId::VehHornMoto:
            v.baseFreq = 620.0f; v.endFreq = 620.0f; v.duration = 0.22f; v.noiseMix = 0.02f; v.gain = 0.55f; break;
        case SfxId::VehBrake:
            v.baseFreq = 1850.0f; v.endFreq = 1520.0f; v.duration = 0.26f; v.noiseMix = 0.65f; v.gain = 0.45f; break;
        case SfxId::VehCollision:
            v.baseFreq = 120.0f; v.endFreq = 35.0f; v.duration = 0.34f; v.noiseMix = 0.85f; v.gain = 0.88f; break;
        case SfxId::VehSuspension:
            v.baseFreq = 95.0f; v.endFreq = 48.0f; v.duration = 0.15f; v.noiseMix = 0.45f; v.gain = 0.42f; break;
        case SfxId::VehRefuel:
            v.baseFreq = 280.0f; v.endFreq = 480.0f; v.duration = 0.35f; v.noiseMix = 0.60f; v.gain = 0.48f; break;
        case SfxId::VehRepair:
            v.baseFreq = 880.0f; v.endFreq = 420.0f; v.duration = 0.28f; v.noiseMix = 0.35f; v.gain = 0.62f; break;
        case SfxId::VehLowFuelBeep:
            v.baseFreq = 1320.0f; v.endFreq = 1320.0f; v.duration = 0.12f; v.noiseMix = 0.0f; v.gain = 0.42f; break;

        // Lingkungan & UI
        case SfxId::Thunder:
            v.baseFreq = 65.0f; v.endFreq = 28.0f; v.duration = 1.15f; v.noiseMix = 0.92f; v.gain = 0.92f; break;
        case SfxId::AlarmSiren:
            v.baseFreq = 720.0f; v.endFreq = 960.0f; v.duration = 0.50f; v.noiseMix = 0.05f; v.gain = 0.65f; break;
        case SfxId::DoorGate:
            v.baseFreq = 160.0f; v.endFreq = 110.0f; v.duration = 0.25f; v.noiseMix = 0.50f; v.gain = 0.55f; break;
        case SfxId::BuildHammer:
            v.baseFreq = 320.0f; v.endFreq = 110.0f; v.duration = 0.16f; v.noiseMix = 0.60f; v.gain = 0.65f; break;
        case SfxId::QuestComplete:
            v.baseFreq = 523.0f; v.endFreq = 784.0f; v.duration = 0.38f; v.noiseMix = 0.0f; v.gain = 0.60f; break;
        case SfxId::UiClick:
            v.baseFreq = 920.0f; v.endFreq = 680.0f; v.duration = 0.05f; v.noiseMix = 0.05f; v.gain = 0.35f; break;
        case SfxId::RadioChirp:
            v.baseFreq = 1480.0f; v.endFreq = 1120.0f; v.duration = 0.14f; v.noiseMix = 0.45f; v.gain = 0.48f; break;
        default:
            break;
    }
}

void mixAudioBuffer(int16_t* outStereo, int numSamples) {
    const float dt = 1.0f / static_cast<float>(SAMPLE_RATE);
    const zls::ContinuousAudioState& c = g_audio.cont;
    const zls::AudioVolumes& vol = g_audio.volumes;

    const float vAmb = categoryVolume(vol, zls::SoundCategory::Ambient);
    const float vMus = categoryVolume(vol, zls::SoundCategory::Music);
    const float vVeh = categoryVolume(vol, zls::SoundCategory::Vehicle);

    // Hitung volume mesin kendaraan aktif (di dalam atau terdekat)
    float engBaseFreq = 46.0f;
    float engVol = 0.0f;
    float engMuffle = 1.0f;
    if (c.inVehicle && c.vehicleEngineOn) {
        static const float kBaseFreqs[5] = { 46.0f, 54.0f, 42.0f, 82.0f, 38.0f };
        int vt = zls::clampi(c.vehicleType, 0, 4);
        engBaseFreq = kBaseFreqs[vt] * (1.0f + c.vehicleSpeedNorm * 2.15f);
        engVol = (0.28f + c.vehicleSpeedNorm * 0.22f) * vVeh;
        engMuffle = (vt == 3) ? 0.90f : 0.48f; // Motor lebih terbuka, mobil teredam kabin
    } else if (c.nearestVehicleEngineOn && c.nearestVehicleDist < 42.0f) {
        float att = 1.0f - (c.nearestVehicleDist / 42.0f);
        engBaseFreq = 52.0f;
        engVol = att * att * 0.34f * vVeh;
        engMuffle = 0.78f;
    }

    for (int i = 0; i < numSamples; ++i) {
        float mix = 0.0f;
        const float white = fastRandSigned(g_audio.envNoiseState);

        // 1. Ambient cuaca, hutan, malam, bangunan & ban kendaraan
        float ambSample = 0.0f;
        if (c.weatherWind > 0.02f) {
            ambSample += white * c.weatherWind * 0.07f;
        }
        if (c.weatherRain > 0.02f) {
            ambSample += white * c.weatherRain * 0.13f;
        }
        if (c.isNight) {
            // Jangkrik malam halus
            g_audio.musicPhase2 += 2.0f * zls::PI * 3800.0f * dt;
            if (g_audio.musicPhase2 > 2.0f * zls::PI) g_audio.musicPhase2 -= 2.0f * zls::PI;
            float pulse = (std::fmod(g_audio.musicClock, 1.4f) < 0.14f) ? 1.0f : 0.0f;
            ambSample += std::sin(g_audio.musicPhase2) * pulse * 0.025f;
        }
        if (c.inForest && !c.inBuilding) {
            ambSample += white * 0.03f;
        }
        if (c.generatorActive && c.generatorDist < 28.0f) {
            float gAtt = 1.0f - (c.generatorDist / 28.0f);
            g_audio.genPhase += 2.0f * zls::PI * 62.0f * dt;
            if (g_audio.genPhase > 2.0f * zls::PI) g_audio.genPhase -= 2.0f * zls::PI;
            ambSample += (std::sin(g_audio.genPhase) + 0.3f * std::sin(g_audio.genPhase * 2.0f)) * gAtt * 0.12f;
        }
        if (c.raidAlarmActive) {
            g_audio.sirenPhase += 2.0f * zls::PI * (650.0f + 220.0f * std::sin(g_audio.musicClock * 5.0f)) * dt;
            if (g_audio.sirenPhase > 2.0f * zls::PI) g_audio.sirenPhase -= 2.0f * zls::PI;
            ambSample += std::sin(g_audio.sirenPhase) * 0.14f;
        }
        if (c.inBuilding) {
            ambSample *= 0.45f; // Peredaman suara luar di dalam bangunan
        }
        mix += ambSample * vAmb;

        // 2. Musik latar survival ambient ringan (chord minor pelan)
        g_audio.musicClock += dt;
        if (vMus > 0.01f) {
            static const float kNotes[4] = { 110.0f, 130.81f, 98.0f, 123.47f }; // A2, C3, G2, B2
            int step = static_cast<int>(g_audio.musicClock * 0.25f) & 3;
            g_audio.musicPhase1 += 2.0f * zls::PI * kNotes[step] * dt;
            if (g_audio.musicPhase1 > 2.0f * zls::PI) g_audio.musicPhase1 -= 2.0f * zls::PI;
            float env = 0.5f + 0.5f * std::sin(g_audio.musicClock * 0.8f);
            mix += std::sin(g_audio.musicPhase1) * 0.06f * env * vMus;
        }

        // 3. Suara Mesin & Ban Kendaraan Kontinyu
        if (engVol > 0.005f) {
            float sputter = (c.vehicleDamaged && std::fmod(g_audio.musicClock, 0.37f) < 0.08f) ? 0.35f : 1.0f;
            g_audio.enginePhase += 2.0f * zls::PI * engBaseFreq * dt;
            g_audio.engineSubPhase += 2.0f * zls::PI * (engBaseFreq * 2.0f) * dt;
            if (g_audio.enginePhase > 2.0f * zls::PI) g_audio.enginePhase -= 2.0f * zls::PI;
            if (g_audio.engineSubPhase > 2.0f * zls::PI) g_audio.engineSubPhase -= 2.0f * zls::PI;

            float engWave = std::sin(g_audio.enginePhase) * 0.65f +
                            std::sin(g_audio.engineSubPhase) * 0.35f;
            if (c.inVehicle && c.vehicleSpeedNorm > 0.05f) {
                float tireNoise = white * (c.vehicleOnRoad ? 0.14f : 0.24f) * c.vehicleSpeedNorm;
                engWave += tireNoise;
            }
            mix += engWave * engVol * engMuffle * sputter;
        }

        // 4. Campur 10 Voice SFX Prioritas
        for (int vIdx = 0; vIdx < MAX_VOICES; ++vIdx) {
            SynthVoice& sv = g_audio.voices[vIdx];
            if (!sv.active) continue;

            const float tNorm = sv.elapsed / sv.duration;
            if (tNorm >= 1.0f) {
                sv.active = false;
                continue;
            }

            const float freq = sv.baseFreq + (sv.endFreq - sv.baseFreq) * tNorm;
            sv.phase += 2.0f * zls::PI * freq * dt;
            if (sv.phase > 2.0f * zls::PI) sv.phase -= 2.0f * zls::PI;

            const float env = (1.0f - tNorm) * (tNorm < 0.08f ? (tNorm / 0.08f) : 1.0f);
            const float tone = std::sin(sv.phase);
            const float nz = fastRandSigned(sv.noiseState);
            const float sample = (tone * (1.0f - sv.noiseMix) + nz * sv.noiseMix) * env;

            const float catVol = categoryVolume(vol, sv.category);
            mix += sample * sv.gain * sv.muffle * catVol;
            sv.elapsed += dt;
        }

        // Soft limiter + sedikit lowpass smoothing agar nyaman di speaker PSP
        if (mix > 0.95f) mix = 0.95f;
        if (mix < -0.95f) mix = -0.95f;
        const float smooth = g_audio.lowpassPrevL * 0.15f + mix * 0.85f;
        g_audio.lowpassPrevL = smooth;

        const int16_t pcm = static_cast<int16_t>(smooth * 28000.0f);
        outStereo[i * 2]     = pcm;
        outStereo[i * 2 + 1] = pcm;
    }
}

int audioThreadFunc(SceSize, void*) {
    g_audio.hwChannel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AUDIO_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
    if (g_audio.hwChannel < 0) {
        return 0;
    }

    while (g_audio.running && zls::isRunning()) {
        mixAudioBuffer(g_pcmOut, AUDIO_SAMPLES);
        sceAudioOutputPannedBlocking(
            g_audio.hwChannel,
            PSP_AUDIO_VOLUME_MAX,
            PSP_AUDIO_VOLUME_MAX,
            g_pcmOut
        );
    }

    sceAudioChRelease(g_audio.hwChannel);
    g_audio.hwChannel = -1;
    sceKernelExitDeleteThread(0);
    return 0;
}

} // namespace

namespace zls {

void AudioSystem::init() {
    g_audio = SharedAudioEngine{};
    g_audio.volumes = m_volumes;
    g_audio.running = true;
    g_audio.envNoiseState = 0x12345678u;

    m_subtitle = SubtitleMessage{};
    for (int i = 0; i < static_cast<int>(JobVoiceRole::Count); ++i) {
        m_roleCooldowns[i] = 0.0f;
    }

    g_audio.threadId = sceKernelCreateThread(
        "zls_audio_thread",
        audioThreadFunc,
        0x12,
        0x4000,
        THREAD_ATTR_USER,
        nullptr
    );
    if (g_audio.threadId >= 0) {
        sceKernelStartThread(g_audio.threadId, 0, nullptr);
    }
}

void AudioSystem::shutdown() {
    g_audio.running = false;
    if (g_audio.threadId >= 0) {
        sceKernelDelayThread(40000);
        g_audio.threadId = -1;
    }
}

void AudioSystem::playSfx(SfxId id, float distanceMeters, int priority, bool muffledInside) {
    if (id == SfxId::None) return;
    constexpr float MAX_HEAR_DIST = 68.0f;
    if (distanceMeters > MAX_HEAR_DIST) return;

    float att = 1.0f - (distanceMeters / MAX_HEAR_DIST);
    att = att * att;
    if (att < 0.04f) return;

    int chosen = -1;
    int lowestPrio = 999;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (!g_audio.voices[i].active) {
            chosen = i;
            break;
        }
        if (g_audio.voices[i].priority < lowestPrio) {
            lowestPrio = g_audio.voices[i].priority;
            chosen = i;
        }
    }
    if (chosen < 0) return;
    if (g_audio.voices[chosen].active && priority < lowestPrio) return;

    SynthVoice& v = g_audio.voices[chosen];
    v.active = false;
    configureVoicePreset(v, id);
    v.id = id;
    v.category = categoryForSfx(id);
    v.priority = priority;
    v.elapsed = 0.0f;
    v.phase = 0.0f;
    v.phase2 = 0.0f;
    v.gain *= att;
    v.muffle = muffledInside ? 0.55f : 1.0f;
    v.noiseState = 0x9E3779B9u ^ (static_cast<uint32_t>(id) * 2654435761u) ^
                   static_cast<uint32_t>(chosen * 101);
    v.active = true;
}

void AudioSystem::emitVoiceLine(JobVoiceRole role, const char* speakerName, const char* line,
                                float cooldownSec, float pitchShift) {
    int idx = static_cast<int>(role);
    if (idx >= 0 && idx < static_cast<int>(JobVoiceRole::Count)) {
        if (m_roleCooldowns[idx] > 0.0f) return;
        m_roleCooldowns[idx] = cooldownSec;
    }

    std::snprintf(m_subtitle.speaker, sizeof(m_subtitle.speaker), "%s", speakerName);
    std::snprintf(m_subtitle.text, sizeof(m_subtitle.text), "%s", line);
    m_subtitle.timer = 3.8f;
    m_subtitle.color = (role == JobVoiceRole::Player) ? rgba8(180, 235, 195) : rgba8(150, 215, 255);

    // Putar bunyi radio/suara unik per job
    playSfx(SfxId::RadioChirp, 0.0f, 2, false);
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (g_audio.voices[i].active && g_audio.voices[i].id == SfxId::RadioChirp) {
            g_audio.voices[i].baseFreq *= pitchShift;
            g_audio.voices[i].endFreq *= pitchShift;
            break;
        }
    }
}

void AudioSystem::updateContinuous(const ContinuousAudioState& cont, float dt) {
    g_audio.volumes = m_volumes;
    g_audio.cont = cont;

    if (m_subtitle.timer > 0.0f) {
        m_subtitle.timer -= dt;
        if (m_subtitle.timer < 0.0f) m_subtitle.timer = 0.0f;
    }
    for (int i = 0; i < static_cast<int>(JobVoiceRole::Count); ++i) {
        if (m_roleCooldowns[i] > 0.0f) {
            m_roleCooldowns[i] -= dt;
            if (m_roleCooldowns[i] < 0.0f) m_roleCooldowns[i] = 0.0f;
        }
    }
}

} // namespace zls
