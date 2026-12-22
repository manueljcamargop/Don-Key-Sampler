cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS Universal Binary architectures")
endif()
if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")
endif()

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "Static MSVC runtime")
endif()

project(DonKeySampler VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

option(DONKEY_BUILD_TESTS "Build automated C++ unit tests for Don-Key Sampler" ON)
set(DONKEY_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")

if(DONKEY_JUCE_DIR AND EXISTS "${DONKEY_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${DONKEY_JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(DonKeySamplerAssets
    NAMESPACE DonKeyAssets
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/don-key-icon-256.png"
)
set_target_properties(DonKeySamplerAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

set(DONKEY_PLUGIN_FORMATS VST3 Standalone)

juce_add_plugin(DonKeySampler
    COMPANY_NAME "Don Key Plugins"
    COMPANY_WEBSITE "https://github.com/manueljcamargop/Don-Key-Sampler"
    BUNDLE_ID "com.donkeyplugins.sampler"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE DnKy
    PLUGIN_CODE DkSm
    FORMATS ${DONKEY_PLUGIN_FORMATS}
    PRODUCT_NAME "Don Key Sampler"
    VST3_CATEGORIES "Instrument|Sampler|Synth"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/don-key-icon-256.png"
)

target_include_directories(DonKeySampler PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_sources(DonKeySampler PRIVATE
    Source/DSP/EngineTypes.h
    Source/DSP/GranularEngine.h
    Source/DSP/GranularEngine.cpp
    Source/DSP/ClassicSamplerEngine.h
    Source/DSP/ClassicSamplerEngine.cpp
    Source/DSP/FilterModule.h
    Source/DSP/FilterModule.cpp
    Source/DSP/ModulationMatrix.h
    Source/DSP/ModulationMatrix.cpp
    Source/DSP/MasterFXChain.h
    Source/DSP/MasterFXChain.cpp
    Source/Core/ParameterLayout.h
    Source/Core/ParameterLayout.cpp
    Source/Core/SampleManager.h
    Source/Core/SampleManager.cpp
    Source/Core/PluginProcessor.h
    Source/Core/PluginProcessor.cpp
    Source/UI/DonKeyLookAndFeel.h
    Source/UI/DonKeyLookAndFeel.cpp
    Source/UI/ScopeDisplays.h
    Source/UI/ScopeDisplays.cpp
    Source/UI/PluginEditor.h
    Source/UI/PluginEditor.cpp
)

target_compile_definitions(DonKeySampler PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_FLAC=1
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(DonKeySampler
    PRIVATE
        DonKeySamplerAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        $<$<PLATFORM_ID:Darwin>:juce::juce_recommended_lto_flags>
        juce::juce_recommended_warning_flags
)

if(DONKEY_BUILD_TESTS)
    juce_add_console_app(DonKeySamplerTests
        PRODUCT_NAME "Don Key Sampler Tests"
    )

    target_include_directories(DonKeySamplerTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    )

    target_sources(DonKeySamplerTests PRIVATE
        Source/DSP/EngineTypes.h
        Source/DSP/GranularEngine.h
        Source/DSP/GranularEngine.cpp
        Source/DSP/ClassicSamplerEngine.h
        Source/DSP/ClassicSamplerEngine.cpp
        Source/DSP/FilterModule.h
        Source/DSP/FilterModule.cpp
        Source/DSP/ModulationMatrix.h
        Source/DSP/ModulationMatrix.cpp
        Source/DSP/MasterFXChain.h
        Source/DSP/MasterFXChain.cpp
        Source/Core/ParameterLayout.h
        Source/Core/ParameterLayout.cpp
        Source/Core/SampleManager.h
        Source/Core/SampleManager.cpp
        Source/Core/PluginProcessor.h
        Source/Core/PluginProcessor.cpp
        Source/UI/DonKeyLookAndFeel.h
        Source/UI/DonKeyLookAndFeel.cpp
        Source/UI/ScopeDisplays.h
        Source/UI/ScopeDisplays.cpp
        Source/UI/PluginEditor.h
        Source/UI/PluginEditor.cpp
        Tests/TestSuites.h
        Tests/TestMain.cpp
        Tests/Phase1Tests.cpp
        Tests/Phase2Tests.cpp
        Tests/Phase3Tests.cpp
    )

    target_compile_definitions(DonKeySamplerTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_FLAC=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
    )

    target_link_libraries(DonKeySamplerTests
        PRIVATE
            DonKeySamplerAssets
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    enable_testing()
    add_test(NAME DonKeySamplerAllTests COMMAND DonKeySamplerTests)
endif()
