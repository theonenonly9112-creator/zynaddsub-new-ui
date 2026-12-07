#pragma once
// ZynSeq.h - ZYNNM XT 32-step Sequencer (ported from Helm step_sequencer math, zero JUCE/mopo)

class ZynSeq
{
public:
    static const int kMaxSteps  = 32;
    static const int kNumRates  = 10;

    struct MidiEvent {
        int type;      // 1 = noteOn, 0 = noteOff
        int channel;
        int note;
        int velocity;
        bool isNoteOn() const { return type == 1; }
    };

    typedef void (*SinkFn)(void *user, const MidiEvent &ev);

    bool   enabled;
    int    rate;       // 0..9 (1/1 .. 1/64)
    int    sync;       // 0 = Tempo, 1 = Free Hz (Helm StepSequencerSection::sync_)
    double frequency;  // 0.1..20.0 Hz (Helm StepSequencerSection::frequency_)
    int    retrigger;  // 0 = Off, 1 = Note On, 2 = Loop (Helm StepSequencerSection::retrigger_)
    int    numSteps;   // 1..32
    int    channel;    // 0..15
    int    slide;      // 0..127 (Helm StepSequencerSection::smoothing_)
    int    scale;      // 0 = Default(Piano), 1 = Major, 2 = Minor, 3 = Dorian, 4 = Arabic, 5 = Kumoi

    int    semitone[kMaxSteps]; // -12..+12
    int    octave[kMaxSteps];   // -2..+2
    int    gate[kMaxSteps];     // 0..100 (%)

    int    currentStep;
    double phaseSteps;
    int    rootNote;
    int    rootVel;
    int    heldCount;
    int    playingNote;
    bool   gateOpen;

    SinkFn sink;
    void  *sinkUser;

    ZynSeq()
    {
        sink = 0;
        sinkUser = 0;
        reset();
    }

    void setSink(SinkFn fn, void *user)
    {
        sink = fn;
        sinkUser = user;
    }

    void reset()
    {
        enabled     = false;
        rate        = 6; // 1/16
        sync        = 0; // Tempo
        frequency   = 4.0;
        retrigger   = 1; // Note On
        numSteps    = 16;
        channel     = 0;
        slide       = 0;
        scale       = 0;
        currentStep = 0;
        phaseSteps  = 0.0;
        rootNote    = -1;
        rootVel     = 100;
        heldCount   = 0;
        playingNote = -1;
        gateOpen    = false;

        for(int i = 0; i < kMaxSteps; ++i) {
            semitone[i] = 0;
            octave[i]   = 0;
            gate[i]     = (i % 2 == 0) ? 100 : 80;
        }
    }

    static double beatsPerStep(int rateIdx)
    {
        static const double kBps[kNumRates] = {
            4.0, 2.0, 1.0, 2.0/3.0, 0.5, 1.0/3.0, 0.25, 1.0/6.0, 0.125, 0.0625
        };
        if(rateIdx < 0) rateIdx = 0;
        if(rateIdx >= kNumRates) rateIdx = kNumRates - 1;
        return kBps[rateIdx];
    }

    void stopPlayingNote()
    {
        if(playingNote >= 0 && sink) {
            MidiEvent ev = {0, channel, playingNote, 0};
            sink(sinkUser, ev);
        }
        playingNote = -1;
        gateOpen    = false;
    }

    void allNotesOff()
    {
        stopPlayingNote();
        heldCount   = 0;
        rootNote    = -1;
        currentStep = 0;
        phaseSteps  = 0.0;
    }

    bool playNote(int note, int vel)
    {
        if(!enabled)
            return false;

        if(vel > 0) {
            const bool shouldReset = (retrigger == 1) || (retrigger == 0 && heldCount == 0);
            rootNote = note;
            rootVel  = vel;
            if(shouldReset) {
                currentStep = 0;
                phaseSteps  = 0.0;
                triggerStep(0);
            } else if(heldCount == 0) {
                triggerStep(currentStep);
            }
            ++heldCount;
        } else {
            if(heldCount > 0) --heldCount;
            if(heldCount <= 0) {
                heldCount = 0;
                stopPlayingNote();
                rootNote = -1;
            }
        }
        return true;
    }

    void triggerStep(int stepIdx)
    {
        if(rootNote < 0 || !sink)
            return;
        if(stepIdx < 0 || stepIdx >= kMaxSteps)
            return;

        stopPlayingNote();

        int g = gate[stepIdx];
        if(g <= 0)
            return;

        int n = rootNote + semitone[stepIdx] + octave[stepIdx] * 12;
        if(n < 0) n = 0;
        if(n > 127) n = 127;

        int v = (rootVel * g) / 100;
        if(v < 1) v = 1;
        if(v > 127) v = 127;

        playingNote = n;
        gateOpen    = true;
        MidiEvent ev = {1, channel, playingNote, v};
        sink(sinkUser, ev);
    }

    void tick(double dtSeconds, double bpm)
    {
        if(!enabled || heldCount <= 0 || rootNote < 0)
            return;
        if(dtSeconds <= 0.0)
            return;
        if(bpm < 20.0)  bpm = 20.0;
        if(bpm > 300.0) bpm = 300.0;

        const double freqHz = (frequency < 0.1) ? 0.1 : ((frequency > 20.0) ? 20.0 : frequency);
        const double stepsPerSec = (sync == 1) ? freqHz : ((bpm / 60.0) / beatsPerStep(rate));
        phaseSteps += stepsPerSec * dtSeconds;

        int steps = numSteps;
        if(steps < 1) steps = 1;
        if(steps > kMaxSteps) steps = kMaxSteps;

        if(gateOpen) {
            double frac = phaseSteps - (int)phaseSteps;
            double gateFrac = (double)gate[currentStep] / 100.0;
            if(gateFrac < 0.98 && frac >= gateFrac)
                stopPlayingNote();
        }

        if(phaseSteps >= 1.0) {
            int adv = (int)phaseSteps;
            phaseSteps -= (double)adv;
            currentStep = (currentStep + adv) % steps;
            triggerStep(currentStep);
        }
    }
};
