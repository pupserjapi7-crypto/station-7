#include "audio.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "config.h"
#include "utils.h"

namespace
{
constexpr int kSampleRate = 44100;
using Samples = std::vector<float>;

// ---------------------------------------------------------------------------
//  Bausteine
// ---------------------------------------------------------------------------
void Normalize(Samples& samples, float peak = 0.85f)
{
    float maxValue = 0.0001f;
    for (float value : samples) maxValue = std::max(maxValue, std::fabs(value));
    const float scale = peak / maxValue;
    for (float& value : samples) value *= scale;
}

Samples MakeBuffer(float seconds)
{
    return Samples(static_cast<size_t>(seconds * kSampleRate), 0.0f);
}

Wave ToWave(const Samples& samples)
{
    Wave wave = {0};
    wave.frameCount = static_cast<unsigned int>(samples.size());
    wave.sampleRate = kSampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;

    auto* data = static_cast<short*>(MemAlloc(sizeof(short) * samples.size()));
    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float clamped = Clamp(samples[i], -1.0f, 1.0f);
        data[i] = static_cast<short>(clamped * 32000.0f);
    }
    wave.data = data;
    return wave;
}

Sound LoadSoundFromSamples(const Samples& samples)
{
    Wave wave = ToWave(samples);
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

float Saw(float phase)
{
    return 2.0f * (phase - std::floor(phase)) - 1.0f;
}

// ---------------------------------------------------------------------------
//  State-Variable-Filter: liefert gleichzeitig Tief- und Bandpass. Wird fuer
//  die Formanten des Schreis und den Koerperklang der Schritte benutzt.
// ---------------------------------------------------------------------------
struct StateVariable
{
    float low = 0.0f;
    float band = 0.0f;

    void Process(float input, float cutoffHz, float q, float& outLow, float& outBand)
    {
        const float f = Clamp(2.0f * std::sin(PI * Clamp(cutoffHz, 40.0f, 9000.0f) / kSampleRate),
                              0.0f, 1.1f);
        low += f * band;
        const float high = input - low - q * band;
        band += f * high;
        outLow = low;
        outBand = band;
    }
};

// ---------------------------------------------------------------------------
//  Ambient: tiefe Drohne + Luftrauschen + Lueftungsbrummen.
//  Dauer 14 s, alle Teiltoene haben ganzzahlige Zyklen -> schleifenlos.
// ---------------------------------------------------------------------------
Samples MakeAmbient()
{
    constexpr float length = 14.0f;
    Samples samples = MakeBuffer(length);

    // Zufaellige, aber feste Phasen fuer einen "rauschigen" Klangteppich
    float phaseA[64];
    float phaseB[32];
    for (int i = 0; i < 64; ++i) phaseA[i] = RandomRange(0.0f, 2.0f * PI);
    for (int i = 0; i < 32; ++i) phaseB[i] = RandomRange(0.0f, 2.0f * PI);

    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        float value = 0.0f;

        // tiefer Groll (Teiltoene bei 3*k Hz, alle ganzzahlig in 14 s)
        for (int k = 0; k < 60; ++k)
        {
            const float freq = 3.0f * (k + 14);
            value += std::sin(2.0f * PI * freq * t + phaseA[k % 64]) * (0.025f / std::sqrt(k + 1.0f));
        }

        // hohes, kaltes "Rauschen" aus vielen unharmonischen Sinusanteilen
        for (int k = 0; k < 32; ++k)
        {
            const float freq = 233.0f + 3.0f * k * 7.0f;
            value += std::sin(2.0f * PI * freq * t + phaseB[k]) * 0.004f;
        }

        // Lueftungsbrummen mit langsamem Schwellen
        const float lfo = 0.55f + 0.45f * std::sin(2.0f * PI * t / length);
        value += std::sin(2.0f * PI * 60.0f * t) * 0.012f * lfo;

        // Ganz leises Grundrauschen
        value += (RandomRange(-1.0f, 1.0f)) * 0.006f;

        samples[i] = value * 0.6f;
    }

    Normalize(samples, 0.55f);
    return samples;
}

