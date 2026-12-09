// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "engine/ChannelStrip.h"
#include "engine/EngineLimits.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "support/ReferenceAudio.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <vector>

namespace daw::test {

namespace {

constexpr int numSamples = 8;

using Samples = std::vector<float>;

// Processes one block of numSamples samples. input holds one value per input channel, repeated for
// every sample. Returns one block per output channel.
std::vector<Samples> processBlock(ChannelStrip& strip, const std::vector<float>& input,
                                  int rampLength = 0) {
    std::vector<Samples> inputs;
    inputs.reserve(input.size());
    for (const float value : input)
        inputs.emplace_back(numSamples, value);
    std::vector<Samples> outputs(static_cast<std::size_t>(strip.numOutputChannels()),
                                 Samples(numSamples, std::numeric_limits<float>::quiet_NaN()));

    std::vector<const float*> inputPointers;
    inputPointers.reserve(inputs.size());
    for (const Samples& channel : inputs)
        inputPointers.push_back(channel.data());
    std::vector<float*> outputPointers;
    outputPointers.reserve(outputs.size());
    for (Samples& channel : outputs)
        outputPointers.push_back(channel.data());

    strip.process(inputPointers, outputPointers, numSamples, rampLength);
    return outputs;
}

// The last sample of every output channel, after a block without ramps.
std::vector<float> levels(ChannelStrip& strip, const std::vector<float>& input) {
    std::vector<float> result;
    for (const Samples& channel : processBlock(strip, input))
        result.push_back(channel.back());
    return result;
}

Catch::Approx near(float value) { return Catch::Approx(value).margin(1e-6); }

} // namespace

TEST_CASE("A channel strip has a tap before and one after the fader", "[engine][strip]") {
    const ChannelStrip mono(1, loudestPanCentre);
    CHECK(mono.numInputChannels() == 1);
    CHECK(mono.numOutputChannels() == 3);
    CHECK(ChannelStrip::preFaderOutput(0) == 0);
    CHECK(mono.postFaderOutput(0) == 1);
    CHECK(mono.postFaderOutput(1) == 2);

    const ChannelStrip stereo(2, loudestPanCentre);
    CHECK(stereo.numInputChannels() == 2);
    CHECK(stereo.numOutputChannels() == 4);
    CHECK(ChannelStrip::preFaderOutput(1) == 1);
    CHECK(stereo.postFaderOutput(0) == 2);
    CHECK(stereo.postFaderOutput(1) == 3);
}

TEST_CASE("A channel strip has one or two channels", "[engine][strip]") {
    CHECK(ChannelStrip(0, loudestPanCentre).numInputChannels() == 1);
    CHECK(ChannelStrip(-3, loudestPanCentre).numInputChannels() == 1);
    CHECK(ChannelStrip(5, loudestPanCentre).numInputChannels() == 2);
}

TEST_CASE("The tap before the fader ignores fader, mute and pan", "[engine][strip]") {
    ChannelStrip strip(2, loudestPanCentre);
    strip.setFader(0.25f);
    strip.setMute(true);
    strip.setPan(1.0f);

    const auto outputs = levels(strip, {0.5f, -0.25f});
    CHECK(outputs[0] == 0.5f);
    CHECK(outputs[1] == near(-0.25f));
}

TEST_CASE("A mono channel strip pans its channel with the pan law", "[engine][strip]") {
    ChannelStrip strip(1, quietestPanCentre);
    strip.setPan(GENERATE(-1.0f, -0.3f, 0.0f, 0.6f, 1.0f));

    // At −6 dB in the centre, the levels of both sides add up to 1 at every position.
    const auto outputs = levels(strip, {1.0f});
    CHECK(outputs[1] + outputs[2] == near(1.0f));
}

TEST_CASE("A mono channel strip has the pan law's level in the centre", "[engine][strip]") {
    ChannelStrip strip(1, quietestPanCentre);
    auto outputs = levels(strip, {1.0f});
    CHECK(outputs[1] == near(0.5f));
    CHECK(outputs[2] == near(0.5f));

    strip.setPan(-1.0f);
    outputs = levels(strip, {1.0f});
    CHECK(outputs[1] == near(1.0f));
    CHECK(outputs[2] == near(0.0f));

    strip.setPan(1.0f);
    outputs = levels(strip, {1.0f});
    CHECK(outputs[1] == near(0.0f));
    CHECK(outputs[2] == near(1.0f));
}

TEST_CASE("A pan law of −3 dB keeps the power of a mono channel strip", "[engine][strip]") {
    // √½, a hair below −3 dB, where the powers add up to 1 exactly.
    ChannelStrip strip(1, std::numbers::sqrt2_v<float> / 2.0f);
    strip.setPan(GENERATE(-0.8f, 0.0f, 0.4f));

    const auto outputs = levels(strip, {1.0f});
    CHECK((outputs[1] * outputs[1]) + (outputs[2] * outputs[2]) == near(1.0f));
}

TEST_CASE("A stereo channel strip uses pan as a balance", "[engine][strip]") {
    ChannelStrip strip(2, loudestPanCentre);

    SECTION("Centred, both sides pass unchanged") {
        const auto outputs = levels(strip, {0.5f, -0.25f});
        CHECK(outputs[2] == 0.5f);
        CHECK(outputs[3] == near(-0.25f));
    }

    SECTION("Panned right, the left side follows the pan law down") {
        strip.setPan(0.5f);
        const auto outputs = levels(strip, {1.0f, 1.0f});
        const double angle = 0.75 * std::numbers::pi / 2.0;
        const double exponent = -2.0 * std::log2(static_cast<double>(loudestPanCentre));
        CHECK(outputs[2] ==
              near(static_cast<float>(std::pow(std::cos(angle), exponent)) / loudestPanCentre));
        CHECK(outputs[3] == 1.0f);
    }

    SECTION("Panned left, the right side follows the pan law down") {
        strip.setPan(-0.5f);
        const auto outputs = levels(strip, {1.0f, 1.0f});
        const double angle = 0.25 * std::numbers::pi / 2.0;
        const double exponent = -2.0 * std::log2(static_cast<double>(loudestPanCentre));
        CHECK(outputs[2] == 1.0f);
        CHECK(outputs[3] ==
              near(static_cast<float>(std::pow(std::sin(angle), exponent)) / loudestPanCentre));
    }

    SECTION("Hard left, the right side is silent") {
        strip.setPan(-1.0f);
        const auto outputs = levels(strip, {1.0f, 1.0f});
        CHECK(outputs[2] == 1.0f);
        CHECK(outputs[3] == near(0.0f));
    }
}

TEST_CASE("A channel strip gives the levels of a pan position without applying them",
          "[engine][strip]") {
    ChannelStrip mono(1, quietestPanCentre);
    const ChannelStrip stereo(2, quietestPanCentre);

    CHECK(mono.panLevels(0.0f)[0] == near(0.5f));
    CHECK(mono.panLevels(0.0f)[1] == near(0.5f));
    CHECK(mono.panLevels(-1.0f)[0] == near(1.0f));
    CHECK(mono.panLevels(-1.0f)[1] == near(0.0f));
    CHECK(mono.panLevels(3.0f)[1] == near(1.0f));
    CHECK(stereo.panLevels(0.0f)[0] == near(1.0f));
    CHECK(stereo.panLevels(0.0f)[1] == near(1.0f));
    CHECK(stereo.panLevels(1.0f)[0] == near(0.0f));
    CHECK(stereo.panLevels(1.0f)[1] == near(1.0f));

    // The strip's own pan stays centred.
    const auto outputs = levels(mono, {1.0f});
    CHECK(outputs[1] == near(0.5f));
}

TEST_CASE("The fader and mute set the level after the fader", "[engine][strip]") {
    ChannelStrip strip(2, loudestPanCentre);

    strip.setFader(0.5f);
    auto outputs = levels(strip, {1.0f, -1.0f});
    CHECK(outputs[2] == 0.5f);
    CHECK(outputs[3] == near(-0.5f));

    strip.setMute(true);
    outputs = levels(strip, {1.0f, -1.0f});
    CHECK(outputs[2] == 0.0f);
    CHECK(outputs[3] == 0.0f);

    strip.setMute(false);
    outputs = levels(strip, {1.0f, -1.0f});
    CHECK(outputs[2] == 0.5f);
}

TEST_CASE("Fader, pan and panCentre are kept within their limits", "[engine][strip]") {
    SECTION("A fader above the limit") {
        ChannelStrip strip(2, loudestPanCentre);
        strip.setFader(100.0f);
        CHECK(levels(strip, {1.0f, 1.0f})[2] == near(levelLimit));
    }

    SECTION("A negative or NaN fader") {
        ChannelStrip strip(2, loudestPanCentre);
        strip.setFader(GENERATE(-1.0f, std::numeric_limits<float>::quiet_NaN()));
        CHECK(levels(strip, {1.0f, 1.0f})[2] == 0.0f);
    }

    SECTION("A pan beyond the right edge or NaN") {
        ChannelStrip strip(2, loudestPanCentre);
        strip.setPan(5.0f);
        CHECK(levels(strip, {1.0f, 1.0f})[2] == near(0.0f));
        strip.setPan(std::numeric_limits<float>::quiet_NaN());
        CHECK(levels(strip, {1.0f, 1.0f})[2] == 1.0f);
    }

    SECTION("A panCentre outside the limits") {
        ChannelStrip loud(1, 1.0f);
        CHECK(levels(loud, {1.0f})[1] == near(loudestPanCentre));
        ChannelStrip quiet(1, 0.1f);
        CHECK(levels(quiet, {1.0f})[1] == near(quietestPanCentre));
    }
}

TEST_CASE("Fader and mute ramp over the ramp length", "[engine][strip][level]") {
    ChannelStrip strip(2, loudestPanCentre);

    // A new strip fades in like a new connection.
    auto outputs = processBlock(strip, {1.0f, 1.0f}, 4);
    CHECK(outputs[2][0] == near(0.25f));
    CHECK(outputs[2][1] == near(0.5f));
    CHECK(outputs[2][3] == 1.0f);
    CHECK(outputs[3][7] == 1.0f);

    strip.setMute(true);
    outputs = processBlock(strip, {1.0f, 1.0f}, 4);
    CHECK(outputs[2][0] == near(0.75f));
    CHECK(outputs[2][2] == near(0.25f));
    CHECK(outputs[2][3] == 0.0f);
    CHECK(outputs[0][3] == 1.0f);
}

TEST_CASE("A meter holds the highest magnitude until it is taken", "[engine][strip][meter]") {
    ChannelStrip strip(1, quietestPanCentre);
    strip.setFader(0.5f);

    (void)levels(strip, {-0.8f});
    (void)levels(strip, {0.4f});

    CHECK(strip.takePeak(0) == near(0.8f));
    CHECK(strip.takePeak(1) == near(0.2f));
    CHECK(strip.takePeak(2) == near(0.2f));
    CHECK(strip.takePeak(0) == 0.0f);

    (void)levels(strip, {0.4f});
    CHECK(strip.takePeak(0) == near(0.4f));
}

TEST_CASE("A meter leaves out NaN samples", "[engine][strip][meter]") {
    ChannelStrip strip(1, quietestPanCentre);
    (void)levels(strip, {std::numeric_limits<float>::quiet_NaN()});

    CHECK(strip.takePeak(0) == 0.0f);
}

TEST_CASE("A clip stays until it is reset", "[engine][strip][meter]") {
    ChannelStrip strip(2, loudestPanCentre);
    strip.setFader(0.5f);

    (void)levels(strip, {1.0f, -1.5f});
    CHECK(!strip.hasClipped(0));
    CHECK(strip.hasClipped(1));
    CHECK(!strip.hasClipped(3));

    (void)levels(strip, {0.0f, 0.0f});
    CHECK(strip.hasClipped(1));

    strip.resetClip(1);
    CHECK(!strip.hasClipped(1));
}

TEST_CASE("A channel the strip doesn't have has no meter", "[engine][strip][meter]") {
    ChannelStrip strip(1, loudestPanCentre);
    (void)levels(strip, {2.0f});

    CHECK(strip.takePeak(3) == 0.0f);
    CHECK(strip.takePeak(-1) == 0.0f);
    CHECK(!strip.hasClipped(3));
    strip.resetClip(-1);
}

namespace {

// The level of a side of a mono strip for a pan position, along the pan law of loudestPanCentre.
float panLevel(float pan, int side) {
    const double angle = (static_cast<double>(pan) + 1.0) * std::numbers::pi / 4.0;
    const double exponent = -2.0 * std::log2(static_cast<double>(loudestPanCentre));
    return static_cast<float>(std::pow(side == 0 ? std::cos(angle) : std::sin(angle), exponent));
}

// The graph of the channel strip render test and the changes it makes while rendering: a mono
// strip between hardware input 0 and three hardware outputs, the tap before the fader on output 0
// and the tap after it on outputs 1 and 2.
class StripScene {
public:
    static constexpr int numSamples = 96000; // 2 s at 48 kHz, long enough to listen to each change
    static constexpr int rampLength = 480;   // 10 ms

