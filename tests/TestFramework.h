#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <vector>

namespace test
{
    struct Case
    {
        juce::String name;
        std::function<void()> function;
    };

    struct Failure
    {
        juce::String message;
    };

    std::vector<Case>& registry();

    struct Registrar
    {
        Registrar (juce::String name, std::function<void()> function)
        {
            registry().push_back ({ std::move (name), std::move (function) });
        }
    };

    [[noreturn]] inline void fail (const juce::String& message, const char* file, int line)
    {
        throw Failure { juce::String (file) + ":" + juce::String (line) + "  " + message };
    }

    inline juce::String describe (bool value)                { return value ? "true" : "false"; }
    inline juce::String describe (int value)                 { return juce::String (value); }
    inline juce::String describe (unsigned int value)        { return juce::String (value); }
    inline juce::String describe (juce::int64 value)         { return juce::String (value); }
    inline juce::String describe (juce::uint64 value)        { return juce::String (value); }
    inline juce::String describe (float value)               { return juce::String (value); }
    inline juce::String describe (double value)              { return juce::String (value); }
    inline juce::String describe (const juce::String& value) { return value; }
    inline juce::String describe (const char* value)         { return juce::String (value); }

    int runAll (const juce::String& filter = {});
}

#define PHRASE_TEST(name)                                                   \
    static void name();                                                     \
    static ::test::Registrar name##_registrar (#name, name);                \
    static void name()

#define EXPECT_TRUE(condition)                                              \
    do { if (! (condition)) ::test::fail ("expected true: " #condition, __FILE__, __LINE__); } while (0)

#define EXPECT_FALSE(condition)                                             \
    do { if ((condition)) ::test::fail ("expected false: " #condition, __FILE__, __LINE__); } while (0)

#define EXPECT_EQ(actual, expected)                                         \
    do {                                                                    \
        const auto a_ = (actual);                                           \
        const auto e_ = (expected);                                         \
        if (! (a_ == e_))                                                   \
            ::test::fail (juce::String ("expected ") + ::test::describe (a_) \
                            + " == " + ::test::describe (e_), __FILE__, __LINE__); \
    } while (0)

#define EXPECT_NEAR(actual, expected, tolerance)                            \
    do {                                                                    \
        const double a_ = (double) (actual);                                \
        const double e_ = (double) (expected);                              \
        const double t_ = (double) (tolerance);                             \
        if (std::abs (a_ - e_) > t_)                                        \
            ::test::fail (juce::String ("expected ") + ::test::describe (a_) \
                            + " ~= " + ::test::describe (e_), __FILE__, __LINE__); \
    } while (0)
