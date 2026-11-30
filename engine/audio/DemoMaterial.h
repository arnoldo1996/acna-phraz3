#pragma once

#include "audio/AudioSource.h"

namespace phraz3
{
    /**
        Deterministic demo material: twelve decaying bass hits with noise attacks
        plus one inharmonic sweep. Used by the demo loader and by analysis tests,
        because it exercises exactly the material PHRAZ3 is built for.
    */
    class DemoMaterial
    {
    public:
        static AudioSource::Ptr create (double sampleRate = (double) kEngineSampleRate);
    };
}