// ---------------------------------------------------------------------------
//  Schritt: kurzer Koerperschall + Rauschanteil
// ---------------------------------------------------------------------------
Samples MakeFootstep(float hardness)
{
    // Drei Lagen: kurzer Fersenklick, dumpfer Koerperschlag und nachziehendes
    // Sohlen-Rauschen mit kurzem Nachhall wie in einem Betongang. Dazu ein
    // zweiter, leiserer Aufschlag (Ferse setzt auf, Sohle folgt).
    Samples samples = MakeBuffer(0.30f);
    float body = 0.0f;      // tiefes Koerpergeraeusch
    float sole = 0.0f;      // mittleres Sohlen-Rauschen
    float room = 0.0f;      // sehr tiefer Nachhall

    const float brightness = Clamp(hardness / 2400.0f, 0.4f, 1.2f);
    const float secondHit = 0.052f + 0.02f * RandomRange(0.0f, 1.0f);

    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float noise = RandomRange(-1.0f, 1.0f);

        body += (noise - body) * 0.16f;
        sole += (noise - sole) * 0.52f;
        room += (noise - room) * 0.02f;

        // Fersenklick: sehr kurz und hell
        const float click = noise * std::exp(-t * 240.0f) * 0.30f * brightness;

        // Koerperschlag: Sinus mit fallender Frequenz
        const float freq = 56.0f + 48.0f * std::exp(-t * 42.0f);
        const float thump = std::sin(2.0f * PI * freq * t) * std::exp(-t * 19.0f);

        // Sohle: gefiltertes Rauschen, laeuft laenger aus
        const float scuff = sole * std::exp(-t * 55.0f) * 0.85f;

        // Nachhall: tiefes, weiches Ausklingen
        const float tail = room * std::exp(-t * 5.5f) * 1.6f;

        // zweiter, leiserer Aufschlag
        float second = 0.0f;
        if (t > secondHit)
        {
            const float t2 = t - secondHit;
            second = (std::sin(2.0f * PI * 72.0f * t2) * 0.5f + sole * 0.5f)
                   * std::exp(-t2 * 45.0f) * 0.45f;
        }

        const float attack = 1.0f - std::exp(-t * 700.0f);
        samples[i] = (click + thump * 0.9f + scuff + tail * 0.5f + second) * attack;
    }

    for (float& value : samples) value = std::tanh(value * 1.7f);
    Normalize(samples, 0.8f);
    return samples;
}

// ---------------------------------------------------------------------------
//  Herzschlag: zwei dumpfe Stoesze
// ---------------------------------------------------------------------------
Samples MakeHeartbeat()
{
    Samples samples = MakeBuffer(0.95f);
    const float offsets[2] = {0.0f, 0.30f};
    const float gains[2] = {1.0f, 0.72f};

    for (int beat = 0; beat < 2; ++beat)
    {
        const size_t start = static_cast<size_t>(offsets[beat] * kSampleRate);
        for (size_t i = start; i < samples.size(); ++i)
        {
            const float t = static_cast<float>(i - start) / kSampleRate;
            if (t > 0.55f) break;

            const float attack = 1.0f - std::exp(-t * 340.0f);
            const float decay = std::exp(-t * 17.0f);
            const float freq = 46.0f + 22.0f * std::exp(-t * 30.0f);

            float value = std::sin(2.0f * PI * freq * t) * 0.9f;
            value += std::sin(2.0f * PI * freq * 2.02f * t) * 0.18f;
            value += RandomRange(-1.0f, 1.0f) * 0.04f;

            samples[i] += value * attack * decay * gains[beat];
        }
    }

    Normalize(samples, 0.8f);
    return samples;
}

