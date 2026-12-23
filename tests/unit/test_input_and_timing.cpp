#include <retroforge/engine/frame_clock.hpp>
#include <retroforge/engine/input.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>

using namespace std::chrono_literals;
using retroforge::engine::Action;
using retroforge::engine::FixedStepClock;
using retroforge::engine::InputState;
using retroforge::engine::Key;

TEST_CASE("FixedStepClock carries partial steps between frames")
{
    FixedStepClock clock({10ms, 5});

    REQUIRE(clock.advance(6ms) == 0);
    REQUIRE(clock.advance(6ms) == 1);
    REQUIRE(clock.advance(8ms) == 1);
    REQUIRE(clock.advance(0ms) == 0);
    REQUIRE(clock.advance(-5ms) == 0);
}

TEST_CASE("FixedStepClock gives the same step count at different frame rates")
{
    FixedStepClock fast({10ms, 5});
    FixedStepClock slow({10ms, 5});
    int fast_steps = 0;
    int slow_steps = 0;
    for (int i = 0; i < 250; ++i) fast_steps += fast.advance(4ms);
    for (int i = 0; i < 40; ++i) slow_steps += slow.advance(25ms);

    REQUIRE(fast_steps == 100);
    REQUIRE(slow_steps == 100);
}

TEST_CASE("FixedStepClock caps catch-up and drops the excess")
{
    FixedStepClock clock({10ms, 5});

    REQUIRE(clock.advance(1005ms) == 5);
    REQUIRE(clock.advance(5ms) == 1);
    REQUIRE(clock.advance(1ms) == 0);
}

TEST_CASE("InputState keeps a tap until a simulation step consumes it")
{
    InputState input;
    input.key_down(Key::space);
    input.key_up(Key::space);

    REQUIRE(input.pressed(Action::confirm));
    REQUIRE(input.released(Action::confirm));
    REQUIRE_FALSE(input.held(Action::confirm));

    input.end_step();
    REQUIRE_FALSE(input.pressed(Action::confirm));
    REQUIRE_FALSE(input.released(Action::confirm));
}

TEST_CASE("InputState treats two keys bound to one action as one action")
{
    InputState input;
    input.key_down(Key::w);
    input.end_step();
    input.key_down(Key::up);
    input.key_down(Key::up);
    REQUIRE_FALSE(input.pressed(Action::move_up));

    input.key_up(Key::w);
    REQUIRE(input.held(Action::move_up));
    REQUIRE_FALSE(input.released(Action::move_up));

    input.key_up(Key::up);
    REQUIRE_FALSE(input.held(Action::move_up));
    REQUIRE(input.released(Action::move_up));
}

TEST_CASE("InputState release_all releases held actions and ignores unknown keys")
{
    InputState input;
    input.key_down(Key::unknown);
    input.key_down(Key::a);
    input.key_down(Key::escape);
    input.end_step();
    input.release_all();

    REQUIRE_FALSE(input.held(Action::move_left));
    REQUIRE(input.released(Action::move_left));
    REQUIRE(input.released(Action::cancel));
}