    explicit StripScene(GraphRenderer& renderer)
        : graph({.hardwareInputs = 1,
                 .hardwareOutputs = 3,
                 .maxBlockSize = 256,
                 .rampLength = rampLength},
                renderer),
          node(graph.addNode(strip)) {
        requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = 0},
                          {.node = node, .channel = 0});
        requireConnection(graph, {.node = node, .channel = ChannelStrip::preFaderOutput(0)},
                          {.node = graph.hardwareOutputNode(), .channel = 0});
        for (int side = 0; side < 2; ++side) {
            requireConnection(graph, {.node = node, .channel = strip->postFaderOutput(side)},
                              {.node = graph.hardwareOutputNode(), .channel = 1 + side});
        }
        REQUIRE(graph.commit() == GraphResult::ok);
        setTargets(0, 1.0f, 0.0f);
    }

    // Called before every block: lowers the fader after a quarter, mutes after half, unmutes and
    // pans left after three quarters.
    void change(int position) {
        const std::size_t made = sides[0].size();
        if (made == 1 && position >= numSamples / 4) {
            strip->setFader(0.5f);
            setTargets(position, 0.5f, 0.0f);
        } else if (made == 2 && position >= numSamples / 2) {
            strip->setMute(true);
            setTargets(position, 0.0f, 0.0f);
        } else if (made == 3 && position >= 3 * numSamples / 4) {
            strip->setMute(false);
            strip->setPan(-0.5f);
            setTargets(position, 0.5f, -0.5f);
        }
    }

