#pragma once
#include "FretboardState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>

struct FacetMode { double amplitude, decay, stretch; };
struct FacetAttack { short phase, gainDelta; }; // radians and linear gain offset, scaled by 10000
#include "FacetModes.h"


class FacetEngine
{
public:
    static constexpr int firstEditorChannel = 17;
    static constexpr int lastInputChannel = firstEditorChannel + 5;
    struct Expression
    {
        double bend = 1;
        float pressure = 0;
        float timbre = 0;
    };

    static constexpr int naturalHarmonicOrder(int relFret) noexcept
    {
        switch (relFret)
        {
            case 12: return 2;
            case 7:
            case 19: return 3;
            case 5:
            case 24: return 4;
            case 4:
            case 9:
            case 16: return 5;
            case 3:  return 6;
            default: return 0;
        }
    }

    static constexpr int artificialHarmonicOrder(float velocity) noexcept
    {
        return velocity < .50f ? 2 : velocity < .75f ? 3 : velocity < .92f ? 4 : 5;
    }

private:
    enum class Articulation { hostControl, sustain, palmMute, tapping, naturalHarmonic, artificialHarmonic };
    enum class LegatoMode { off, hammerPull, slide };
    struct FretResponse { double brightness, lateLevel, hammer, pull; };
    // Relative fret response in dB; zero entries leave the base response unchanged.
    static constexpr FretResponse response[6] = {
        {}, {-.19516, -.01818, 1.89460, -10.97432}, {},
        {-.13312, .18102, -2.76431, -5.88920}, {},
        {-1.30278, -.14732, -.85627, -9.01322}
    };
    static int fittedDistance(int fret) { return std::clamp(fret - 5, 0, 7); }
    static double fretDecay(double decay, int string, int fret)
    {
        // Relative RMS is measured across windows whose centres are 290 ms apart.
        return std::max(.05, decay - response[string].lateLevel * fittedDistance(fret) / (8.68589 * .29));
    }
    using PickupWeights = std::array<double, 48>;
    std::array<std::array<PickupWeights, 25>, 6> neckWeights{};
    float pickupMix = 0;
    struct Mode
    {
        std::complex<double> wave{}, step{};
        double slideColour = 1, colourStart = 1, colourTarget = 1, crossingLift = 0;
        double neckDelta = 0, slideStart = 0, slideTarget = 0;
        double frequency = 0, decay = 0, attackDelta = 0, expressionGain = 1;
    };
    struct Voice
    {
        std::array<Mode, 48> modes{};
        struct RingingMode { std::complex<double> wave{}, step{}; };
        std::array<RingingMode, 48> outgoing{};
        int slideAge = 0, slideLength = 0, slideFromNote = -1;
        double fingerStart = 0, fingerNote = 0, soundingStart = 0, soundingNote = 0;
        double crownTarget = 0, crownMix = 0, crownLow = 0;
        std::array<std::complex<double>, 3> fretContact{};
        double contactDip = 0;
        double rubPhase = 0, rubStep = 0, rubStepTarget = 0, rubPulseGain = 1;
        double rubGain = 0, rubTarget = 0, rubStrength = 0, rubLow = 0, rubBand = 0;
        std::uint32_t rubRandom = 1;
        double endLengthRatio = 1; // Target vibrating length relative to the start.
        int contactSamples = 0;
        double contactProgress = 0, contactStep = 0;
        int note = -1, channel = 0;
        int transitionChannel = 0;
        float nextSlideMs = 0; // Zero requests a hammer/pull, positive requests a slide.
        bool dedicated = false;
        bool held = false;
        bool expressive = false, pedalHeld = false;
        Expression expression;
        double timbre = 0;
        Articulation articulation = Articulation::hostControl;
        int harmonicOrder = 1;
        std::array<float, 25> pressed{}; // Per-fret velocities on a dedicated string channel.
        float velocity = 0.8f;
        double muteJitter = 1.0;
        double pitchDrop = 0.0;
        int pitchDropAge = 0;
        double pickNoiseGain = 0.0, pickNoiseLow = 0.0, pickNoiseBand = 0.0;
        double voiceOnsetStep = 1.0;
        uint64_t lastPluckSample = 0;
        bool upstroke = false;
        uint8_t lastAttackIndex = 0;
        std::uint32_t pluckRandom = 1;
        double envelope = 0;
        int remaining = 0, age = 0, segment = 0, boundary = 0;
        const short (*contour)[12] = nullptr;
        std::array<double, 12> contourGain{}, contourStep{};
        int contourFrame = 0, contourBoundary = 0;
        unsigned nextPluck = 0;
        double attackMix = 0, attackFall = 1, onsetGain = 0;
        const double* gains = nullptr;
        double sustainGain = 1, gainStep = 0;
        double lastSignal = 0, retriggerTail = 0;
    };
    std::array<Voice, 6> voices{};
    std::array<double, lastInputChannel> bends{};
    std::array<int, lastInputChannel> wheelValues{};
    Expression zoneExpression;
    int bendRange = 2;
    std::array<int, 6> openMidi{41, 45, 48, 55, 60, 64};
    double rate = 48000, release = 1, retriggerDecay = 1;
    double attackDecay = 1, pullDecay = 1, onsetStep = 1, timbreStep = 1;
    double pitchDropDecay = 1, pickNoiseDecay = 1, pickNoiseHpStep = 0, pickNoiseLpStep = 0;
    double crownFilterStep = 1, crownMixStep = 1, contactRecovery = 1;
    std::array<double, std::tuple_size_v<decltype(Voice::modes)>> risingCrownShape{};
    std::array<std::complex<double>, 3> fretContactStep{};
    float mute = 0, slideMs = 0;
    int handPosition = 0;
    int capoFret = 0;
    Articulation selected = Articulation::hostControl;
    int lockedString = -1;
    bool melodyFirst = false;
    struct LastMelodyNote { int string = -1; uint64_t sample = 0; };
    std::array<LastMelodyNote, lastInputChannel> lastMelody{};
    uint64_t sampleClock = 0;
    double rubHighPassStep = 0, rubLowPassStep = 0;
    LegatoMode legato = LegatoMode::hammerPull;
    struct LegatoHold { uint64_t order = 0; float duration = 0; };
    std::array<std::array<LegatoHold, 2>, lastInputChannel> legatoHolds{};
    uint64_t legatoHoldOrder = 0;
    int heldLegatoKey = -1;
    float heldSlideMs = 0.f;

    void updateLegatoHold() noexcept
    {
        uint64_t latest = 0;
        heldLegatoKey = -1;
        heldSlideMs = 0.f;
        for (const auto& channel : legatoHolds)
            for (size_t i = 0; i < channel.size(); ++i)
                if (channel[i].order > latest)
                {
                    latest = channel[i].order;
                    heldLegatoKey = i == 0 ? holdHammerKey : holdSlideKey;
                    heldSlideMs = channel[i].duration;
                }
    }

    LegatoMode effectiveLegato() const noexcept
    {
        if (strumEnabled) return LegatoMode::off;
        return heldLegatoKey == holdHammerKey ? LegatoMode::hammerPull
             : heldLegatoKey == holdSlideKey ? LegatoMode::slide : legato;
    }
    struct StrumNote
    {
        int note = -1, channel = 0, delay = 0;
        float velocity = 0;
        bool upstroke = false;
    };
    std::array<std::array<float, 128>, 7> chord{};
    std::array<StrumNote, 6> stroke{};
    bool strumEnabled = false;
    Articulation strumArticulation = Articulation::hostControl;
    float strumMs = 32.f;
    int strumRange = 0;

    Articulation effectiveArticulation() const noexcept
    {
        return strumEnabled ? strumArticulation : selected;
    }

    bool isPlayableFret(int fret, Articulation articulation) const noexcept
    {
        if (fret < capoFret || fret > 24) return false;
        if (articulation == Articulation::naturalHarmonic)
            return naturalHarmonicOrder(fret - capoFret) > 0;
        return true;
    }

    int fretCost(int fret) const noexcept
    {
        if (fret == capoFret) return 0;
        if (handPosition == 0) return fret - capoFret;
        const int effPos = std::max(handPosition, capoFret);
        if (fret < effPos) return 20 + (effPos - fret) * 4;
        if (fret > effPos + 4) return 20 + (fret - effPos - 4) * 4;
        return fret - effPos;
    }

