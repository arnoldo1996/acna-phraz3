#include "project/ProjectState.h"

namespace phraz3
{
    namespace
    {
        float getFloat (const juce::var& object, const char* key, float fallback = 0.0f)
        {
            if (auto* dynamic = object.getDynamicObject())
                if (dynamic->hasProperty (key))
                    return (float) dynamic->getProperty (key);

            return fallback;
        }

        int getInt (const juce::var& object, const char* key, int fallback = 0)
        {
            if (auto* dynamic = object.getDynamicObject())
                if (dynamic->hasProperty (key))
                    return (int) dynamic->getProperty (key);

            return fallback;
        }

        bool getBool (const juce::var& object, const char* key, bool fallback = false)
        {
            if (auto* dynamic = object.getDynamicObject())
                if (dynamic->hasProperty (key))
                    return (bool) dynamic->getProperty (key);

            return fallback;
        }

        juce::String getString (const juce::var& object, const char* key, const juce::String& fallback = {})
        {
            if (auto* dynamic = object.getDynamicObject())
                if (dynamic->hasProperty (key))
                    return dynamic->getProperty (key).toString();

            return fallback;
        }
    }

    juce::var ProjectState::pitchToVar (const PitchEstimate& pitch)
    {
        auto* object = new juce::DynamicObject();
        object->setProperty ("frequencyHz", pitch.frequencyHz);
        object->setProperty ("midiNote", pitch.midiNote);
        object->setProperty ("cents", pitch.cents);
        object->setProperty ("confidence", pitch.confidence);
        object->setProperty ("stability", pitch.stability);
        object->setProperty ("voiced", pitch.voiced);
        object->setProperty ("type", (int) pitch.type);

        return juce::var (object);
    }

    PitchEstimate ProjectState::pitchFromVar (const juce::var& data)
    {
        PitchEstimate pitch;
        pitch.frequencyHz = getFloat (data, "frequencyHz");
        pitch.midiNote    = getInt (data, "midiNote", -1);
        pitch.cents       = getFloat (data, "cents");
        pitch.confidence  = getFloat (data, "confidence");
        pitch.stability   = getFloat (data, "stability");
        pitch.voiced      = getBool (data, "voiced");
        pitch.type        = (PitchClass) juce::jlimit (0, 3, getInt (data, "type"));

        return pitch;
    }

