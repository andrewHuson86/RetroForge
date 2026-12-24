#include <retroforge/engine/animation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge::core;
using namespace retroforge::engine;
using namespace std::chrono_literals;
using std::chrono::nanoseconds;

namespace {

// Frames 0, 1, ... with the given durations; frame n raises the event "n".
std::shared_ptr<const AnimationDefinition> make(
    const std::vector<std::uint32_t>& durations, bool loop = true,
    PlaybackDirection direction = PlaybackDirection::forward,
    CompletionBehavior completion = CompletionBehavior::hold_last_frame)
{
    AssetMetadata metadata;
    metadata.id = AssetId::generate().value();
    metadata.kind = AssetKind::animation;
    metadata.display_name = "Test";
    AnimationData data{{}, loop, direction, completion};
    for (const auto duration : durations) {
        const auto sprite = AssetId::generate().value();
        metadata.dependencies.push_back({sprite, "sprite"});
        data.frames.push_back({sprite, duration, {std::to_string(data.frames.size())}});
    }
    return std::make_shared<AnimationDefinition>(metadata, data);
}

std::string names(const std::vector<AnimationEvent>& events)
{
    std::string result;
    for (const auto& event : events) {
        result += event.name;
    }
    return result;
}

} // namespace

TEST_CASE("Animation frames change at exact times")
{
    const auto animation = make({100, 50});
    AnimationController controller;
    REQUIRE_FALSE(controller.sprite_id());
    const auto started = controller.start(animation);
    REQUIRE(started);
    REQUIRE(names(started.value()) == "0");
    REQUIRE(controller.sprite_id() == animation->data().frames[0].sprite_id);

    REQUIRE(controller.update(100ms - 1ns).events.empty());
    REQUIRE(controller.frame_index() == 0);
    REQUIRE(names(controller.update(1ns).events) == "1");
    REQUIRE(controller.sprite_id() == animation->data().frames[1].sprite_id);
    REQUIRE(names(controller.update(50ms).events) == "0");
    REQUIRE(controller.update(-1s).events.empty());
    REQUIRE(controller.frame_index() == 0);
}

TEST_CASE("Animation results do not depend on how time is split")
{
    const auto animation = make({7, 11, 13}, true, PlaybackDirection::ping_pong);
    const nanoseconds total = 1s;
    AnimationController whole;
    REQUIRE(whole.start(animation));
    const auto expected = whole.update(total);
    REQUIRE(expected.skipped_cycles == 0);

    for (const nanoseconds step : {nanoseconds{16'666'666}, nanoseconds{6'944'444},
                                   nanoseconds{33'000'001}, nanoseconds{100ms}}) {
        AnimationController split;
        REQUIRE(split.start(animation));
        std::vector<AnimationEvent> events;
        for (nanoseconds done{}; done < total;) {
            const nanoseconds next = std::min(step, total - done);
            for (const auto& event : split.update(next).events) {
                events.push_back(event);
            }
            done += next;
        }
        REQUIRE(events == expected.events);
        REQUIRE(split.frame_index() == whole.frame_index());
    }
}