    void startStrum(bool upstroke, float velocity, int range)
    {
        // 0 spans all six strings. 1..4 select triples, 5..7 select quartets.
        const int low = range == 0 ? 0 : (range - 1) % 4;
        const int high = range == 0 ? 5 : low + (range <= 4 ? 2 : 3);
        struct Voicing
        {
            std::array<int, 6> notes{-1, -1, -1, -1, -1, -1};
            int count = 0, cost = -1;
        };
        Voicing fixed;
        fixed.cost = 0;
        unsigned fixedMask = 0;
        for (int s = 0; s < 6; ++s)
            for (int note = openMidi[s] + 24; note >= openMidi[s] + capoFret; --note)
                if (chord[s + 1][note] > 0.f)
                {
                    fixed.notes[s] = note;
                    fixedMask |= 1u << s;
                    ++fixed.count;
                    break;
                }

        // Keep the least costly voicing for each occupied-string mask. Descending
        // masks let each pitch contribute at most once to a candidate voicing.
        std::array<Voicing, 64> voicings{};
        voicings[fixedMask] = fixed;
        for (int note = 36; note <= 127; ++note)
        {
            if (chord[0][note] == 0.f) continue;
            for (int mask = 62; mask >= 0; --mask)
            {
                const auto& current = voicings[mask];
                if (current.cost < 0) continue;
                for (int s = 0; s < 6; ++s)
                {
                    const unsigned bit = 1u << s;
                    const int fret = note - openMidi[s];
                    if ((mask & bit) || fret < capoFret || fret > 24) continue;
                    auto& next = voicings[mask | bit];
                    const int cost = current.cost + fretCost(fret);
                    if (next.cost >= 0 && next.cost <= cost) continue;
                    next = current;
                    next.notes[s] = note;
                    next.cost = cost;
                    ++next.count;
                }
            }
        }
        const auto& best = *std::max_element(voicings.begin(), voicings.end(), [](const Voicing& a, const Voicing& b)
        {
            return a.count != b.count ? a.count < b.count : a.cost > b.cost;
        });
        stroke = {};
        const double spacing = rate * .001 * strumMs / 5;
        // Keep soft sweeps light and give hard strokes more excitation headroom.
        const float drive = velocity * (1.f + .75f * velocity * velocity);
        for (int distance = 0; distance <= high - low; ++distance)
        {
            const int s = upstroke ? high - distance : low + distance;
            const int note = best.notes[s];
            const int channel = (fixedMask & (1u << s)) ? s + 2 : 1;
            if (voices[s].note != note || voices[s].channel != channel)
                voices[s].held = false;
            if (note < 0) continue;
            const float touch = .70f + .30f * chord[channel - 1][note];
            const float accent = 1.f - .055f * distance;
            stroke[s] = {note, channel, static_cast<int>(std::lround(distance * spacing)), drive * touch * accent, upstroke};
        }
    }

    void releaseStrumNotes(int channel, int note)
    {
        if (channel < 1 || channel > 7) return;
        if (note < 0) chord[channel - 1].fill(0);
        else chord[channel - 1][note] = 0.f;
        for (auto& pending : stroke)
            if (pending.channel == channel && (note < 0 || pending.note == note))
                pending = {};
    }

    static double nextSignedRandom(std::uint32_t& state) noexcept
    {
        if (state == 0) state = 0x6d2b79f5u;
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<double>(state >> 8) / 8388608.0 - 1.0;
    }

    double effectiveMuteDepth(const Voice& v) const noexcept
    {
        if (v.articulation == Articulation::tapping || v.articulation == Articulation::sustain)
            return 0.0;
        if (v.articulation == Articulation::palmMute)
            return mute > 0.001f ? 0.28 + 0.72 * static_cast<double>(mute) : 0.68;
        return static_cast<double>(mute);
    }

    void tune(Voice& v)
    {
        const int s = static_cast<int>(&v - voices.data());
        const double bend = bendFor(v) * (1.0 + v.pitchDrop);
        const double muteDepth = effectiveMuteDepth(v);
        const double velOpen = std::clamp((static_cast<double>(v.velocity) - 0.30) / 0.70, 0.0, 1.0);
        // Stronger picks briefly push against the palm edge, opening decay and bite.
        const double dynMute = muteDepth > 0.0
            ? std::clamp(muteDepth * (1.12 - 0.32 * velOpen) * v.muteJitter, 0.0, 1.25)
            : 0.0;
        const double stringScale = 1.0 - 0.18 * (static_cast<double>(s) / 5.0);
        const double baseMuteDamp = dynMute > 0.0 ? (5.5 + 11.5 * dynMute) * stringScale : 0.0;

        for (size_t h = 0; h < v.modes.size(); ++h)
        {
            auto& mode = v.modes[h];
            const double hz = mode.frequency * bend;
            // Bridge contact leaves a pitched thump after the bright pick transient.
            double damping = mode.decay;
            // Ease the decay of the ringing fundamental and low partials during travel.
            if (v.slideLength > 0 && hz < 1400.)
                damping *= 1. - .80 * std::clamp((1400. - hz) / 900., 0., 1.)
                                      * std::min(1., v.slideAge / (.050 * rate));
            if (v.harmonicOrder > 1)
            {
                const double node = std::sin(3.141592653589793 * static_cast<double>(h + 1) / v.harmonicOrder);
                if ((h + 1) % v.harmonicOrder != 0)
                    damping += node * node * ((v.articulation == Articulation::artificialHarmonic ? 34. : 28.) + .028 * hz);
                else
                    // Flesh at the node has a finite width: it absorbs the upper partials of
                    // the harmonic itself, so the tone collapses towards its lowest mode.
                    damping += (v.articulation == Articulation::artificialHarmonic ? 3.0 : 2.0)
                               * (static_cast<double>(h + 1) / v.harmonicOrder - 1);
            }
            if (dynMute > 0.0)
            {
                // Harmonic-order + saturating frequency damping preserves low-string chug
                // and keeps upper-register fundamentals from collapsing into dry clicks.
                const double freqTerm = 0.011 * hz / (1.0 + hz / 2800.0);
                damping += baseMuteDamp + dynMute * (4.2 * static_cast<double>(h) + freqTerm);
            }
            if (v.expressive)
            {
                const float pressure = std::min(1.f, v.expression.pressure + zoneExpression.pressure);
                damping += pressure * (4 + .006 * hz);
                mode.expressionGain = std::clamp((.49 * rate - hz) / (.04 * rate), 0., 1.);
            }
            mode.step = std::polar(std::exp(-damping / rate), 6.283185307179586 * hz / rate);
            if (!v.expressive && hz >= .49 * rate) mode.wave = {};
        }
    }

    double bendFor(const Voice& v) const noexcept
    {
        return v.expressive ? v.expression.bend * zoneExpression.bend : bends[v.channel - 1];
    }

    double mpeTimbre(const Voice& v) const noexcept
    {
        return std::clamp(v.expression.timbre + zoneExpression.timbre, -1.f, 1.f);
    }

    void exciteFretContact(Voice& v, int string, double crossings, double fretsPerSecond)
    {
        // Project the remaining string displacement and velocity onto a newly
        // exposed crown, one semitone farther from the bridge on a down-slide.
        constexpr double lengthChange = 1. - .9438743126816935;
        double displacement = 0, energy = 0;
        for (size_t h = 0; h < v.modes.size(); ++h)
        {
            const auto wave = v.modes[h].wave;
            energy += std::norm(wave);
            displacement += (wave.imag() + .25 * wave.real())
                          * std::sin(3.141592653589793 * (h + 1) * lengthChange);
        }
        const double ringing = std::sqrt(energy);
        const double speed = std::sqrt(fretsPerSecond / (fretsPerSecond + 55.));
        const double force = ringing * std::tanh((string < 3 ? 2. : 1.) * displacement / (ringing + 1.e-12));
        const double impulse = force * speed * std::sqrt(crossings) * (string < 3 ? .60 : .16);
        // Short, damped bridge/string responses to the support handover.
        // The excitation dies with the string, including a softly picked long note.
        constexpr double weights[] = {1., .65, .35};
        for (size_t i = 0; i < v.fretContact.size(); ++i)
            v.fretContact[i] += impulse * weights[i];
        v.contactDip = std::min(.28, v.contactDip + .16 * speed * crossings);
    }

    // An advancing crown intercepts the old sounding span at 1 - 2^(-1/12).
    // Modal quadrature gives a signed local motion proxy. Its magnitude follows
    // the ringing string, so a quiet tail produces a correspondingly small impact.
    void catchRisingCrown(Voice& v, double fretsPerSecond)
    {
        double motion = 0.;
        for (size_t h = 0; h < risingCrownShape.size(); ++h)
            motion += risingCrownShape[h] * v.modes[h].wave.real();
        const double impulse = .12 * motion * std::sqrt(fretsPerSecond / (55. + fretsPerSecond));
        v.fretContact[0] += impulse;
        v.fretContact[1] += .45 * impulse;
        v.fretContact[2] += .18 * impulse;
    }

