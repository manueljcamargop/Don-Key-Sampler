/*
  ==============================================================================
    Don-Key Sampler — Test Runner
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "TestSuites.h"

#include <juce_events/juce_events.h>

#include <iostream>

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    if (runPhase1Tests() != 0)
        return 1;

    if (runPhase2Tests() != 0)
        return 1;

    if (runPhase3Tests() != 0)
        return 1;

    std::cout << "=== ALL TESTS PASSED ===" << std::endl;
    return 0;
}