    [[nodiscard]] bool madeAllChanges() const { return sides[0].size() == 4; }

    [[nodiscard]] juce::AudioBuffer<float> expected(const juce::AudioBuffer<float>& input) const {
        // Every path passes two connections, which fade in at the start.
        std::vector<float> connections =
            levelCurve({{.position = 0, .target = 1.0f}}, rampLength, numSamples);
        for (float& level : connections)
            level *= level;

        juce::AudioBuffer<float> result(3, numSamples);
        result.clear();
        addWithCurve(result, 0, input, 0, connections);
        int output = 1;
        for (const std::vector<LevelChange>& changes : sides) {
            std::vector<float> curve = levelCurve(changes, rampLength, numSamples);
            for (std::size_t sample = 0; sample < curve.size(); ++sample)
                curve[sample] *= connections[sample];
            addWithCurve(result, output++, input, 0, curve);
        }
        return result;
    }

private:
    // Records the targets of both sides for a fader level and a pan position.
    void setTargets(int position, float level, float pan) {
        int side = 0;
        for (std::vector<LevelChange>& changes : sides)
            changes.push_back({.position = position, .target = level * panLevel(pan, side++)});
    }

    std::shared_ptr<ChannelStrip> strip = std::make_shared<ChannelStrip>(1, loudestPanCentre);
    Graph graph;
    NodeId node;
    // The target changes of the left and right side, as the expectation needs them.
    std::array<std::vector<LevelChange>, 2> sides;
};

} // namespace

// The fader, mute and pan change while rendering. Like the other render tests, the render is
// checked against a computed expectation first.
TEST_CASE("A channel strip in the graph matches the reference", "[engine][strip][render]") {
    constexpr double sampleRate = 48000.0;
    constexpr std::array blockSizes{64, 1, 256, 100, 300, 37};

    GraphRenderer renderer;
    StripScene scene(renderer);
    const auto input = makeTestSignal(1, StripScene::numSamples);
    const auto rendered = renderInBlocks(renderer, input, 3, blockSizes,
                                         [&scene](int position) { scene.change(position); });

    CHECK(scene.madeAllChanges());
    checkAudio(scene.expected(input), rendered);

    const ReferenceCheck check =
        checkAgainstReference(rendered, sampleRate, "channel-strip", defaultReferenceDirectories(),
                              defaultTolerance, referenceModeFromEnvironment());
    INFO(check.message);
    CHECK(check.passed);
}

} // namespace daw::test