TEST_CASE("Animation direction and completion are honoured")
{
    struct Case {
        PlaybackDirection direction;
        const char* loop;    // Events over the first seven frames.
        const char* oneShot;
        std::size_t first;
        std::size_t last;
    };
    for (const Case& c : {Case{PlaybackDirection::forward, "0120120", "012", 0, 2},
                          Case{PlaybackDirection::reverse, "2102102", "210", 2, 0},
                          Case{PlaybackDirection::ping_pong, "0121012", "01210", 0, 0}}) {
        AnimationController looping;
        std::string seen = names(looping.start(make({10, 10, 10}, true, c.direction)).value());
        seen += names(looping.update(60ms).events);
        REQUIRE(seen == c.loop);
        REQUIRE(looping.state() == AnimationState::playing);

        for (const auto completion : {CompletionBehavior::hold_last_frame,
                                      CompletionBehavior::return_to_first_frame,
                                      CompletionBehavior::hide}) {
            AnimationController controller;
            const auto animation = make({10, 10, 10}, false, c.direction, completion);
            seen = names(controller.start(animation).value());
            const auto length = std::string{c.oneShot}.size() * 10ms;
            const auto before = controller.update(length - 1ns);
            REQUIRE_FALSE(before.finished);
            seen += names(before.events);
            const auto end = controller.update(1ns);
            REQUIRE(end.finished);
            REQUIRE(end.events.empty());
            REQUIRE(seen == c.oneShot);
            REQUIRE(controller.state() == AnimationState::finished);
            REQUIRE_FALSE(controller.update(1s).finished);
            if (completion == CompletionBehavior::hide) {
                REQUIRE_FALSE(controller.sprite_id());
            } else {
                REQUIRE(controller.frame_index() ==
                        (completion == CompletionBehavior::hold_last_frame ? c.last : c.first));
            }
        }
    }

    AnimationController single;
    REQUIRE(single.start(make({10}, false, PlaybackDirection::ping_pong)));
    REQUIRE(single.update(10ms).finished);
}

TEST_CASE("Animations can be paused, stopped, restarted and changed")
{
    const auto first = make({10, 10});
    const auto second = make({10, 10});
    AnimationController controller;
    REQUIRE(controller.restart().empty());
    REQUIRE(controller.change(first));
    REQUIRE(controller.update(15ms).events.size() == 1);

    controller.pause();
    REQUIRE(controller.update(1s).events.empty());
    REQUIRE(controller.frame_index() == 1);
    controller.resume();
    REQUIRE(controller.update(4ms).events.empty());
    REQUIRE(names(controller.update(1ms).events) == "0");

    REQUIRE(controller.update(10ms).events.size() == 1);
    REQUIRE(controller.change(first).value().empty());
    REQUIRE(controller.frame_index() == 1);
    REQUIRE(names(controller.change(second).value()) == "0");
    REQUIRE(controller.sprite_id() == second->data().frames[0].sprite_id);

    controller.stop();
    controller.resume();
    REQUIRE(controller.state() == AnimationState::stopped);
    REQUIRE_FALSE(controller.sprite_id());
    REQUIRE(names(controller.restart()) == "0");

    REQUIRE_FALSE(controller.start(nullptr));
    REQUIRE_FALSE(controller.start(make({})));
    REQUIRE_FALSE(controller.start(make(std::vector<std::uint32_t>(3000, 4294967295U))));
    REQUIRE(controller.sprite_id() == second->data().frames[0].sprite_id);
}

TEST_CASE("A very large elapsed time is bounded and keeps its position")
{
    AnimationController controller;
    REQUIRE(controller.start(make({1, 1, 1})));
    const auto update = controller.update(nanoseconds::max());
    REQUIRE(update.events.size() <= AnimationController::max_frames_per_update + 3);
    REQUIRE(update.skipped_cycles > 0);
    // nanoseconds::max() is 9'223'372'036'854'775'807; modulo 3 ms is 775'807.
    REQUIRE(controller.frame_index() == 0);
    REQUIRE(controller.update(224'193ns).events.size() == 1);

    AnimationController once;
    REQUIRE(once.start(make({1, 1}, false)));
    REQUIRE(once.update(nanoseconds::max()).finished);
}

TEST_CASE("A moved-from animation controller is stopped")
{
    const auto animation = make({10, 10});
    AnimationController source;
    REQUIRE(source.start(animation));
    source.update(10ms);

    AnimationController moved{std::move(source)};
    REQUIRE(moved.frame_index() == 1);
    AnimationController assigned;
    assigned = std::move(moved);
    REQUIRE(assigned.frame_index() == 1);
    REQUIRE(names(assigned.update(10ms).events) == "0");

    for (AnimationController* empty : {&source, &moved}) {
        REQUIRE(empty->state() == AnimationState::stopped);
        REQUIRE(empty->update(1s).events.empty());
        REQUIRE_FALSE(empty->sprite_id());
        REQUIRE(empty->restart().empty());
        REQUIRE(empty->start(animation));
    }
}
