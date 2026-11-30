#include "project/PresetManager.h"

#include "audio/SourceManager.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace phraz3
{
    namespace
    {
        bool writeSourceToWav (const AudioSource& source, const juce::File& file)
        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();

            if (stream == nullptr)
                return false;

            const auto writerOptions = juce::AudioFormatWriterOptions {}
                                           .withSampleRate (source.getSampleRate())
                                           .withNumChannels (juce::jmax (1, source.getNumChannels()))
                                           .withBitsPerSample (24)
                                           .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::integral);

            auto writer = format.createWriterFor (stream, writerOptions);

            if (writer == nullptr)
                return false;

            writer->writeFromAudioSampleBuffer (source.getBuffer(), 0, source.getNumSamples());
            writer->flush();
            return true;
        }
    }

    bool PresetManager::isPresetFile (const juce::File& file)
    {
        return file.getFileExtension().equalsIgnoreCase (".phraz3p");
    }

    bool PresetManager::save (const ProjectState& project, const AudioSource::Ptr& source,
                              const juce::File& destination, juce::String& error)
    {
        error.clear();

        if (source == nullptr)
        {
            error = "There is no source audio to embed.";
            return false;
        }

        const auto tempDirectory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                       .getChildFile ("phraz3-preset-" + juce::String (juce::Time::currentTimeMillis()));
        tempDirectory.createDirectory();

        auto jsonFile = tempDirectory.getChildFile ("preset.json");
        auto wavFile = tempDirectory.getChildFile ("audio.wav");

        auto projectCopy = project;
        projectCopy.sourcePath.clear();

        if (! projectCopy.save (jsonFile, error))
        {
            tempDirectory.deleteRecursively();
            return false;
        }

        if (! writeSourceToWav (*source, wavFile))
        {
            error = "Could not encode the source audio.";
            tempDirectory.deleteRecursively();
            return false;
        }

        destination.getParentDirectory().createDirectory();

        auto stream = std::unique_ptr<juce::FileOutputStream> (destination.createOutputStream());

        if (stream == nullptr)
        {
            error = "Could not create: " + destination.getFullPathName();
            tempDirectory.deleteRecursively();
            return false;
        }

        juce::ZipFile::Builder builder;
        builder.addFile (jsonFile, 9, "preset.json");
        builder.addFile (wavFile, 6, "audio.wav");

        const auto written = builder.writeToStream (*stream, nullptr);
        stream->flush();
        tempDirectory.deleteRecursively();

        if (! written)
        {
            error = "Could not write the preset package.";
            return false;
        }

        return true;
    }

    bool PresetManager::load (const juce::File& presetFile, ProjectState& project,
                              AudioSource::Ptr& source, double targetSampleRate, juce::String& error)
    {
        error.clear();

        if (! presetFile.existsAsFile())
        {
            error = "Preset not found.";
            return false;
        }

        juce::ZipFile zip (presetFile);

        const auto jsonIndex = zip.getIndexOfFileName ("preset.json");

        if (jsonIndex < 0)
        {
            error = "Preset does not contain a project document.";
            return false;
        }

        std::unique_ptr<juce::InputStream> jsonStream (zip.createStreamForEntry (jsonIndex));

        if (jsonStream == nullptr)
        {
            error = "Could not read the preset document.";
            return false;
        }

        juce::var parsed;

        if (juce::JSON::parse (jsonStream->readEntireStreamAsString(), parsed).failed())
        {
            error = "Preset document is not valid JSON.";
            return false;
        }

        if (! project.fromVar (parsed, error))
            return false;

        project.sourcePath.clear();

        const auto audioIndex = zip.getIndexOfFileName ("audio.wav");

        if (audioIndex < 0)
        {
            // Presets without audio still load; the caller keeps the current source.
            source = nullptr;
            return true;
        }

        std::unique_ptr<juce::InputStream> audioStream (zip.createStreamForEntry (audioIndex));

        if (audioStream == nullptr)
        {
            error = "Could not read the embedded audio.";
            return false;
        }

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::move (audioStream)));

        if (reader == nullptr)
        {
            error = "Embedded audio is not readable.";
            return false;
        }

        const auto numSamples = (int) juce::jmin (juce::int64 (std::numeric_limits<int>::max() - 8),
                                                   reader->lengthInSamples);
        const auto numChannels = juce::jlimit (1, 2, (int) reader->numChannels);

        if (numSamples <= 0)
        {
            error = "Embedded audio is empty.";
            return false;
        }

        juce::AudioBuffer<float> buffer (numChannels, numSamples);

        if (! reader->read (&buffer, 0, numSamples, 0, true, numChannels > 1))
        {
            error = "Could not decode the embedded audio.";
            return false;
        }

        buffer = SourceManager::resample (buffer, reader->sampleRate,
                                          targetSampleRate > 0.0 ? targetSampleRate : reader->sampleRate);

        source = new AudioSource ("Preset audio", std::move (buffer),
                                   targetSampleRate > 0.0 ? targetSampleRate : reader->sampleRate);
        return true;
    }
}