    void changeFret(Voice& v, int string, int note, float velocity)
    {
        v.articulation = selected;
        v.velocity = std::clamp(velocity, 0.05f, 1.f);
        v.pitchDrop = 0.0;
        v.pitchDropAge = 0;
        v.pickNoiseGain = 0.0;
        const bool tapping = selected == Articulation::tapping;
        const bool artHarm = selected == Articulation::artificialHarmonic;
        if (!artHarm) v.harmonicOrder = 1;
        else if (v.harmonicOrder <= 1) v.harmonicOrder = artificialHarmonicOrder(velocity);
        const int baseOpen = openMidi[static_cast<size_t>(string)];
        const int minPlayable = baseOpen + capoFret;
        const int playedFret = note - baseOpen;
        const float duration = v.transitionChannel == v.channel ? v.nextSlideMs : activeSlideMs();
        v.transitionChannel = 0;
        if (!tapping && duration > 0 && note > minPlayable && v.note > minPlayable)
        {
            const int fret = std::clamp(note - baseOpen, 0, 5);
            const double fundamental = 440 * std::exp2((note - 69) / 12.0);
            const double interval = note - (v.slideLength ? v.soundingNote : v.note);
            // Levels are relative to each string's pre-slide sustain.
            // Indices run from the low F to the high E. Bound the tilt for long shifts.
            constexpr double upTilt[] = { 2., -10., -14., -9., -.5, -4. };
            constexpr double downTilt[] = { 1., 12., 15., 13., 6., 15. };
            const double amount = std::min(1., std::abs(interval) / 7.);
            const double lowDb = interval > 0 ? -1.5 : .5;
            const double tilt = interval > 0 ? upTilt[string] : downTilt[string];
            for (size_t h = 0; h < v.modes.size(); ++h)
            {
                auto& mode = v.modes[h];
                const double upper = std::clamp((fundamental * (h + 1) - 1450.) / 550., 0., 1.);
                mode.crossingLift = amount * (.16 + .65 * upper);
                // On the plain strings a sliding contact suppresses the second and
                // third partials differently. Apply the observed tilt to ringing modes.
                const double plainWeight = std::clamp((string - 2.) / 3., 0., 1.);
                const double contactDb = (h == 1 ? -13. : h == 2 ? -18. : 0.) * plainWeight
                                       * std::min(1., std::abs(interval));
                mode.colourStart = mode.slideColour;
                mode.colourTarget = std::pow(10., (amount * (lowDb + upper * tilt) + contactDb) / 20.);
                mode.slideStart = mode.frequency;
                const auto& target = facetModes[string][fret][h];
                mode.slideTarget = fundamental * (h + 1) * (1 + target.stretch);
                mode.decay = fretDecay(target.decay, string, playedFret);
            }
            // An interrupted gesture starts at the current contact, including mid-transfer.
            v.rubStrength = (string < 3 ? .033 : .009) * std::clamp(double(velocity), 0., 1.);
            if (v.rubGain == 0.)
            {
                v.rubPhase = v.rubStep = v.rubStepTarget = v.rubTarget = 0.;
                v.rubLow = v.rubBand = 0.;
                v.rubPulseGain = 1.;
                // Seed each new gesture deterministically. Interrupted slides keep their state.
                v.rubRandom = (std::uint32_t(sampleClock) ^ (0x9e3779b9u * (string + 1))) | 1u;
            }
            v.fingerStart = v.fingerNote = v.slideLength ? v.fingerNote : v.note;
            v.soundingStart = v.soundingNote = v.slideLength ? v.soundingNote : v.note;
            v.endLengthRatio = std::exp2((v.fingerStart - note) / 12.);
            v.slideFromNote = static_cast<int>(std::lround(v.fingerStart));
            v.slideAge = 0;
            v.slideLength = std::max(1, static_cast<int>(std::lround(rate * duration * .001)));
            v.note = note;
            tune(v);
            return;
        }
        v.slideLength = 0;
        v.slideFromNote = -1;
        if (artHarm) v.harmonicOrder = artificialHarmonicOrder(velocity);
        const bool hammer = note > v.note;
        const int distance = std::abs(note - v.note);
        const int fret = std::clamp(note - baseOpen, 0, 5);
        const double fundamental = 440 * std::exp2((note - 69) / 12.0);
        // Shortening the string transfers part of its ringing motion. A pull
        // also releases a lateral displacement near the departing fingertip.
        const double contact = 1 - std::exp2(-distance / 12.0);
        // Finger contact damps the higher partials relative to a picked note.
        // Normalize the spectral change so velocity still controls excitation energy.
        // A light lift rounds the attack more than a deliberate lateral pull.
        const double fingerDamping = hammer ? .44 : .60 * std::max(0.0, 1.0 - velocity / .75);
        // A gentle lift transfers ringing motion. A firmer sideways pull adds
        // a short, bright front to the note, strongest above the third partial.
        const double strength = std::clamp((velocity - .37) / .54, 0.0, 1.0);
        const double pressure = strength * strength;
        const double releaseAccent = pressure * pressure;
        const double upperGain = tapping ? 1. : std::pow(10., (hammer ? response[string].hammer : response[string].pull) / 20.);
        const double excitationGain = std::pow(10., response[string].brightness * fittedDistance(playedFret) / 20.);
        double energyBefore = 0, energyAfter = 0, outgoingSample = 0;
        const double outgoingGain = v.contactSamples ? 1 - v.onsetGain : 0;
        for (size_t h = 0; h < v.modes.size(); ++h)
        {
            auto& mode = v.modes[h];
            const auto& fit = facetModes[string][fret][h];
            const double harmonic = h + 1.0;
            double gain = v.envelope * v.onsetGain * v.sustainGain * (1 + v.attackMix * mode.attackDelta);
            if (h < v.contourGain.size()) gain *= v.contourGain[h];
            auto& old = v.outgoing[h];
            // Fold unfinished contact into the next transition on a fast trill.
            old.wave = mode.wave * (gain * (1 + pickupMix * mode.neckDelta)) + old.wave * outgoingGain;
            mode.neckDelta = neckWeights[string][playedFret][h];
            old.step = mode.step;
            mode.slideColour = 1;
            outgoingSample += old.wave.imag();
            // A longer string inherits only the motion of its previously
            // vibrating section. The modal overlap falls with harmonic index.
            const double angle = harmonic * contact * 3.141592653589793;
            const double overlap = hammer ? 1.0 : std::sin(angle) / angle;
            mode.wave *= gain * (hammer ? .78 : .67 * (1 - contact) * overlap) / (1 + .025 * h);
            const double profile = hammer ? .38 / (1 + .16 * h)
                : .55 * std::sin(harmonic * contact * 3.141592653589793)
                    / (harmonic * std::sin(contact * 3.141592653589793));
            mode.wave += (h >= 3 ? excitationGain : 1.) * fit.amplitude * velocity * (hammer && tapping ? tapProfile(h, velocity) : profile);
            const double power = std::norm(mode.wave);
            const double upperMix = std::clamp((harmonic - 2.0) / 3.0, 0.0, 1.0);
            double fingerGain = (1 - upperMix * fingerDamping) * (h >= 3 ? upperGain : 1.);
            if (v.harmonicOrder > 1 && (h + 1) % v.harmonicOrder != 0)
                fingerGain *= artHarm ? .08 : .05;
            mode.wave *= fingerGain;
            energyBefore += power;
            energyAfter += power * fingerGain * fingerGain;
            mode.frequency = fundamental * harmonic * (1 + fit.stretch);
            mode.decay = fretDecay(fit.decay, string, playedFret);
            // Finger release can give the upper partials a brief accent before
            // the softer sustained spectrum emerges. Scale it with the release.
            const double high = std::clamp((mode.frequency - 1200) / 2400, 0.0, 1.0);
            mode.attackDelta = hammer ? .07 + .04 * high
                                      : .08 + releaseAccent * (2.35 + 13.0 * upperMix);
        }
        if (energyAfter > 0 && v.harmonicOrder == 1)
        {
            const double gain = std::sqrt(energyBefore / energyAfter);
            for (auto& mode : v.modes) mode.wave *= gain;
        }
        v.note = note;
        v.remaining = static_cast<int>(rate * 20);
        v.age = 0;
        v.boundary = v.contourBoundary = -1;
        v.contourStep.fill(0);
        v.contourGain.fill(1);
        v.sustainGain = v.envelope = 1;
        v.attackMix = 1;
        v.attackFall = hammer ? attackDecay : pullDecay;
        v.gainStep = v.onsetGain = 0;
        const double seconds = std::clamp((hammer ? 1.0 : 1.5) / fundamental, .0025, .009);
        v.contactSamples = std::max(1, static_cast<int>(std::lround(rate * seconds)));
        v.contactProgress = 0;
        v.contactStep = 1.0 / v.contactSamples;
        v.retriggerTail = v.lastSignal - outgoingSample;
        tune(v);
    }