// ---------------------------------------------------------------------------
//  Monsteratmen: heiseres Ein- und Ausatmen, 4-s-Loop
// ---------------------------------------------------------------------------
Samples MakeBreath()
{
    // Einatmen ist kurz, zischend und hell; Ausatmen laenger, dumpf und feucht
    // mit rasselnder Lunge und Gurgeln im Hals. Dazwischen Stille, damit der
    // 4-s-Loop nahtlos bleibt.
    constexpr float length = 4.0f;
    Samples samples = MakeBuffer(length);

    float dark = 0.0f;
    float mid = 0.0f;
    float rasp = 0.0f;

    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float phase = t / length;                 // 0..1 im Loop

        float envelope = 0.0f;
        float brightness = 0.0f;
        if (phase < 0.42f)
        {
            envelope = std::sin(phase / 0.42f * PI);
            brightness = 1.0f;
        }
        else if (phase > 0.48f && phase < 0.96f)
        {
            envelope = std::sin((phase - 0.48f) / 0.48f * PI);
            brightness = 0.45f;
        }

        const float noise = RandomRange(-1.0f, 1.0f);
        dark += (noise - dark) * 0.045f;
        mid += (noise - mid) * 0.17f;
        rasp += (noise - rasp) * 0.85f;

        // Rasseln in der Lunge: unregelmaessige Amplitudenmodulation
        const float rattle = 0.55f + 0.45f * std::sin(2.0f * PI * 7.0f * t + 1.3f)
                                         * std::sin(2.0f * PI * 11.0f * t);

        // feuchtes Gurgeln im Hals
        const float gurgleFreq = 52.0f + 7.0f * std::sin(2.0f * PI * 0.5f * t);
        const float gurgle = std::sin(2.0f * PI * gurgleFreq * t)
                           + 0.5f * std::sin(2.0f * PI * 78.0f * t + 0.7f);

        float value = mid * 2.6f * brightness
                    + dark * 3.2f
                    + rasp * 0.28f * brightness * brightness
                    + gurgle * 0.32f;
        value *= envelope * rattle;

        samples[i] = std::tanh(value * 1.5f);
    }

    Normalize(samples, 0.72f);
    return samples;
}

// ---------------------------------------------------------------------------
//  Metallisches Knarzen (ambient, zufaellig platziert)
// ---------------------------------------------------------------------------
Samples MakeCreak(float baseFreq)
{
    Samples samples = MakeBuffer(2.2f);
    float lowpass = 0.0f;

    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float noise = RandomRange(-1.0f, 1.0f);
        lowpass += (noise - lowpass) * 0.02f;

        // quietschende Resonanz, deren Frequenz langsam wandert
        const float freq = baseFreq * (1.0f + 0.25f * std::sin(t * 1.7f));
        const float ring = std::sin(2.0f * PI * freq * t) * 0.35f
                         + std::sin(2.0f * PI * freq * 2.4f * t) * 0.12f;

        const float envelope = std::exp(-t * 1.2f) * (1.0f - std::exp(-t * 8.0f));
        samples[i] = (ring + lowpass * 1.5f) * envelope;
    }

    Normalize(samples, 0.5f);
    return samples;
}

// ---------------------------------------------------------------------------
//  Brullen: Saegezahn faellt ab, verzerrt, mit Rauschanteil
// ---------------------------------------------------------------------------
Samples MakeRoar()
{
    Samples samples = MakeBuffer(1.7f);
    float phase = 0.0f;
    float lowpass = 0.0f;

    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float freq = 210.0f * std::exp(-t * 1.15f) + 48.0f;
        phase += freq / kSampleRate;

        const float noise = RandomRange(-1.0f, 1.0f);
        lowpass += (noise - lowpass) * 0.08f;

        const float envelope = (1.0f - std::exp(-t * 40.0f)) * std::exp(-t * 1.3f);
        float value = Saw(phase) * 0.6f + std::sin(2.0f * PI * freq * 0.5f * t) * 0.4f;
        value = std::tanh(value * 2.6f);            // Verzerrung
        value += lowpass * 1.4f;
        samples[i] = value * envelope;
    }

    Normalize(samples, 0.9f);
    return samples;
}

// ---------------------------------------------------------------------------
//  UI / Pickup / Tuer
// ---------------------------------------------------------------------------
Samples MakeChime(float freqA, float freqB, float length)
{
    Samples samples = MakeBuffer(length);
    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float env = std::exp(-t * 6.0f) * (1.0f - std::exp(-t * 120.0f));
        float value = std::sin(2.0f * PI * freqA * t) * 0.5f;
        if (t > 0.13f)
        {
            const float t2 = t - 0.13f;
            value += std::sin(2.0f * PI * freqB * t2) * 0.45f * std::exp(-t2 * 5.0f);
        }
        samples[i] = value * env;
    }
    Normalize(samples, 0.55f);
    return samples;
}