    juce::var ProjectState::toVar() const
    {
        auto* root = new juce::DynamicObject();
        root->setProperty ("format", "phraz3");
        root->setProperty ("version", currentVersion);

        auto* document = new juce::DynamicObject();
        document->setProperty ("name", name);
        document->setProperty ("tempo", tempo);
        document->setProperty ("key", key);
        document->setProperty ("masterGain", masterGain);
        document->setProperty ("transposeSemitones", transposeSemitones);
        document->setProperty ("pitchMode", (int) pitchMode);
        document->setProperty ("phraseRate", phraseRate);
        document->setProperty ("monitorInput", monitorInput);
        document->setProperty ("monitorInputGain", monitorInputGain);
        document->setProperty ("midiTriggerMode", midiTriggerMode);
        document->setProperty ("feelChance", feelChance);
        document->setProperty ("feelNudge", feelNudge);
        document->setProperty ("feelRandomPitch", feelRandomPitch);
        document->setProperty ("feelTighten", feelTighten);

        auto* busAObject = new juce::DynamicObject();
        busAObject->setProperty ("enabled", busA.enabled);
        busAObject->setProperty ("filterType", busA.filterType);
        busAObject->setProperty ("cutoffHz", busA.cutoffHz);
        busAObject->setProperty ("resonance", busA.resonance);
        busAObject->setProperty ("drive", busA.drive);
        busAObject->setProperty ("level", busA.level);
        document->setProperty ("busA", juce::var (busAObject));

        auto* busBObject = new juce::DynamicObject();
        busBObject->setProperty ("enabled", busB.enabled);
        busBObject->setProperty ("delayBeats", busB.delayBeats);
        busBObject->setProperty ("feedback", busB.feedback);
        busBObject->setProperty ("reverbMix", busB.reverbMix);
        busBObject->setProperty ("reverbSize", busB.reverbSize);
        busBObject->setProperty ("level", busB.level);
        document->setProperty ("busB", juce::var (busBObject));

        juce::Array<juce::var> signature;
        signature.add (timeSignature.numerator);
        signature.add (timeSignature.denominator);
        document->setProperty ("timeSignature", signature);

        root->setProperty ("project", juce::var (document));

        auto* source = new juce::DynamicObject();
        source->setProperty ("path", sourcePath);
        source->setProperty ("sampleRate", sourceSampleRate);
        source->setProperty ("channels", sourceChannels);
        root->setProperty ("source", juce::var (source));

        auto* generation = new juce::DynamicObject();
        const auto& p = pattern.params;
        generation->setProperty ("complexity", p.complexity);
        generation->setProperty ("randomness", p.randomness);
        generation->setProperty ("repetition", p.repetition);
        generation->setProperty ("syncopation", p.syncopation);
        generation->setProperty ("diversity", p.diversity);
        generation->setProperty ("density", p.density);
        generation->setProperty ("pitchVariation", p.pitchVariation);
        generation->setProperty ("mutation", p.mutation);
        generation->setProperty ("bars", p.bars);
        generation->setProperty ("stepsPerBar", p.stepsPerBar);
        generation->setProperty ("seed", juce::String (p.seed));
        generation->setProperty ("scaleRoot", p.scaleRoot);
        generation->setProperty ("scaleType", p.scaleType);
        root->setProperty ("generation", juce::var (generation));

        juce::Array<juce::var> sliceArray;

        for (const auto& slice : slices)
        {
            auto* entry = new juce::DynamicObject();
            entry->setProperty ("id", slice.id);
            entry->setProperty ("sourceIndex", slice.sourceIndex);
            entry->setProperty ("startSample", slice.startSample);
            entry->setProperty ("endSample", slice.endSample);
            entry->setProperty ("gain", slice.gain);
            entry->setProperty ("pan", slice.pan);
            entry->setProperty ("reversed", slice.reversed);
            entry->setProperty ("playbackRate", slice.playbackRate);
            entry->setProperty ("stretch", slice.stretch);
            entry->setProperty ("tag", slice.tag);
            entry->setProperty ("processed", slice.processed);
            entry->setProperty ("bus", slice.bus);
            entry->setProperty ("fade", slice.fade);
            entry->setProperty ("pitch", pitchToVar (slice.pitch));

            auto* fxObject = new juce::DynamicObject();
            fxObject->setProperty ("filterEnabled", slice.fx.filterEnabled);
            fxObject->setProperty ("filterType", slice.fx.filterType);
            fxObject->setProperty ("cutoffHz", slice.fx.cutoffHz);
            fxObject->setProperty ("resonance", slice.fx.resonance);
            fxObject->setProperty ("drive", slice.fx.drive);
            fxObject->setProperty ("tone", slice.fx.tone);
            fxObject->setProperty ("crush", slice.fx.crush);
            fxObject->setProperty ("mix", slice.fx.mix);

            juce::Array<juce::var> chainOrder;
            for (int i = 0; i < 3; ++i)
                chainOrder.add (slice.fx.order[i]);

            fxObject->setProperty ("order", chainOrder);
            entry->setProperty ("fx", juce::var (fxObject));

            sliceArray.add (juce::var (entry));
        }

        root->setProperty ("slices", sliceArray);

        auto* patternObject = new juce::DynamicObject();
        patternObject->setProperty ("stepsPerBar", pattern.stepsPerBar);
        patternObject->setProperty ("bars", pattern.bars);
        patternObject->setProperty ("seed", juce::String (pattern.seed));

        juce::Array<juce::var> stepArray;

        for (const auto& step : pattern.steps)
        {
            auto* entry = new juce::DynamicObject();
            entry->setProperty ("slice", step.sliceIndex);
            entry->setProperty ("velocity", step.velocity);
            entry->setProperty ("semitones", step.semitones);
            entry->setProperty ("reverse", step.reverse);
            entry->setProperty ("ratchets", step.ratchets);
            entry->setProperty ("probability", step.probability);
            entry->setProperty ("locked", step.locked);

            stepArray.add (juce::var (entry));
        }

        patternObject->setProperty ("steps", stepArray);
        root->setProperty ("pattern", juce::var (patternObject));

        return juce::var (root);
    }