    // A fingertip impact excites the string in phase. A firmer contact
    // retains more high partials than a soft tap.
    static double tapProfile(size_t harmonicIndex, float velocity)
    {
        return .72 / (1 + (.32 - .20 * velocity) * harmonicIndex);
    }

public:
    inline static constexpr int open[6] = {41, 45, 48, 55, 60, 64};
    void setStringTuning(int s, int midiNote) noexcept
    {
        if (s < 0 || s >= 6) return;
        const int newOpen = std::clamp(midiNote, 28, 76);
        const int oldOpen = openMidi[s];
        if (newOpen == oldOpen) return;
        openMidi[s] = newOpen;

        // Held MIDI keys keep their pitch when a tuning automation moves the frets.
        auto& voice = voices[s];
        const auto oldPressed = voice.pressed;
        voice.pressed.fill(0);
        for (int fret = 0; fret <= 24; ++fret)
        {
            const int newFret = oldOpen + fret - newOpen;
            if (newFret >= capoFret && newFret <= 24) voice.pressed[newFret] = oldPressed[fret];
        }
        if (voice.note < newOpen + capoFret || voice.note > newOpen + 24)
        {
            voice.held = false;
            voice.pedalHeld = false;
            voice.pressed.fill(0);
        }
    }
    void setCapo(int fret) noexcept
    {
        const int clamped = std::clamp(fret, 0, 12);
        if (clamped == capoFret) return;
        capoFret = clamped;
        for (int s = 0; s < 6; ++s)
        {
            auto& voice = voices[s];
            for (int f = 0; f < capoFret; ++f) voice.pressed[static_cast<size_t>(f)] = 0.f;
            if (voice.note >= 0 && voice.note < openMidi[static_cast<size_t>(s)] + capoFret)
            {
                voice.held = false;
                voice.pedalHeld = false;
                voice.pressed.fill(0);
            }
        }
    }
    int currentCapo() const noexcept { return capoFret; }
    int stringOpenMidi(int s) const noexcept
    {
        return (s >= 0 && s < 6) ? openMidi[static_cast<size_t>(s)] : 41;
    }
    void setHandPosition(int pos) noexcept { handPosition = std::clamp(pos, 0, 20); }
    void setMelodyFirst(bool enabled) noexcept
    {
        if (melodyFirst != enabled) lastMelody = {};
        melodyFirst = enabled;
    }
    int currentHandPosition() const noexcept { return handPosition; }
    void setLegatoMode(int mode, float customSlideMs = 140.f) noexcept
    {
        const int m = std::clamp(mode, 0, static_cast<int>(LegatoMode::slide));
        legato = static_cast<LegatoMode>(m);
        slideMs = (m >= 2) ? std::clamp(customSlideMs, 40.f, 320.f) : 0.f;
    }
    int activeArticulation() const noexcept { return static_cast<int>(effectiveArticulation()); }
    int baseLegatoMode() const noexcept { return static_cast<int>(legato); }
    int activeLegatoMode() const noexcept { return static_cast<int>(effectiveLegato()); }
    int activeHoldLegatoKey() const noexcept { return heldLegatoKey; }
    float activeSlideMs() const noexcept { return heldLegatoKey < 0 ? slideMs : heldSlideMs; }
    void releaseLegatoHolds(int channel, int note = -1) noexcept
    {
        if (channel < 1 || channel > static_cast<int>(legatoHolds.size())) return;
        auto& holds = legatoHolds[static_cast<size_t>(channel - 1)];
        if (note < 0)
        {
            if (holds[0].order == 0 && holds[1].order == 0) return;
            holds = {};
        }
        else if (isHoldLegatoKey(note))
        {
            auto& hold = holds[note == holdHammerKey ? 0 : 1];
            if (hold.order == 0) return;
            hold = {};
        }
        else return;
        updateLegatoHold();
    }
    FretboardStringView stringView(int s) const noexcept
    {
        FretboardStringView out;
        if (s < 0 || s >= 6) return out;
        const auto& v = voices[s];
        const int baseOpen = openMidi[static_cast<size_t>(s)];
        uint32_t mask = 0;
        for (int f = 0; f <= 24; ++f)
            if (v.pressed[static_cast<size_t>(f)] > 0.f) mask |= (1u << static_cast<unsigned>(f));
        out.pressedMask = mask;
        if (v.note < 0) return out;
        out.activeFret = std::clamp(v.note - baseOpen, 0, 24);
        out.held = v.held;
        out.harmonicOrder = v.harmonicOrder;
        if (v.held) out.pressedMask |= (1u << static_cast<unsigned>(out.activeFret));
        out.level = std::clamp(static_cast<float>(std::abs(v.lastSignal) * 2.8 + (v.held ? 0.16 : 0.0) * v.envelope), 0.f, 1.f);
        out.bendSemitones = static_cast<float>(12.0 * std::log2(bendFor(v)));
        if (v.slideLength > 0 && v.slideFromNote >= baseOpen)
        {
            out.slideFromFret = std::clamp(v.slideFromNote - baseOpen, 0, 24);
            out.slideProgress = std::clamp(v.note == v.slideFromNote ? 0.f : static_cast<float>((v.fingerNote - v.slideFromNote) / (v.note - v.slideFromNote)), 0.f, 1.f);
        }
        return out;
    }
    void reset()
    {
        lastMelody = {};
        sampleClock = 0;
        lockedString = -1;
        voices = {};
        for (size_t s = 0; s < voices.size(); ++s)
        {
            voices[s].pluckRandom = (0x9e3779b9u * static_cast<std::uint32_t>(s + 1) + 0x7f4a7c15u) | 1u;
            voices[s].voiceOnsetStep = onsetStep;
        }
        chord = {};
        stroke = {};
        strumArticulation = Articulation::hostControl;
        bends.fill(1);
        wheelValues.fill(8192);
        zoneExpression = {};
        slideMs = 0;
        selected = Articulation::hostControl;
        legato = LegatoMode::hammerPull;
        legatoHolds = {};
        legatoHoldOrder = 0;
        updateLegatoHold();
    }
    void prepare(double sampleRate)
    {
        rate = sampleRate;
        rubHighPassStep = -std::expm1(-2. * 3.141592653589793 * 1350. / rate);
        rubLowPassStep = -std::expm1(-2. * 3.141592653589793 * std::min(7600., .22 * rate) / rate);
        constexpr double crownOffset = 1. - .9438743126816935;
        for (size_t h = 0; h < risingCrownShape.size(); ++h)
            risingCrownShape[h] = std::sin(3.141592653589793 * (h + 1) * crownOffset);
        crownFilterStep = -std::expm1(-2. * 3.141592653589793 * 950. / rate);
        crownMixStep = -std::expm1(-1. / (.0015 * rate));
        contactRecovery = std::exp(-1. / (.0012 * rate));
        constexpr double contactHz[] = {1650., 3100., 5200.};
        constexpr double contactSeconds[] = {.0032, .0018, .0009};
        for (size_t i = 0; i < fretContactStep.size(); ++i)
            fretContactStep[i] = std::polar(std::exp(-1. / (contactSeconds[i] * rate)),
                                          2. * 3.141592653589793 * contactHz[i] / rate);
        for (int s = 0; s < 6; ++s)
            for (int fret = 0; fret <= 24; ++fret)
            {
                const double phase = 3.141592653589793 * std::exp2(fret / 12.);
                // Nominal pickup centres relative to open scale length.
                const double bridgePosition = .065 - .004 * s;
                for (int h = 0; h < 48; ++h)
                {
                    const double angle = phase * (h + 1);
                    const double bridge = std::sin(angle * bridgePosition);
                    const double neck = std::sin(angle * .245);
                    // Regularised ratio avoids amplifying nulls in the bridge pickup response.
                    const double gain = (bridgePosition / .245) * neck * bridge / (bridge * bridge + .0064);
                    neckWeights[s][fret][h] = std::clamp(gain, -2., 2.) - 1.;
                }
            }
        release = std::exp(-1 / (.018 * rate));
        attackDecay = std::exp(-1 / (.028 * rate));
        pullDecay = std::exp(-1 / (.021 * rate));
        onsetStep = 1 / (.001 * rate);
        retriggerDecay = std::exp(-1 / (.0015 * rate));
        timbreStep = 1 - std::exp(-1 / (.008 * rate));
        pitchDropDecay = std::exp(-16. / (.018 * rate));
        pickNoiseDecay = std::exp(-1. / (.0042 * rate));
        pickNoiseHpStep = -std::expm1(-2. * 3.141592653589793 * 950. / rate);
        pickNoiseLpStep = -std::expm1(-2. * 3.141592653589793 * std::min(4600., .20 * rate) / rate);
        reset();
    }
    void setMute(float amount)
    {
        amount = std::clamp(amount, 0.f, 1.f);
        if (amount == mute) return;
        const float previous = mute;
        mute = amount;
        // Turning the Palm Mute knob/CC up after a Sustain keyswitch restores continuous host control.
        if (amount > 0.01f && previous <= 0.01f)
        {
            auto& active = strumEnabled ? strumArticulation : selected;
            if (active == Articulation::sustain)
                active = Articulation::hostControl;
        }
        for (auto& v : voices)
            if (v.note >= 0 && (v.articulation == Articulation::hostControl || v.articulation == Articulation::palmMute))
                tune(v);
    }
    void setBendRange(int semitones)
    {
        semitones = std::clamp(semitones, 1, 24);
        if (bendRange == semitones) return;
        bendRange = semitones;
        for (int ch = 1; ch <= 16; ++ch)
            if (wheelValues[ch - 1] != 8192) pitchWheel(ch, wheelValues[ch - 1]);
    }
    void pitchWheel(int channel, int value)
    {
        wheelValues[channel - 1] = value;
        const double fraction = (value - 8192) / (value < 8192 ? 8192.0 : 8191.0);
        bends[channel - 1] = std::exp2(fraction * bendRange / 12.0);
        for (auto& v : voices) if (v.note >= 0 && v.channel == channel && !v.expressive) tune(v);
    }