Samples MakeClick()
{
    Samples samples = MakeBuffer(0.09f);
    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float env = std::exp(-t * 120.0f);
        samples[i] = (std::sin(2.0f * PI * 1400.0f * t) * 0.5f
                    + RandomRange(-1.0f, 1.0f) * 0.5f) * env;
    }
    Normalize(samples, 0.4f);
    return samples;
}

Samples MakeLockerClank()
{
    Samples samples = MakeBuffer(0.65f);
    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float env = std::exp(-t * 9.0f);
        float value = std::sin(2.0f * PI * 320.0f * t) * 0.5f
                    + std::sin(2.0f * PI * 470.0f * t) * 0.3f
                    + std::sin(2.0f * PI * 790.0f * t) * 0.15f;
        value += RandomRange(-1.0f, 1.0f) * std::exp(-t * 60.0f) * 0.7f;
        samples[i] = value * env;
    }
    Normalize(samples, 0.6f);
    return samples;
}

Samples MakeLockedDoor()
{
    Samples samples = MakeBuffer(0.8f);
    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float env = std::exp(-t * 16.0f);
        float value = std::sin(2.0f * PI * 74.0f * t) * 0.7f;
        value += RandomRange(-1.0f, 1.0f) * 0.35f * std::exp(-t * 45.0f);
        samples[i] = value * env;
    }
    Normalize(samples, 0.7f);
    return samples;
}

Samples MakeWin()
{
    Samples samples = MakeBuffer(2.4f);
    const float notes[3] = {261.63f, 329.63f, 392.00f};
    for (int n = 0; n < 3; ++n)
    {
        const size_t start = static_cast<size_t>(n * 0.28f * kSampleRate);
        for (size_t i = start; i < samples.size(); ++i)
        {
            const float t = static_cast<float>(i - start) / kSampleRate;
            const float env = std::exp(-t * 1.6f) * (1.0f - std::exp(-t * 90.0f));
            samples[i] += std::sin(2.0f * PI * notes[n] * t) * 0.35f * env;
            samples[i] += std::sin(2.0f * PI * notes[n] * 2.0f * t) * 0.10f * env;
        }
    }
    Normalize(samples, 0.55f);
    return samples;
}

// ---------------------------------------------------------------------------
//  Kreischen fuer den Jumpscare: zwei verstimmte Saegezaehne, die abwaerts
//  ziehen und im Rauschen untergehen - kurz, laut, ohne Vorwarnung.
// ---------------------------------------------------------------------------
Samples MakeScream()
{
    // Drei verstimmte Saegezaehne bilden die Stimme, drei Filter (Rachen, Mund,
    // Brust) geben ihr Formanten. Der Ton schiesst in den ersten Millisekunden
    // nach oben und faellt dann ab - Panik statt Sirene.
    Samples samples = MakeBuffer(2.2f);

    const float ratios[3] = {1.0f, 1.51f, 2.37f};
    const float gains[3] = {0.55f, 0.34f, 0.20f};
    float phase[3] = {0.0f, 0.0f, 0.0f};

    StateVariable throat;
    StateVariable mouth;
    StateVariable chest;

    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;

        const float vibrato = 1.0f + 0.06f * std::sin(2.0f * PI * 7.3f * t);
        const float base = (250.0f + 780.0f * std::exp(-t * 2.7f)) * vibrato;
        const float rise = 1.0f + 0.5f * std::exp(-t * 45.0f);

        float voice = 0.0f;
        for (int v = 0; v < 3; ++v)
        {
            phase[v] += base * ratios[v] * rise / kSampleRate;
            voice += Saw(phase[v]) * gains[v];
        }

        // rauer Atem und Raspeln im Schrei
        const float grain = 0.6f + 0.4f * std::sin(2.0f * PI * 13.0f * t);
        voice += RandomRange(-1.0f, 1.0f) * 0.30f * grain;

        // Formanten wandern mit: erst offen und hell, dann kehlig
        float low = 0.0f, band = 0.0f;
        throat.Process(voice, 780.0f + 520.0f * std::exp(-t * 1.1f), 0.75f, low, band);
        const float formant1 = band;
        mouth.Process(voice, 1850.0f + 1500.0f * std::exp(-t * 1.8f), 0.9f, low, band);
        const float formant2 = band;
        chest.Process(voice, 230.0f, 1.0f, low, band);
        const float body = low;

        float value = formant1 * 0.95f + formant2 * 0.55f + body * 0.85f;
        value = std::tanh(value * 2.4f);

        const float attack = Clamp(t * 70.0f, 0.0f, 1.0f);
        const float envelope = attack * std::exp(-t * 1.0f);
        samples[i] = value * envelope;
    }

    Normalize(samples, 0.95f);
    return samples;
}