    bool ProjectState::migrate (juce::var& root, int foundVersion, juce::String& error)
    {
        juce::ignoreUnused (root);

        if (foundVersion > currentVersion)
        {
            error = "Project was created by a newer version of PHRAZ3 (v"
                     + juce::String (foundVersion) + ").";
            return false;
        }

        // v0 -> v1: nothing to transform yet, the schema is additive.

        return true;
    }

    bool ProjectState::fromVar (const juce::var& data, juce::String& error)
    {
        error.clear();

        auto* root = data.getDynamicObject();

        if (root == nullptr)
        {
            error = "Project data is not a JSON object.";
            return false;
        }

        if (getString (data, "format") != "phraz3")
        {
            error = "Not a PHRAZ3 project.";
            return false;
        }

        auto mutableRoot = data;
        const auto version = getInt (data, "version", 1);

        if (! migrate (mutableRoot, version, error))
            return false;

        const auto document = data.getProperty ("project", {});
        name = getString (document, "name", name);
        tempo = juce::jlimit (20.0, 300.0, (double) getFloat (document, "tempo", (float) tempo));
        key = getString (document, "key", key);
        masterGain = juce::jlimit (0.0f, 2.0f, getFloat (document, "masterGain", masterGain));
        transposeSemitones = juce::jlimit (-24, 24, getInt (document, "transposeSemitones"));
        pitchMode = pitchModeFromInt (getInt (document, "pitchMode", 0));
        phraseRate = juce::jlimit (0.25, 4.0, (double) getFloat (document, "phraseRate", 1.0f));
        monitorInput = getBool (document, "monitorInput");
        monitorInputGain = juce::jlimit (0.0f, 2.0f, getFloat (document, "monitorInputGain", 1.0f));
        midiTriggerMode = juce::jlimit (0, 1, getInt (document, "midiTriggerMode"));
        feelChance = juce::jlimit (0.0f, 1.0f, getFloat (document, "feelChance"));
        feelNudge = juce::jlimit (0.0f, 1.0f, getFloat (document, "feelNudge"));
        feelRandomPitch = juce::jlimit (0.0f, 1.0f, getFloat (document, "feelRandomPitch"));
        feelTighten = juce::jlimit (0.0f, 1.0f, getFloat (document, "feelTighten"));

        const auto busAVar = document.getProperty ("busA", {});
        busA.enabled = getBool (busAVar, "enabled");
        busA.filterType = juce::jlimit (0, 2, getInt (busAVar, "filterType"));
        busA.cutoffHz = juce::jlimit (30.0f, 20000.0f, getFloat (busAVar, "cutoffHz", 6000.0f));
        busA.resonance = juce::jlimit (0.0f, 1.0f, getFloat (busAVar, "resonance", 0.25f));
        busA.drive = juce::jlimit (0.0f, 1.0f, getFloat (busAVar, "drive", 0.25f));
        busA.level = juce::jlimit (0.0f, 2.0f, getFloat (busAVar, "level", 1.0f));

        const auto busBVar = document.getProperty ("busB", {});
        busB.enabled = getBool (busBVar, "enabled");
        busB.delayBeats = juce::jlimit (0.0625f, 4.0f, getFloat (busBVar, "delayBeats", 0.75f));
        busB.feedback = juce::jlimit (0.0f, 0.95f, getFloat (busBVar, "feedback", 0.35f));
        busB.reverbMix = juce::jlimit (0.0f, 1.0f, getFloat (busBVar, "reverbMix", 0.35f));
        busB.reverbSize = juce::jlimit (0.0f, 1.0f, getFloat (busBVar, "reverbSize", 0.65f));
        busB.level = juce::jlimit (0.0f, 2.0f, getFloat (busBVar, "level", 1.0f));

        if (auto* signature = document.getProperty ("timeSignature", {}).getArray())
        {
            if (signature->size() >= 2)
            {
                timeSignature.numerator = juce::jlimit (1, 32, (int) signature->getUnchecked (0));
                timeSignature.denominator = juce::jlimit (1, 32, (int) signature->getUnchecked (1));
            }
        }

        const auto source = data.getProperty ("source", {});
        sourcePath = getString (source, "path");
        sourceSampleRate = juce::jmax (8000.0, (double) getFloat (source, "sampleRate", 48000.0f));
        sourceChannels = juce::jlimit (1, 2, getInt (source, "channels", 2));

        const auto generation = data.getProperty ("generation", {});
        auto& p = pattern.params;
        p.complexity     = getFloat (generation, "complexity", p.complexity);
        p.randomness     = getFloat (generation, "randomness", p.randomness);
        p.repetition     = getFloat (generation, "repetition", p.repetition);
        p.syncopation    = getFloat (generation, "syncopation", p.syncopation);
        p.diversity      = getFloat (generation, "diversity", p.diversity);
        p.density        = getFloat (generation, "density", p.density);
        p.pitchVariation = getFloat (generation, "pitchVariation", p.pitchVariation);
        p.mutation       = getFloat (generation, "mutation", p.mutation);
        p.bars           = getInt (generation, "bars", p.bars);
        p.stepsPerBar    = getInt (generation, "stepsPerBar", p.stepsPerBar);
        p.scaleRoot      = getInt (generation, "scaleRoot", p.scaleRoot);
        p.scaleType      = getInt (generation, "scaleType", p.scaleType);
        p.seed           = (uint64_t) getString (generation, "seed", juce::String (p.seed)).getLargeIntValue();
        p.clampToLimits();

        slices.clear();

        if (auto* sliceArray = data.getProperty ("slices", {}).getArray())
        {
            for (const auto& entry : *sliceArray)
            {
                Slice slice;
                slice.id          = getInt (entry, "id", (int) slices.size());
                slice.sourceIndex = getInt (entry, "sourceIndex");
                slice.startSample = juce::jmax (0, getInt (entry, "startSample"));
                slice.endSample   = juce::jmax (slice.startSample, getInt (entry, "endSample"));
                slice.gain        = juce::jlimit (0.0f, 4.0f, getFloat (entry, "gain", 1.0f));
                slice.pan         = juce::jlimit (-1.0f, 1.0f, getFloat (entry, "pan"));
                slice.reversed    = getBool (entry, "reversed");
                slice.playbackRate = juce::jlimit (0.05f, 8.0f, getFloat (entry, "playbackRate", 1.0f));
                slice.stretch     = juce::jlimit (0.25f, 4.0f, getFloat (entry, "stretch", 1.0f));
                slice.tag         = getString (entry, "tag");
                slice.processed   = getBool (entry, "processed");
                slice.bus         = juce::jlimit (0, 2, getInt (entry, "bus"));
                slice.fade        = juce::jlimit (0.0f, 1.0f, getFloat (entry, "fade"));
                slice.pitch       = pitchFromVar (entry.getProperty ("pitch", {}));

                const auto fxVar = entry.getProperty ("fx", {});
                slice.fx.filterEnabled = getBool (fxVar, "filterEnabled");
                slice.fx.filterType    = juce::jlimit (0, 2, getInt (fxVar, "filterType"));
                slice.fx.cutoffHz      = juce::jlimit (30.0f, 20000.0f, getFloat (fxVar, "cutoffHz", 9000.0f));
                slice.fx.resonance     = juce::jlimit (0.0f, 1.0f, getFloat (fxVar, "resonance", 0.15f));
                slice.fx.drive         = juce::jlimit (0.0f, 1.0f, getFloat (fxVar, "drive"));
                slice.fx.tone          = juce::jlimit (0.0f, 1.0f, getFloat (fxVar, "tone", 0.6f));
                slice.fx.crush         = juce::jlimit (0.0f, 1.0f, getFloat (fxVar, "crush"));
                slice.fx.mix           = juce::jlimit (0.0f, 1.0f, getFloat (fxVar, "mix", 1.0f));

                if (auto* chainOrder = fxVar.getProperty ("order", {}).getArray())
                {
                    if (chainOrder->size() >= 3)
                        for (int slot = 0; slot < 3; ++slot)
                            slice.fx.order[slot] = juce::jlimit (0, 2, (int) chainOrder->getUnchecked (slot));
                }

                slices.push_back (slice);
            }
        }

        const auto patternObject = data.getProperty ("pattern", {});
        pattern.stepsPerBar = juce::jlimit (4, 32, getInt (patternObject, "stepsPerBar", p.stepsPerBar));
        pattern.bars        = juce::jlimit (1, 8, getInt (patternObject, "bars", p.bars));
        pattern.seed        = (uint64_t) getString (patternObject, "seed",
                                                    juce::String (p.seed)).getLargeIntValue();
        pattern.params      = p;
        pattern.steps.assign ((size_t) (pattern.bars * pattern.stepsPerBar), Step {});

        if (auto* stepArray = patternObject.getProperty ("steps", {}).getArray())
        {
            for (int i = 0; i < juce::jmin ((int) stepArray->size(), pattern.getNumSteps()); ++i)
            {
                const auto entry = stepArray->getUnchecked (i);
                auto& step = pattern.steps[(size_t) i];

                step.sliceIndex  = getInt (entry, "slice", -1);
                step.velocity    = juce::jlimit (0.0f, 1.5f, getFloat (entry, "velocity", 0.8f));
                step.semitones   = juce::jlimit (-24, 24, getInt (entry, "semitones"));
                step.reverse     = getBool (entry, "reverse");
                step.ratchets    = juce::jlimit (1, 4, getInt (entry, "ratchets", 1));
                step.probability = juce::jlimit (0.0f, 1.0f, getFloat (entry, "probability", 1.0f));
                step.locked      = getBool (entry, "locked");

                if (! juce::isPositiveAndBelow (step.sliceIndex, (int) slices.size()))
                    step.sliceIndex = -1;
            }
        }

        return true;
    }