    int mpeNoteOn(int channel, int note, float velocity, const Expression& expression, int target = -1)
    {
        int best = -1, cost = 10000;
        for (int s = 0; s < 6; ++s)
        {
            if (target >= 0 && s != target) continue;
            const int fret = note - openMidi[s];
            if (!isPlayableFret(fret, effectiveArticulation())) continue;
            const auto& v = voices[s];
            const bool retrigger = v.expressive && v.held && v.channel == channel && v.note == note;
            const int score = fretCost(fret) + (retrigger ? -256 : v.held && v.note >= 0 ? 128 : 0);
            if (score < cost) { best = s; cost = score; }
        }
        if (best < 0) return -1;
        auto& v = voices[best];
        v.dedicated = false;
        v.pressed.fill(0);
        pluck(best, channel, note, velocity, selected, &expression);
        return best;
    }

    void mpeNoteOff(int channel, int note, bool sustain)
    {
        for (auto& v : voices)
            if (v.expressive && v.note >= 0 && v.held && !v.pedalHeld
                && (channel == 0 || v.channel == channel) && (note < 0 || v.note == note))
            {
                v.pedalHeld = sustain;
                v.held = sustain;
            }
    }

    void releaseMpePedal()
    {
        for (auto& v : voices)
            if (v.pedalHeld) v.pedalHeld = v.held = false;
    }

    void updateMpeExpression(int channel, const Expression& expression)
    {
        for (auto& v : voices)
        {
            // After key-up, controller changes belong to the next note.
            if (!v.expressive || v.note < 0 || !v.held || v.pedalHeld || v.channel != channel) continue;
            const bool retune = expression.bend != v.expression.bend || expression.pressure != v.expression.pressure;
            v.expression = expression;
            if (retune) tune(v);
        }
    }

    void setMpeZoneExpression(const Expression& expression)
    {
        const bool retune = expression.bend != zoneExpression.bend || expression.pressure != zoneExpression.pressure;
        zoneExpression = expression;
        if (retune)
            for (auto& v : voices)
                if (v.expressive && v.note >= 0) tune(v);
    }

    void silenceMpeNotes(int channel)
    {
        for (auto& v : voices)
            if (v.expressive && (channel == 0 || v.channel == channel))
            {
                v.pedalHeld = v.held = false;
                v.note = -1;
            }
    }
    void off(int channel, int note, float releaseVelocity = 0, bool interpretKeyswitch = true)
    {
        if (note < 0) releaseLegatoHolds(channel);
        if (interpretKeyswitch && isHoldLegatoKey(note))
        {
            releaseLegatoHolds(channel, note);
            return;
        }
        if (strumEnabled) releaseStrumNotes(channel, note);
        for (int s = 0; s < 6; ++s)
        {
            auto& v = voices[s];
            if (note < 0 && v.transitionChannel == channel) v.transitionChannel = 0;
            if (v.channel != channel) continue;
            const int baseOpen = openMidi[static_cast<size_t>(s)];
            const bool currentFret = note == v.note && note >= baseOpen + capoFret && note <= baseOpen + 24;
            // With no release velocity, model a light lift of the departing finger.
            const float lift = releaseVelocity > 0 ? releaseVelocity
                             : currentFret ? .45f * v.pressed[note - baseOpen] : 0;
            if (note < 0) v.pressed.fill(0);
            else if (note >= baseOpen + capoFret && note <= baseOpen + 24) v.pressed[note - baseOpen] = 0;
            if (note >= 0 && note != v.note) continue;
            bool returnedToHeldFret = false;
            if (note >= 0 && v.dedicated && v.held
                && selected != Articulation::naturalHarmonic
                && v.articulation != Articulation::naturalHarmonic
                && (effectiveLegato() != LegatoMode::off || v.transitionChannel == channel))
            {
                for (int fret = 24; fret >= capoFret; --fret)
                    if (v.pressed[fret] > 0 && isPlayableFret(fret, effectiveArticulation()))
                    {
                        changeFret(v, s, baseOpen + fret, baseOpen + fret < note ? lift : v.pressed[fret]);
                        returnedToHeldFret = true;
                        break;
                    }
            }
            v.held = returnedToHeldFret;
        }
    }
    void silence(int channel)
    {
        releaseLegatoHolds(channel);
        if (strumEnabled) releaseStrumNotes(channel, -1);
        for (auto& v : voices) if (v.transitionChannel == channel) v.transitionChannel = 0;
        for (auto& v : voices) if (v.channel == channel)
        {
            v.note = -1;
            v.held = false;
            v.pedalHeld = false;
            v.pressed.fill(0);
        }
    }
    void selectString(int stringIndex) noexcept { lockedString = stringIndex; }
    int selectedString() const noexcept { return lockedString; }

    void setStrum(bool enabled, float durationMs, int range = 0)
    {
        strumMs = durationMs;
        strumRange = std::clamp(range, 0, 7);
        if (enabled == strumEnabled) return;
        for (int channel = 1; channel <= 16; ++channel) off(channel, -1);
        chord = {};
        stroke = {};
        if (enabled)
            strumArticulation = (selected == Articulation::tapping
                || selected == Articulation::naturalHarmonic
                || selected == Articulation::artificialHarmonic) ? Articulation::sustain : selected;
        strumEnabled = enabled;
    }
    bool isStrumming() const noexcept { return strumEnabled; }

    int inputNote(int channel, int note, float velocity, bool midiGuitar, bool lowStringFirst = false,
                  bool interpretKeyswitch = true)
    {
        // Seven contiguous windows: four three-string and three four-string windows.
        if (interpretKeyswitch && strumEnabled && !midiGuitar && note >= 0 && note < 14)
        {
            startStrum(note % 2 != 0, velocity, 1 + note / 2);
            return -1;
        }
        if (interpretKeyswitch && (note == strumDownNote || note == strumUpNote))
        {
            if (strumEnabled && !midiGuitar) startStrum(note == strumUpNote, velocity, strumRange);
            return -1;
        }
        if (interpretKeyswitch && strumEnabled && isSingleNoteKeyswitch(note)) return -1;
        if (strumEnabled && !midiGuitar && (!interpretKeyswitch || note >= 36))
        {
            if (channel >= 1 && channel <= 7)
                chord[channel - 1][note] = velocity;
            return -1;
        }
        if (midiGuitar && channel > 6 && (!interpretKeyswitch
            || (note > 35 && legatoForKey(note) < 0 && note != naturalHarmonicKey && note != artificialHarmonicKey)))
            return -1;
        const int legacyString = channel >= 2 && channel <= 7 ? channel - 2 : -1;
        const int target = midiGuitar ? midiGuitarString(channel, lowStringFirst) : lockedString >= 0 ? lockedString : legacyString;
        if (interpretKeyswitch && (note == 19 || note == 20))
        {
            if (target >= 0 && target < 6)
            {
                voices[target].transitionChannel = channel;
                voices[target].nextSlideMs = note == 20 ? 320.f - 280.f * velocity : 0.f;
            }
            return -1;
        }
        return on(channel, note, velocity, target, interpretKeyswitch);
    }