Samples MakeDeath()
{
    Samples samples = MakeBuffer(2.2f);
    float phase = 48.0f;
    for (size_t i = 0; i < samples.size(); ++i)
    {
        const float t = static_cast<float>(i) / kSampleRate;
        const float env = std::exp(-t * 1.1f);
        const float freq = phase * std::exp(-t * 0.9f) + 30.0f;
        float value = std::sin(2.0f * PI * freq * t) * 0.8f;
        value += RandomRange(-1.0f, 1.0f) * 0.25f;
        samples[i] = std::tanh(value) * env;
    }
    Normalize(samples, 0.85f);
    return samples;
}
// ---------------------------------------------------------------------------
//  Synthese (laeuft im Worker-Thread)
//
//  Reine Mathematik auf PCM-Puffern: keine raylib-Aufrufe und keine
//  Logausgabe, damit sich der Thread nichts mit dem Hauptthread teilt.
//  Das Uebernehmen in Sounds macht danach der Hauptthread (UploadSounds).
// ---------------------------------------------------------------------------
void SynthesizeAll(SynthSet& set, const std::atomic<bool>& abort)
{
    auto cancelled = [&abort]() { return abort.load(); };

    set.ambient = MakeAmbient();
    if (cancelled()) return;

    const float hardness[3] = {1800.0f, 1200.0f, 2400.0f};
    for (int i = 0; i < 3; ++i)
    {
        set.footstep[i] = MakeFootstep(hardness[i]);
        if (cancelled()) return;
    }

    set.heartbeat[0] = MakeHeartbeat();
    set.heartbeat[1] = MakeHeartbeat();
    if (cancelled()) return;

    set.breath = MakeBreath();
    set.monsterStep[0] = MakeFootstep(700.0f);
    set.monsterStep[1] = MakeFootstep(560.0f);
    if (cancelled()) return;

    set.creak[0] = MakeCreak(420.0f);
    set.creak[1] = MakeCreak(610.0f);
    set.creak[2] = MakeCreak(330.0f);
    if (cancelled()) return;

    set.keycard = MakeChime(880.0f, 1320.0f, 0.75f);
    set.battery = MakeChime(520.0f, 700.0f, 0.55f);
    set.locker = MakeLockerClank();
    set.click = MakeClick();
    set.locked = MakeLockedDoor();
    set.win = MakeWin();
    set.death = MakeDeath();
    if (cancelled()) return;

    set.roar = MakeRoar();
    set.scream = MakeScream();
}
} // namespace

// ---------------------------------------------------------------------------
//  Laden
// ---------------------------------------------------------------------------
bool AudioSystem::Init()
{
    InitAudioDevice();
    ready = IsAudioDeviceReady();

    if (!ready)
    {
        TraceLog(LOG_WARNING, "Audio: kein Ausgabegeraet - das Spiel laeuft ohne Ton");
        return false;
    }

    // Die Synthese kostet mehrere Sekunden. Sie laeuft deshalb im Hintergrund,
    // waehrend Level und Menue aufgebaut werden; Update() uebernimmt die
    // fertigen Samples, sobald sie da sind. Bis dahin bleibt das Spiel stumm.
    synth = std::make_unique<SynthSet>();
    synthDone = false;
    abortSynth = false;

    worker = std::thread([this]() {
        SynthesizeAll(*synth, abortSynth);
        synthDone = true;
    });
    workerRunning = true;

    TraceLog(LOG_INFO, "Audio: Synthese im Hintergrund gestartet");
    return true;
}