    bool ProjectState::save (const juce::File& file, juce::String& error) const
    {
        error.clear();

        const auto json = juce::JSON::toString (toVar(), true);

        if (json.isEmpty())
        {
            error = "Could not serialise project.";
            return false;
        }

        if (! file.replaceWithText (json))
        {
            error = "Could not write: " + file.getFullPathName();
            return false;
        }

        return true;
    }

    bool ProjectState::load (const juce::File& file, juce::String& error)
    {
        error.clear();

        if (! file.existsAsFile())
        {
            error = "Project file not found.";
            return false;
        }

        juce::var parsed;

        if (juce::JSON::parse (file.loadFileAsString(), parsed).failed())
        {
            error = "Project file is not valid JSON.";
            return false;
        }

        return fromVar (parsed, error);
    }

    juce::MemoryBlock ProjectState::toMemoryBlock() const
    {
        juce::MemoryBlock block;
        const auto json = juce::JSON::toString (toVar(), false);
        block.append (json.toRawUTF8(), json.getNumBytesAsUTF8());
        return block;
    }

    bool ProjectState::fromMemoryBlock (const void* data, size_t numBytes, juce::String& error)
    {
        error.clear();

        if (data == nullptr || numBytes == 0)
        {
            error = "Empty project state.";
            return false;
        }

        const auto text = juce::String::fromUTF8 (static_cast<const char*> (data), (int) numBytes);
        juce::var parsed;

        if (juce::JSON::parse (text, parsed).failed())
        {
            error = "Project state is not valid JSON.";
            return false;
        }

        return fromVar (parsed, error);
    }
}
