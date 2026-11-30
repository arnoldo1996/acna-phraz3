#include "TestFramework.h"

#include <juce_events/juce_events.h>

#include <iostream>

namespace test
{
    std::vector<Case>& registry()
    {
        static std::vector<Case> cases;
        return cases;
    }

    int runAll (const juce::String& filter)
    {
        int passed = 0, failed = 0, skipped = 0;

        for (const auto& testCase : registry())
        {
            if (filter.isNotEmpty() && ! testCase.name.containsIgnoreCase (filter))
            {
                ++skipped;
                continue;
            }

            try
            {
                testCase.function();
                ++passed;
                std::cout << "  PASS  " << testCase.name << std::endl;
            }
            catch (const Failure& failure)
            {
                ++failed;
                std::cout << "  FAIL  " << testCase.name << "\n        " << failure.message << std::endl;
            }
            catch (const std::exception& exception)
            {
                ++failed;
                std::cout << "  FAIL  " << testCase.name << "\n        unexpected exception: "
                          << exception.what() << std::endl;
            }
        }

        std::cout << "\n" << passed << " passed, " << failed << " failed";

        if (skipped > 0)
            std::cout << ", " << skipped << " skipped";

        std::cout << std::endl;

        return failed == 0 ? 0 : 1;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialiser;

    const juce::String filter = argc > 1 ? juce::String (argv[1]) : juce::String();

    std::cout << "ACNA PHRAZ3 engine tests" << std::endl;
    return test::runAll (filter);
}