// Nur im Hauptthread: hier werden die fertigen Samples zu raylib-Sounds.
void AudioSystem::UploadSounds(const SynthSet& set)
{
    ambient = LoadSoundFromSamples(set.ambient);

    for (int i = 0; i < 3; ++i) footstep[i] = LoadSoundFromSamples(set.footstep[i]);
    for (int i = 0; i < 2; ++i) heartbeat[i] = LoadSoundFromSamples(set.heartbeat[i]);
    breath = LoadSoundFromSamples(set.breath);
    for (int i = 0; i < 2; ++i) monsterStep[i] = LoadSoundFromSamples(set.monsterStep[i]);
    for (int i = 0; i < 3; ++i) creak[i] = LoadSoundFromSamples(set.creak[i]);

    keycard = LoadSoundFromSamples(set.keycard);
    battery = LoadSoundFromSamples(set.battery);
    locker = LoadSoundFromSamples(set.locker);
    click = LoadSoundFromSamples(set.click);
    locked = LoadSoundFromSamples(set.locked);
    win = LoadSoundFromSamples(set.win);
    death = LoadSoundFromSamples(set.death);
    roar = LoadSoundFromSamples(set.roar);
    scream = LoadSoundFromSamples(set.scream);

    SetSoundVolume(ambient, 0.42f * sfxGain);
    SetSoundVolume(breath, 0.0f);
    PlaySound(ambient);

    TraceLog(LOG_INFO, "Audio: Klaenge uebernommen");
}

void AudioSystem::StopWorker()
{
    if (!workerRunning) return;

    abortSynth = true;
    if (worker.joinable()) worker.join();
    workerRunning = false;
}

void AudioSystem::Unload()
{
    if (!ready) { return; }

    StopWorker();

    if (soundsLoaded)
    {
        UnloadSound(ambient);
        for (Sound& s : footstep) UnloadSound(s);
        for (Sound& s : heartbeat) UnloadSound(s);
        UnloadSound(breath);
        for (Sound& s : monsterStep) UnloadSound(s);
        for (Sound& s : creak) UnloadSound(s);
        UnloadSound(keycard);
        UnloadSound(battery);
        UnloadSound(locker);
        UnloadSound(click);
        UnloadSound(locked);
        UnloadSound(win);
        UnloadSound(death);
        UnloadSound(roar);
        UnloadSound(scream);
        soundsLoaded = false;
    }

    synth.reset();
    CloseAudioDevice();
    ready = false;
}

// ---------------------------------------------------------------------------
//  3D-Positionierung: Distanz -> Lautstaerke, Richtung -> Pan
// ---------------------------------------------------------------------------
void AudioSystem::PlaySpatial(Sound sound, Vector3 source, Vector3 listenerPosition,
                              Vector3 listenerForward, float maxDistance, float volume)
{
    if (!ready || !soundsLoaded) return;

    const float dx = source.x - listenerPosition.x;
    const float dz = source.z - listenerPosition.z;
    const float distance = std::sqrt(dx * dx + dz * dz);

    const float attenuation = std::pow(Clamp(1.0f - distance / maxDistance, 0.0f, 1.0f), 1.5f);

    // Blickrichtung auf die XZ-Ebene projizieren und Rechtsvektor bilden
    Vector3 forward = Vector3{listenerForward.x, 0.0f, listenerForward.z};
    const float forwardLength = std::sqrt(forward.x * forward.x + forward.z * forward.z);
    if (forwardLength > 0.0001f)
    {
        forward.x /= forwardLength;
        forward.z /= forwardLength;
    }
    const Vector3 right = Vector3{-forward.z, 0.0f, forward.x};

    float pan = 0.0f;
    if (distance > 0.001f)
    {
        pan = (dx / distance) * right.x + (dz / distance) * right.z;
        pan = Clamp(pan, -1.0f, 1.0f);
    }

    SetSoundVolume(sound, volume * attenuation * sfxGain);
    SetSoundPan(sound, 0.5f + 0.5f * pan);
    PlaySound(sound);
}

