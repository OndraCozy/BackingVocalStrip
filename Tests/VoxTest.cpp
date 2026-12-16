// Offline sanity test for VoxStack: processes test signals through every preset,
// checks for NaN/Inf, level sanity, sidechain ducking, state save/restore, and renders the GUI to PNG.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#include "PluginProcessor.h"

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "FAIL: " << msg << "\n"; } else std::cout << "ok:   " << msg << "\n"; } while (0)

static float rmsDb (const AudioBuffer<float>& b, int ch, int from, int to)
{
    double s = 0; for (int i = from; i < to; ++i) s += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return Decibels::gainToDecibels ((float) std::sqrt (s / jmax (1, to - from)), -150.0f);
}

static void fillVoiceLike (AudioBuffer<float>& b, int numMainCh, double sr, int start, int n, uint32 seed)
{
    Random r ((int64) seed);
    for (int i = 0; i < n; ++i)
    {
        const double t = (start + i) / sr;
        const double env = 0.5 + 0.5 * std::sin (2 * MathConstants<double>::pi * 1.5 * t);
        double v = 0;
        for (int h = 1; h <= 12; ++h) v += std::sin (2 * MathConstants<double>::pi * 220.0 * h * t) / h;
        v = v * 0.08 * env + (r.nextFloat() * 2 - 1) * 0.01;   // ~ -18 dBFS
        for (int c = 0; c < numMainCh; ++c) b.setSample (c, i, (float) v);
    }
}

