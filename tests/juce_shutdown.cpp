// Shuts JUCE's singletons down when the test run ends, so the leak detector stays quiet.
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <juce_events/juce_events.h>

class JuceShutdown : public Catch::EventListenerBase
{
public:
    using Catch::EventListenerBase::EventListenerBase;
    void testRunEnded (const Catch::TestRunStats&) override
    {
        juce::DeletedAtShutdown::deleteAll();
        juce::MessageManager::deleteInstance();
    }
};
CATCH_REGISTER_LISTENER (JuceShutdown)