// Den Pan-Anteil aus der Blickrichtung berechnen (XZ-Ebene).
static float PanFor(Vector3 source, Vector3 listenerPosition, Vector3 listenerForward)
{
    const float dx = source.x - listenerPosition.x;
    const float dz = source.z - listenerPosition.z;
    const float distance = std::sqrt(dx * dx + dz * dz);

    Vector3 forward = Vector3{listenerForward.x, 0.0f, listenerForward.z};
    const float forwardLength = std::sqrt(forward.x * forward.x + forward.z * forward.z);
    if (forwardLength > 0.0001f)
    {
        forward.x /= forwardLength;
        forward.z /= forwardLength;
    }
    const Vector3 right = Vector3{-forward.z, 0.0f, forward.x};

    if (distance <= 0.001f) return 0.5f;
    return 0.5f + 0.5f * Clamp((dx / distance) * right.x + (dz / distance) * right.z, -1.0f, 1.0f);
}

void AudioSystem::PlayMonsterStep(Vector3 source, Vector3 listenerPosition,
                                  Vector3 listenerForward)
{
    if (!ready || !soundsLoaded) return;

    const float dx = source.x - listenerPosition.x;
    const float dz = source.z - listenerPosition.z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    if (distance > 24.0f) return;

    const float attenuation = std::pow(Clamp(1.0f - distance / 24.0f, 0.0f, 1.0f), 1.6f);
    Sound& step = monsterStep[RandomInt(0, 1)];

    SetSoundVolume(step, 0.85f * attenuation * sfxGain);
    SetSoundPan(step, PanFor(source, listenerPosition, listenerForward));
    SetSoundPitch(step, RandomRange(0.92f, 1.02f));
    PlaySound(step);
}

void AudioSystem::SetSfxGain(float gain)
{
    sfxGain = Clamp(gain, 0.0f, 1.0f);
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(ambient, 0.42f * sfxGain);
    SetSoundVolume(breath, breathVolume * sfxGain);
}

// ---------------------------------------------------------------------------
//  Update: Ambient-Loop, Herzschlag, Monsteratmen, zufaellige Geraeusche
// ---------------------------------------------------------------------------
void AudioSystem::Update(float dt, Vector3 listenerPosition, Vector3 listenerForward,
                         Vector3 monsterPosition, bool monsterActive, bool monsterVisible)
{
    if (!ready) return;

    // Fertige Hintergrund-Synthese uebernehmen: raylib-Sounds duerfen nur hier
    // im Hauptthread entstehen. Solange nichts bereit ist, laeuft das Spiel
    // stumm weiter (Menue ist sofort bedienbar).
    if (!soundsLoaded)
    {
        if (!synthDone.load()) return;

        if (workerRunning)
        {
            if (worker.joinable()) worker.join();
            workerRunning = false;
        }

        UploadSounds(*synth);
        synth.reset();
        soundsLoaded = true;
    }

    // Ambient endlos weiterlaufen lassen. Nach dem Kreischen wird die Lautstaerke
    // hier zurueckgesetzt (Ducking, siehe PlayJumpscare).
    if (!IsSoundPlaying(ambient))
    {
        SetSoundVolume(ambient, 0.42f * sfxGain);
        PlaySound(ambient);
    }

    const float monsterDistance = HorizontalDistance(listenerPosition, monsterPosition);
    const bool monsterNear = monsterActive && monsterDistance < 26.0f;

    // --- Herzschlag: schneller und lauter, je naeher das Monster ist -------
    if (monsterNear)
    {
        const float proximity = 1.0f - Clamp(monsterDistance / 22.0f, 0.0f, 1.0f);
        const float interval = 1.10f - 0.74f * proximity * proximity;

        heartbeatTimer -= dt;
        if (heartbeatTimer <= 0.0f)
        {
            heartbeatIndex = (heartbeatIndex + 1) % 2;
            SetSoundVolume(heartbeat[heartbeatIndex], (0.15f + 0.75f * proximity) * sfxGain);
            SetSoundPan(heartbeat[heartbeatIndex], 0.5f);
            PlaySound(heartbeat[heartbeatIndex]);
            heartbeatTimer = interval;
        }
    }
    else
    {
        heartbeatTimer = 0.0f;
    }

    // --- Monsteratmen als Positionsklang -----------------------------------
    if (monsterNear)
    {
        const float distance = std::max(monsterDistance, 0.001f);
        // Ohne Sichtlinie liegt eine Wand dazwischen: deutlich leiser, damit
        // man das Monster nicht durch Beton atmen hoert.
        const float wallDamping = monsterVisible ? 1.0f : 0.42f;
        const float attenuation = std::pow(Clamp(1.0f - distance / 26.0f, 0.0f, 1.0f), 1.4f)
                                * wallDamping;

        const float pan = PanFor(monsterPosition, listenerPosition, listenerForward);

        breathVolume += (attenuation * 0.85f - breathVolume) * Clamp(dt * 6.0f, 0.0f, 1.0f);
        SetSoundVolume(breath, breathVolume * sfxGain);
        SetSoundPan(breath, pan);
        if (!IsSoundPlaying(breath)) PlaySound(breath);
    }
    else
    {
        breathVolume = 0.0f;
        SetSoundVolume(breath, 0.0f);
    }

    // --- Zufaellige ferne Geraeusche --------------------------------------
    creakTimer -= dt;
    if (creakTimer <= 0.0f)
    {
        creakTimer = RandomRange(9.0f, 24.0f);
        const int index = RandomInt(0, 2);

        // Irgendwo im Umkreis von ein paar Metern abspielen
        const float angle = RandomRange(0.0f, 2.0f * PI);
        const float radius = RandomRange(4.0f, 12.0f);
        const Vector3 source = Vector3{
            listenerPosition.x + std::sin(angle) * radius,
            listenerPosition.y,
            listenerPosition.z + std::cos(angle) * radius
        };
        PlaySpatial(creak[index], source, listenerPosition, listenerForward, 26.0f, 0.55f);
    }
}

