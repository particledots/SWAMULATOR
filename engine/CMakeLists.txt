# The Swarmulator audio engine. Plain C++17, no JUCE, no plugin code.
# Later plugins can reuse this folder (four ramps with a "smart" mixer, offsets, chords, band-limiting, decimator, voices).

add_library(swarmulator_engine STATIC
    src/Engine.cpp
    src/Core.cpp
    src/Decimator.cpp
)

target_include_directories(swarmulator_engine PUBLIC include)
target_compile_features(swarmulator_engine PUBLIC cxx_std_17)

if(SWARMULATOR_BUILD_TESTS)
    add_executable(swarmulator_engine_test tests/engine_test.cpp)
    target_link_libraries(swarmulator_engine_test PRIVATE swarmulator_engine)
    add_test(NAME engine COMMAND swarmulator_engine_test)
endif()