    int on(int channel, int note, float velocity, int target = -2, bool interpretKeyswitch = true)
    {
        if (interpretKeyswitch && strumEnabled && isSingleNoteKeyswitch(note)) return -1;
        if (interpretKeyswitch && isHoldLegatoKey(note))
        {
            if (channel >= 1 && channel <= static_cast<int>(legatoHolds.size()))
            {
                auto& hold = legatoHolds[static_cast<size_t>(channel - 1)][note == holdHammerKey ? 0 : 1];
                hold = {++legatoHoldOrder, note == holdSlideKey
                        ? std::clamp(320.f - 280.f * velocity, 40.f, 320.f) : 0.f};
                updateLegatoHold();
            }
            return -1;
        }
        if (target == -2) target = channel >= 2 && channel <= 7 ? channel - 2 : -1;
        if (interpretKeyswitch && note >= 29 && note <= 35)
        {
            selectString(note - 30);
            return -1;
        }
        // Global latching keyswitches, below the playable range.
        if (interpretKeyswitch && ((note >= 26 && note <= 28)
            || note == naturalHarmonicKey || note == artificialHarmonicKey))
        {
            auto& articulation = strumEnabled ? strumArticulation : selected;
            articulation = note == 26 ? Articulation::sustain
                         : note == 27 ? Articulation::palmMute
                         : note == 28 ? Articulation::tapping
                         : note == naturalHarmonicKey ? Articulation::naturalHarmonic
                         : Articulation::artificialHarmonic;
            return -1;
        }
        if (const int mode = legatoForKey(note); interpretKeyswitch && mode >= 0)
        {
            setLegatoMode(mode, 320.f - 280.f * velocity);
            return -1;
        }
        auto& previous = lastMelody[channel - 1];
        const auto activeLegato = effectiveLegato();
        const bool slidePhrase = activeLegato == LegatoMode::slide;
        const bool autoMelody = (melodyFirst || slidePhrase) && target < 0 && !strumEnabled;
        int preferred = -1;
        if (autoMelody && activeLegato != LegatoMode::off && previous.string >= 0 && previous.sample != sampleClock)
        {
            const auto& voice = voices[previous.string];
            if (voice.channel == channel && voice.held && std::abs(note - voice.note) <= (slidePhrase ? 12 : 4))
                preferred = previous.string;
        }
        int best = -1, cost = 10000;
        for (int s = 0; s < 6; ++s)
        {
            // Channels 2..7 explicitly address strings 6..1.
            if (target >= 0 && s != target) continue;
            int fret = note - openMidi[static_cast<size_t>(s)];
            if (!isPlayableFret(fret, effectiveArticulation())) continue;
            const auto& v = voices[s];
            int score = fretCost(fret);
            if (v.held && v.note >= 0) score += 64;
            if (v.note == note && v.channel == channel) score -= 128;
            if (s == preferred) score -= 512;
            if (score < cost) { best = s; cost = score; }
        }
        if (best < 0) return -1;
        auto& v = voices[best];
        const int baseOpen = openMidi[static_cast<size_t>(best)];
        const bool dedicated = target >= 0 || autoMelody;
        const bool continuing = (target >= 0 || best == preferred) && v.channel == channel && v.held && v.note >= 0;
        previous = {best, sampleClock};
        v.dedicated = dedicated;
        if (!continuing) v.pressed.fill(0);
        if (dedicated) v.pressed[note - baseOpen] = velocity;
        const bool canConnect = selected != Articulation::naturalHarmonic
            && v.articulation != Articulation::naturalHarmonic
            && (activeLegato != LegatoMode::off || v.transitionChannel == channel);
        if (continuing && selected == Articulation::tapping && canConnect && note < v.note)
            return best; // The lower finger prepares the return note beneath the tapped fret.
        if (continuing && v.note != note && canConnect)
        {
            changeFret(v, best, note, velocity);
            return best;
        }
        pluck(best, channel, note, velocity, selected);
        return best;
    }

private:
    void pluck(int string, int channel, int note, float velocity, Articulation articulation,
               const Expression* expression = nullptr, int forcedStroke = -1)
    {
        auto& v = voices[string];
        const bool samePitchRetrigger = v.note == note && v.envelope > 0.01;
        std::array<std::complex<double>, 4> carryWaves{};
        if (samePitchRetrigger)
        {
            const double carryBase = v.envelope * v.onsetGain * v.sustainGain;
            for (size_t h = 0; h < carryWaves.size(); ++h)
            {
                const double gain = h < v.contourGain.size() ? carryBase * v.contourGain[h] : carryBase;
                carryWaves[h] = v.modes[h].wave * gain;
            }
        }
        v.slideLength = 0;
        v.crownTarget = v.crownMix = v.crownLow = 0;
        v.fretContact = {};
        v.rubGain = v.rubTarget = v.rubStepTarget = 0.;
        v.contactDip = 0;
        v.slideFromNote = -1;
        v.contactSamples = 0;
        v.retriggerTail = v.note >= 0 ? v.lastSignal : 0;
        v.note = note;
        v.channel = channel;
        v.held = true;
        v.pedalHeld = false;
        v.velocity = std::clamp(velocity, 0.05f, 1.f);
        v.expressive = expression != nullptr;
        if (expression != nullptr)
        {
            v.expression = *expression;
            v.timbre = mpeTimbre(v);
        }
        v.articulation = articulation;
        v.envelope = 1;
        v.remaining = static_cast<int>(rate * 20);
        const int playedFret = note - openMidi[string];
        const bool natHarm = articulation == Articulation::naturalHarmonic;
        const bool artHarm = articulation == Articulation::artificialHarmonic;
        v.harmonicOrder = natHarm ? std::max(1, naturalHarmonicOrder(playedFret - capoFret))
                        : artHarm ? artificialHarmonicOrder(velocity) : 1;
        const int basisPlayedFret = natHarm ? capoFret : playedFret;
        const int fret = std::min(basisPlayedFret, 5);
        const int basisNote = natHarm ? openMidi[string] + capoFret : note;
        const double upperGain = std::pow(10., response[string].brightness * fittedDistance(basisPlayedFret) / 20.);

        // Break the deterministic 4-step round-robin cycle and add alternate-picking direction.
        if (forcedStroke >= 0)
            v.upstroke = forcedStroke != 0;
        else
        {
            const uint64_t sinceLast = sampleClock >= v.lastPluckSample ? sampleClock - v.lastPluckSample : 0;
            v.upstroke = (v.lastPluckSample > 0 && sinceLast < static_cast<uint64_t>(rate * 0.35)) ? !v.upstroke : false;
        }
        v.lastPluckSample = sampleClock;

        const double rAttack = nextSignedRandom(v.pluckRandom);
        const double rPos = nextSignedRandom(v.pluckRandom);
        const double rPalm = nextSignedRandom(v.pluckRandom);
        const double rOnset = nextSignedRandom(v.pluckRandom);
        const int attackOffset = 1 + static_cast<int>(std::floor((rAttack + 1.0) * 1.5)) % 3;
        v.lastAttackIndex = static_cast<uint8_t>((v.lastAttackIndex + attackOffset) & 3);
        const auto& attack = facetAttacks[string][fret][v.lastAttackIndex];
        ++v.nextPluck;

        const double muteDepth = effectiveMuteDepth(v);
        const double velNorm = std::clamp(static_cast<double>(velocity), 0.05, 1.0);
        const double velOpen = std::clamp((velNorm - 0.30) / 0.70, 0.0, 1.0);
        const double strokeSign = v.upstroke ? 1.0 : -1.0;

        // Per-pluck palm pressure & onset micro-variation prevents machine-gunning on fast mutes.
        v.muteJitter = 1.0 + (0.085 * rPalm - 0.035 * strokeSign);
        const double onsetMs = std::clamp(1.05 - 0.30 * velOpen + (0.18 + 0.25 * muteDepth) * rOnset
                                          - 0.06 * strokeSign, 0.55, 1.85);
        v.voiceOnsetStep = 1.0 / (onsetMs * 0.001 * rate);
        v.attackMix = 1;
        const double attackSeconds = muteDepth > 0.01 ? (0.024 - 0.011 * muteDepth * (1.0 - 0.35 * velOpen)) : 0.028;
        v.attackFall = std::exp(-1.0 / (attackSeconds * rate));
        v.onsetGain = 0;
        v.age = v.segment = 0;
        v.boundary = static_cast<int>(std::lround(facetEnvelopeTimes[0] * rate));
        v.contour = facetContours[string][fret];
        v.contourFrame = 0;
        v.contourBoundary = static_cast<int>(std::lround(rate * facetContourTimes[0]));
        v.contourStep.fill(0);
        for (int h = 0; h < 12; ++h) v.contourGain[h] = v.contour[0][h] * .0001;
        v.gains = facetEnvelopeGains[string][fret];
        v.sustainGain = 1;
        v.gainStep = 0;
        double fundamental = 440 * std::exp2((basisNote - 69) / 12.0);
        // The fitted spectral curve is calibrated for normalized MIDI velocity.
        const double logVelocity = std::log(std::clamp(velocity, .2f, 1.f));
        const bool tapping = articulation == Articulation::tapping;
        // Preserve the fitted tone around medium picking and widen the colour range
        // on either side. Keep velocity colour active on muted strums too.
        const double pickColour = (strumEnabled && muteDepth <= 0.01) ? 0. : std::clamp(velocity, 0.f, 1.f) - .65;
        if (tapping || v.harmonicOrder > 1)
        {
            // The recorded per-partial onset contours describe that particular note, including
            // its weak partials. A harmonic selects other partials, so it must not inherit them.
            v.boundary = v.contourBoundary = -1;
            v.contourGain.fill(1);
            v.pitchDrop = 0.0;
            v.pitchDropAge = 0;
            v.pickNoiseGain = 0.0;
        }
        else
        {
            // Heavy muted picks briefly stretch string tension (pitched chug impact).
            const double stringWeight = string < 3 ? (1.0 - 0.18 * string) : 0.35;
            v.pitchDrop = muteDepth > 0.01
                ? muteDepth * (0.002 + 0.013 * velOpen * velOpen) * stringWeight * (1.0 + 0.15 * rPalm)
                : 0.0;
            v.pitchDropAge = 0;
            // Subtle band-limited pick contact transient on muted strokes (scales super-linearly with velocity).
            v.pickNoiseGain = muteDepth > 0.01
                ? muteDepth * velNorm * (0.004 + 0.044 * velOpen * velOpen) * (string < 3 ? 1.0 : 0.65)
                  * (1.0 + 0.18 * strokeSign + 0.15 * rPos)
                : 0.0;
            v.pickNoiseLow = v.pickNoiseBand = 0.0;
        }

        // Physical pick-point comb shift (radians per harmonic) for organic per-pluck variation.
        const double combShift = (0.075 + 0.105 * muteDepth) * rPos + (0.045 + 0.040 * muteDepth) * strokeSign;
        const double combDepth = 0.10 + 0.18 * muteDepth;
        const double woundWeight = string < 3 ? 1.0 : 0.45;
        const double basePhaseShift = muteDepth > 0.01 ? (0.45 * nextSignedRandom(v.pluckRandom) + 0.18 * strokeSign) : 0.0;
        const double phaseJitterScale = 0.08 + 0.30 * muteDepth;

        double referencePower = 0, shapedPower = 0;
        for (int h = 0; h < 48; ++h)
        {
            const auto& fit = facetModes[string][fret][h];
            auto& mode = v.modes[h];
            mode.slideColour = 1;
            mode.frequency = fundamental * (h + 1) * (1 + fit.stretch);
            mode.decay = fretDecay(fit.decay, string, basisPlayedFret);
            mode.neckDelta = neckWeights[string][basisPlayedFret][h];
            if (tapping)
            {
                mode.wave = fit.amplitude * velocity * tapProfile(h, velocity);
                mode.attackDelta = 0;
                continue;
            }
            const double highPartial = static_cast<double>(h) / (h + 5.);
            const double spectralTilt = 3. * pickColour * highPartial;
            double amplitude = (h >= 3 ? upperGain : 1.) * fit.amplitude
                * std::exp(facetVelocitySlopes[string][h] * logVelocity + spectralTilt);
            // Pick-point comb micro-variation + subtle upstroke brightness tilt.
            const double comb = 1.0 + combDepth * std::cos(static_cast<double>(h + 1) * combShift + 0.6 * rAttack);
            const double strokeTilt = 1.0 + strokeSign * (0.04 + 0.06 * muteDepth) * (highPartial - 0.35);
            amplitude *= std::max(0.45, comb) * strokeTilt;

            if (muteDepth > 0.01)
            {
                // Palm flesh absorbs extreme high-frequency onset glare; harder picks push through.
                const double highCut = std::exp(-muteDepth * (1.45 - 0.85 * velOpen) * (static_cast<double>(h) / (h + 3.5)));
                // Bridge-palm coupling emphasizes low-mid chest thump (chug) on wound strings.
                const double thumpDist = (mode.frequency - 175.0) / 140.0;
                const double thump = 1.0 + muteDepth * (0.42 + 0.38 * velOpen) * woundWeight
                                         * std::exp(-0.5 * thumpDist * thumpDist);
                amplitude *= highCut * thump;
            }

            referencePower += fit.amplitude * fit.amplitude;
            shapedPower += amplitude * amplitude;
            const double phaseJitter = basePhaseShift + phaseJitterScale * (0.25 + 0.75 * highPartial) * nextSignedRandom(v.pluckRandom);
            mode.wave = std::polar(amplitude, attack[h].phase * .0001 + phaseJitter);
            double attackDelta = attack[h].gainDelta * .0001 + .4 * pickColour * highPartial;
            if (muteDepth > 0.01)
            {
                // Muted pick bite focuses in 1..3.5 kHz and scales strongly with velocity.
                const double biteBand = std::clamp((mode.frequency - 700.0) / 1400.0, 0.0, 1.0)
                                      * std::clamp((5200.0 - mode.frequency) / 2200.0, 0.0, 1.0);
                attackDelta = attackDelta * (1.0 - 0.45 * muteDepth)
                            + muteDepth * (0.35 + 1.15 * velOpen) * biteBand * (1.0 + 0.15 * strokeSign);
            }
            mode.attackDelta = attackDelta;

            if (v.harmonicOrder > 1 && (h + 1) % v.harmonicOrder != 0)
            {
                // A harmonic is an ordinary pluck with a finger resting on a node. Modes that
                // move at that node are absorbed straight away and leave only a contact thud.
                mode.wave *= artHarm ? .04 : .03;
            }
            else if (v.harmonicOrder > 1)
            {
                // The surviving modes ring with the plucked decay, but the deep comb nulls of
                // the source recording belong to its picking position, not to the harmonic.
                // Follow a smooth overtone roll-off with a little of the measured colour left
                // in, and keep the note quiet instead of normalising its energy back up.
                const int k = (h + 1) / v.harmonicOrder;
                const double roll = 1. / (1. + (artHarm ? 1.15 : .85) * (k - 1));
                const double smoothed = facetModes[string][fret][0].amplitude
                    * std::exp(facetVelocitySlopes[string][0] * logVelocity) * roll;
                mode.wave = std::polar((.70 * smoothed + .30 * amplitude) * (artHarm ? .50 : .55),
                                       attack[h].phase * .0001 + phaseJitter);
            }
        }
        // MIDI velocity sets excitation energy independently of its spectral shape,
        // while keeping part of the natural acoustic absorption under heavy palm muting.
        // Harmonics get no make-up gain: absorbing the non-nodal modes is what makes them quiet.
        if (!tapping && v.harmonicOrder == 1 && shapedPower > 0)
        {
            const double normGain = std::sqrt(referencePower / shapedPower);
            const double muteAbsorb = 1.0 - muteDepth * (0.24 - 0.18 * velOpen);
            const double level = velocity * (1.0 + (normGain - 1.0) * (1.0 - 0.35 * muteDepth)) * muteAbsorb;
            for (auto& mode : v.modes) mode.wave *= level;
            if (samePitchRetrigger)
            {
                // Retain a small fraction of ringing low-partial motion across fast retriggers.
                const double carryMix = muteDepth > 0.01 ? 0.16 : 0.08;
                for (size_t h = 0; h < carryWaves.size(); ++h)
                    v.modes[h].wave += carryWaves[h] * (carryMix / (1.0 + 0.5 * static_cast<double>(h)));
            }
        }
        else if (v.harmonicOrder > 1)
            for (auto& mode : v.modes) mode.wave *= velocity;
        tune(v);
    }

public:
    float tick(float pickup = 0)
    {
        pickupMix = pickup;
        ++sampleClock;
        if (strumEnabled)
            for (int s = 0; s < 6; ++s)
            {
                auto& pending = stroke[s];
                if (pending.note < 0 || pending.delay-- > 0) continue;
                if (pending.note >= openMidi[s] + capoFret && pending.note <= openMidi[s] + 24)
                {
                    auto& voice = voices[s];
                    voice.dedicated = false;
                    voice.pressed.fill(0);
                    pluck(s, pending.channel, pending.note, pending.velocity, effectiveArticulation(),
                          nullptr, pending.upstroke ? 1 : 0);
                }
                pending = {};
            }
        double sum = 0;
        for (auto& v : voices)
        {
            if (v.note < 0) continue;
            if (v.pitchDrop > 1.e-5)
            {
                if (++v.pitchDropAge % 16 == 0)
                {
                    v.pitchDrop *= pitchDropDecay;
                    if (v.pitchDrop <= 1.e-5) v.pitchDrop = 0.0;
                    tune(v);
                }
            }
            if (v.slideLength > 0)
            {
                ++v.slideAge;
                if (v.slideAge % 16 == 0 || v.slideAge == v.slideLength)
                {
                    const double previousFinger = v.fingerNote;
                    double t = static_cast<double>(v.slideAge) / v.slideLength;
                    // Over one fret, keep the starting crown until late in the gesture.
                    // Blend the delay away for interrupted or longer movements.
                    const double delay = .60 * std::clamp(2. - std::abs(v.note - v.fingerStart), 0., 1.);
                    t = std::max(0., (t - delay) / (1. - delay));
                    t = t * t * (3 - 2 * t);
                    // The finger travels continuously; each fret holds the string until the
                    // next crown takes over. Round the transfer over part of a fret.
                    // Apply hand speed in physical distance along the neck.
                    v.fingerNote = v.fingerStart - 12. * std::log2(1. + t * (v.endLengthRatio - 1.));
                    // Short shifts on the dry Tele spend most of the gesture on the
                    // intermediate crowns. Leave a longer final dwell before arrival.
                    const double distance = std::abs(v.note - v.fingerStart);
                    const double shortShift = std::clamp(distance - 1., 0., 1.)
                                            * std::clamp((6. - distance) / 2., 0., 1.);
                    if (shortShift > 0.)
                    {
                        const double phase = double(v.slideAge) / v.slideLength;
                        const double travel = phase < .20 ? .5 * phase / .20
                            : phase < .86 ? .5 + (distance - 1.) * (phase - .20) / .66
                                          : distance - .5 + .5 * (phase - .86) / .14;
                        const double position = v.fingerStart + std::copysign(travel, v.note - v.fingerStart);
                        v.fingerNote += shortShift * (position - v.fingerNote);
                    }
                    const double lower = std::floor(v.fingerNote);
                    // A fixed contact footprint occupies more of the narrower upper frets.
                    const int s = static_cast<int>(&v - voices.data());
                    const double fretNumber = lower - openMidi[s];
                    const double crowns = std::floor(previousFinger + .5) - std::floor(v.fingerNote + .5);
                    const int elapsed = v.slideAge % 16 ? v.slideAge % 16 : 16;
                    const double speed = std::abs(v.fingerNote - previousFinger) * rate / elapsed;
                    const double motion = speed / (speed + 15.);
                    v.rubTarget = v.rubStrength * motion;
                    // Convert the change in vibrating length to travel along the 25.5-inch scale.
                    constexpr double scaleMetres = .6477;
                    constexpr double windingPitchMetres[] = {.00028, .00023, .00018};
                    if (s < 3)
                    {
                        const double travel = scaleMetres * std::abs(std::exp2((openMidi[s] - previousFinger) / 12.)
                                                                   - std::exp2((openMidi[s] - v.fingerNote) / 12.));
                        v.rubStepTarget = travel / (elapsed * windingPitchMetres[s]);
                    }
                    if (crowns != 0.)
                    {
                        if (v.note < v.fingerStart && crowns > 0.)
                            exciteFretContact(v, s, crowns, speed);
                        else if (v.note > v.fingerStart && crowns < 0.)
                            catchRisingCrown(v, speed);
                    }
                    const double halfWidth = std::clamp(.044 * std::exp2(fretNumber / 12.), .045, .13);
                    double transfer = std::clamp(.5 + (v.fingerNote - lower - .5) / (2. * halfWidth), 0., 1.);
                    transfer *= transfer * (3 - 2 * transfer);
                    // The moving contact briefly softens the upper partials between crowns.
                    // Wound strings have a more pronounced change than plain strings.
                    v.crownTarget = (s < 3 ? .62 : .46) * 4. * transfer * (1. - transfer);
                    // Integrate contact loss over the audible fret transfer. Using distance
                    // keeps the total loss independent of slide duration and sample rate.
                    const double crossedFrets = std::abs(lower + transfer - v.soundingNote);
                    const double contactLoss = crossedFrets * (s < 3 ? .055 : .04);
                    v.soundingNote = lower + transfer;
                    const double pitchRatio = std::exp2((v.soundingNote - v.soundingStart) / 12.);
                    const double fullRatio = std::exp2((v.note - v.soundingStart) / 12.);
                    const double crossing = 4. * t * (1. - t);
                    const double fret = std::clamp(v.soundingNote - openMidi[s], 0., 24.);
                    const int lo = static_cast<int>(fret), hi = std::min(24, lo + 1);
                    for (size_t h = 0; h < v.modes.size(); ++h)
                    {
                        auto& mode = v.modes[h];
                        // Upper partials lose more energy when the contact changes hands.
                        const double partialWeight = .12 + double(h) / (h + 5.);
                        const double contactTravel = std::min(1., std::abs(v.soundingNote - v.soundingStart));
                        const double colourProgress = h == 2 ? contactTravel : t;
                        const double colour = (mode.colourStart + colourProgress * (mode.colourTarget - mode.colourStart))
                            * (1. + crossing * mode.crossingLift);
                        mode.wave *= std::exp(-contactLoss * partialWeight) * (colour / mode.slideColour);
                        mode.slideColour = colour;
                        mode.neckDelta = neckWeights[s][lo][h] + (fret - lo) * (neckWeights[s][hi][h] - neckWeights[s][lo][h]);
                        mode.frequency = pitchRatio * (mode.slideStart + t * (mode.slideTarget / fullRatio - mode.slideStart));
                    }
                    if (v.slideAge == v.slideLength) v.slideLength = 0;
                    tune(v);
                }
            }
            double signal = 0;
            if (v.expressive) v.timbre += timbreStep * (mpeTimbre(v) - v.timbre);
            if (v.age == v.contourBoundary)
            {
                ++v.contourFrame;
                for (int h = 0; h < 12; ++h)
                    v.contourGain[h] = v.contour[v.contourFrame-1][h] * .0001;
                if (v.contourFrame < static_cast<int>(std::size(facetContourTimes)))
                {
                    v.contourBoundary = static_cast<int>(std::lround(rate * facetContourTimes[v.contourFrame]));
                    for (int h = 0; h < 12; ++h)
                        v.contourStep[h] = (v.contour[v.contourFrame][h] * .0001 - v.contourGain[h])
                                           / (v.contourBoundary - v.age);
                }
                else v.contourStep.fill(0);
            }
            for (size_t h = 0; h < v.modes.size(); ++h)
            {
                auto& mode = v.modes[h];
                double amplitude = 1 + v.attackMix * mode.attackDelta;
                if (h < v.contourGain.size())
                {
                    amplitude *= v.contourGain[h];
                    v.contourGain[h] += v.contourStep[h];
                }
                if (v.expressive)
                {
                    const double harmonicWeight = std::min(1., h / 12.);
                    amplitude *= mode.expressionGain * (1 + v.timbre * harmonicWeight * .65);
                }
                signal += mode.wave.imag() * amplitude * (1 + pickup * mode.neckDelta);
                mode.wave *= mode.step;
            }
            if (v.age == v.boundary)
            {
                v.sustainGain = v.gains[v.segment];
                if (++v.segment < static_cast<int>(sizeof(facetEnvelopeTimes) / sizeof(facetEnvelopeTimes[0])))
                {
                    v.boundary = static_cast<int>(std::lround(facetEnvelopeTimes[v.segment] * rate));
                    v.gainStep = (v.gains[v.segment] - v.sustainGain) / (v.boundary - v.age);
                }
                else v.gainStep = 0;
            }
            // Track the ringing string continuously so the filter is warm on slide entry.
            v.crownLow += crownFilterStep * (signal - v.crownLow);
            v.crownMix += crownMixStep * ((v.slideLength ? v.crownTarget : 0.) - v.crownMix);
            if (v.crownMix < 1.e-10) v.crownMix = 0;
            signal += v.crownMix * (v.crownLow - signal);
            signal *= 1. - v.contactDip;
            v.contactDip *= contactRecovery;
            for (size_t i = 0; i < v.fretContact.size(); ++i)
            {
                signal += v.fretContact[i].imag();
                v.fretContact[i] *= fretContactStep[i];
            }
            v.lastSignal = signal * v.onsetGain * v.envelope * v.sustainGain + v.retriggerTail;
            if (v.pickNoiseGain > 1.e-6)
            {
                const double n = nextSignedRandom(v.pluckRandom);
                v.pickNoiseLow += pickNoiseHpStep * (n - v.pickNoiseLow);
                v.pickNoiseBand += pickNoiseLpStep * (n - v.pickNoiseLow - v.pickNoiseBand);
                v.lastSignal += v.pickNoiseBand * v.pickNoiseGain * v.envelope;
                v.pickNoiseGain *= pickNoiseDecay;
            }
            else v.pickNoiseGain = 0.0;
            const double rubTarget = v.slideLength && v.held ? v.rubTarget : 0.;
            if (rubTarget > 0. || v.rubGain > 1.e-8)
            {
                v.rubGain += crownMixStep * (rubTarget - v.rubGain);
                v.rubRandom ^= v.rubRandom << 13;
                v.rubRandom ^= v.rubRandom >> 17;
                v.rubRandom ^= v.rubRandom << 5;
                const double noise = double(v.rubRandom >> 8) / 8388608. - 1.;
                const bool wound = (&v - voices.data()) < 3;
                double excitation = (wound ? .50 : .62) * noise;
                if (wound)
                {
                    v.rubStep += crownMixStep * (v.rubStepTarget - v.rubStep);
                    // Round the contact pulse at audio rate and fade it into broadband
                    // friction when the winding rate approaches the sampling limit.
                    const double step = std::min(.24, v.rubStep);
                    const double pulseMix = std::clamp((.24 - v.rubStep) / .12, 0., 1.);
                    v.rubPhase += step;
                    if (v.rubPhase >= 1.)
                    {
                        v.rubPhase -= 1.;
                        v.rubPulseGain = 1. + .35 * noise;
                    }
                    const double width = .16 + step;
                    const double distance = std::min(v.rubPhase, 1. - v.rubPhase);
                    const double pulse = std::max(0., 1. - distance / width);
                    excitation += .90 * pulseMix * v.rubPulseGain * pulse * pulse * (3. - 2. * pulse);
                }
                v.rubLow += rubHighPassStep * (excitation - v.rubLow);
                v.rubBand += rubLowPassStep * (excitation - v.rubLow - v.rubBand);
                constexpr double slideRubMix = .2511886432; // -12 dB relative to the original friction model.
                v.lastSignal += slideRubMix * v.rubBand * v.rubGain * v.envelope;
            }
            else v.rubGain = 0.;
            if (v.contactSamples > 0)
            {
                double ringing = 0;
                for (auto& old : v.outgoing)
                {
                    ringing += old.wave.imag();
                    old.wave *= old.step;
                }
                v.lastSignal += ringing * (1 - v.onsetGain);
                v.contactProgress = std::min(1.0, v.contactProgress + v.contactStep);
                v.onsetGain = v.contactProgress * v.contactProgress * (3 - 2 * v.contactProgress);
                if (--v.contactSamples == 0) v.onsetGain = 1;
            }
            else v.onsetGain = std::min(1.0, v.onsetGain + v.voiceOnsetStep);
            sum += v.lastSignal;
            v.attackMix *= v.attackFall;
            v.retriggerTail *= retriggerDecay;
            v.sustainGain += v.gainStep;
            ++v.age;
            if (!v.held) v.envelope *= release;
            if (--v.remaining <= 0 || v.envelope < .00001) v.note = -1;
        }
        return static_cast<float>(std::tanh(sum));
    }
};