// ---------------------------------------------------------------------------
//  Einmalige Effekte
// ---------------------------------------------------------------------------
void AudioSystem::PlayFootstep(float volume, float pitch)
{
    if (!ready || !soundsLoaded) return;
    const int index = RandomInt(0, 2);
    SetSoundVolume(footstep[index], volume * sfxGain);
    SetSoundPitch(footstep[index], pitch);
    PlaySound(footstep[index]);
}

void AudioSystem::PlayKeycardPickup()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(keycard, 0.6f * sfxGain);
    PlaySound(keycard);
}

void AudioSystem::PlayBatteryPickup()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(battery, 0.55f * sfxGain);
    PlaySound(battery);
}

void AudioSystem::PlayLocker()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(locker, 0.5f * sfxGain);
    PlaySound(locker);
}

void AudioSystem::PlayUiClick()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(click, 0.35f * sfxGain);
    PlaySound(click);
}

void AudioSystem::PlayLockedDoor()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(locked, 0.6f * sfxGain);
    PlaySound(locked);
}

void AudioSystem::PlayWin()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(win, 0.7f * sfxGain);
    SetSoundPan(win, 0.5f);
    PlaySound(win);
}

void AudioSystem::PlayDeath()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(death, 0.9f * sfxGain);
    SetSoundPan(death, 0.5f);
    PlaySound(death);
}

void AudioSystem::PlayJumpscare()
{
    if (!ready || !soundsLoaded) return;
    SetSoundVolume(scream, 1.0f);
    SetSoundPan(scream, 0.5f);
    // Ducking: der Ambient-Loop tritt zurueck, damit der Schrei schneidet.
    SetSoundVolume(ambient, 0.0f);
    PlaySound(scream);
}

void AudioSystem::PlayMonsterRoar(Vector3 monsterPosition, Vector3 listenerPosition,
                                  Vector3 listenerForward)
{
    PlaySpatial(roar, monsterPosition, listenerPosition, listenerForward, 40.0f, 1.0f);
}

void AudioSystem::StopAll()
{
    if (!ready || !soundsLoaded) return;
    StopSound(ambient);
    StopSound(breath);
    StopSound(roar);
    StopSound(death);
    StopSound(scream);
    SetSoundVolume(breath, 0.0f);
    breathVolume = 0.0f;
}