int main()
{
    ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;
    const int block = 480;
    const int seconds = 3;
    const int total = (int) sr * seconds;

    std::unique_ptr<AudioProcessor> plug (createPluginFilter());
    auto* vp = dynamic_cast<VoxStackProcessor*> (plug.get());
    CHECK (vp != nullptr, "plugin instance");

    // ---------- stereo in/out, sidechain enabled ----------
    {
        AudioProcessor::BusesLayout lay;
        lay.inputBuses.add (AudioChannelSet::stereo());
        lay.inputBuses.add (AudioChannelSet::stereo());
        lay.outputBuses.add (AudioChannelSet::stereo());
        CHECK (plug->setBusesLayout (lay), "stereo + sidechain layout accepted");
    }
    plug->prepareToPlay (sr, block);
    std::cout << "latency samples: " << plug->getLatencySamples() << "\n";

    MidiBuffer midi;
    for (int prog = 0; prog < plug->getNumPrograms(); ++prog)
    {
        plug->setCurrentProgram (prog);
        plug->prepareToPlay (sr, block);
        AudioBuffer<float> buf (4, block);
        AudioBuffer<float> out (2, total);
        bool finite = true;
        for (int pos = 0; pos < total; pos += block)
        {
            buf.clear();
            fillVoiceLike (buf, 2, sr, pos, block, 7);
            plug->processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float s = buf.getSample (c, i);
                    if (! std::isfinite (s)) finite = false;
                    out.setSample (c, pos + i, s);
                }
        }
        const float l = rmsDb (out, 0, total / 3, total), r = rmsDb (out, 1, total / 3, total);
        const float peak = Decibels::gainToDecibels (out.getMagnitude (0, total));
        std::cout << "  preset '" << plug->getProgramName (prog) << "': L " << l << " dB  R " << r << " dB  peak " << peak << " dB\n";
        CHECK (finite, "finite output: " + plug->getProgramName (prog).toStdString());
        CHECK (l > -40.0f && l < 0.0f && peak < 3.0f, "sane level: " + plug->getProgramName (prog).toStdString());
    }

    // ---------- sidechain ducking ----------
    {
        plug->setCurrentProgram (5); // Behind the Lead (SC)
        plug->prepareToPlay (sr, block);
        auto run = [&] (bool withSc)
        {
            AudioBuffer<float> buf (4, block);
            double acc = 0; int cnt = 0;
            for (int pos = 0; pos < total; pos += block)
            {
                buf.clear();
                fillVoiceLike (buf, 2, sr, pos, block, 3);
                if (withSc)
                    for (int i = 0; i < block; ++i)
                    {
                        const float s = 0.2f * (float) std::sin (2 * MathConstants<double>::pi * 1200.0 * (pos + i) / sr);
                        buf.setSample (2, i, s); buf.setSample (3, i, s);
                    }
                plug->processBlock (buf, midi);
                if (pos > total / 3)
                    for (int i = 0; i < block; ++i) { acc += buf.getSample (0, i) * buf.getSample (0, i); ++cnt; }
            }
            return Decibels::gainToDecibels ((float) std::sqrt (acc / cnt));
        };
        const float noSc = run (false);
        plug->prepareToPlay (sr, block);
        const float withSc = run (true);
        std::cout << "  duck: without SC " << noSc << " dB, with SC " << withSc << " dB\n";
        CHECK (withSc < noSc - 1.5f, "sidechain lead ducks backing vocal");
        CHECK (vp->meters.scConnected.load(), "sidechain detected");
    }

    // ---------- mono in -> stereo out, no sidechain ----------
    {
        plug->releaseResources();
        AudioProcessor::BusesLayout lay;
        lay.inputBuses.add (AudioChannelSet::mono());
        lay.inputBuses.add (AudioChannelSet::disabled());
        lay.outputBuses.add (AudioChannelSet::stereo());
        CHECK (plug->setBusesLayout (lay), "mono in / stereo out layout accepted");
        plug->setCurrentProgram (2); // Wide Stack
        plug->prepareToPlay (sr, block);
        AudioBuffer<float> buf (2, block);
        AudioBuffer<float> out (2, total);
        for (int pos = 0; pos < total; pos += block)
        {
            buf.clear();
            fillVoiceLike (buf, 1, sr, pos, block, 9);
            plug->processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, block);
        }
        double diff = 0;
        for (int i = total / 3; i < total; ++i) diff += std::abs (out.getSample (0, i) - out.getSample (1, i));
        std::cout << "  mono->stereo L " << rmsDb (out, 0, total / 3, total) << " R " << rmsDb (out, 1, total / 3, total)
                  << " avg|L-R| " << diff / (total - total / 3) << "\n";
        CHECK (diff > 1.0, "stacker produces stereo image from mono input");
        CHECK (rmsDb (out, 1, total / 3, total) > -40.0f, "right channel alive with mono input");
    }

    // ---------- big host block (larger than prepared) ----------
    {
        AudioBuffer<float> buf (2, 4096);
        buf.clear();
        fillVoiceLike (buf, 1, sr, 0, 4096, 1);
        plug->processBlock (buf, midi);
        CHECK (std::isfinite (buf.getMagnitude (0, 4096)), "oversized host block handled");
    }

    // ---------- state save / restore ----------
    {
        plug->setCurrentProgram (3);
        MemoryBlock mb; plug->getStateInformation (mb);
        plug->setCurrentProgram (0);
        plug->setStateInformation (mb.getData(), (int) mb.getSize());
        auto* p = vp->apvts.getRawParameterValue ("stack_detune");
        CHECK (std::abs (p->load() - 18.0f) < 0.01f, "state restore (Gang Vocals detune = 18)");
        CHECK (plug->getCurrentProgram() == 3, "program index restored");
    }

    // ---------- GUI snapshot ----------
    {
        plug->setCurrentProgram (5);
        std::unique_ptr<AudioProcessorEditor> ed (plug->createEditor());
        ed->setSize (1290, 640);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        File f (File::getCurrentWorkingDirectory().getChildFile ("voxstack_gui.png"));
        f.deleteFile();
        FileOutputStream os (f);
        PNGImageFormat().writeImageToStream (img, os);
        CHECK (img.getWidth() == 1290, "editor renders");
        ed.reset();
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED: " + std::to_string (failures)) << "\n";
    return failures == 0 ? 0 : 1;
}
