#include <retroforge/engine/game_audio.hpp>
#include <retroforge/engine/trigger_system.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge;
using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

AssetId new_id() { return AssetId::generate().value(); }

AssetMetadata metadata(AssetKind kind, const std::vector<AssetId>& instruments = {})
{
    AssetMetadata info;
    info.id = new_id();
    info.kind = kind;
    info.display_name = "Test";
    info.description = "A test asset.";
    for (const auto& id : instruments) info.dependencies.push_back({id, "instrument"});
    return info;
}

struct Context : IEventContext {
    std::int64_t health{100};
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override
    {
        return health;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return false; }
    std::optional<EventValue> game_variable(const AssetId&, const std::string&) const override
    {
        return std::nullopt;
    }
};

// At 8000 frames a second. Nothing here opens a device.
struct World {
    AssetRegistry registry;
    Context context;
    ReputationStore reputation{registry};
    QuestLog quests{registry, context, reputation};
    AudioProcessor mixer{{8000, 1}, 64};
    GameAudio audio{registry, &mixer};
    EventInterpreter events{registry, context, reputation, quests};
    TriggerSystem triggers{registry, events};
    std::vector<EventReport> reports;
    AssetId hero = new_id();
    AssetId instrument = add<InstrumentDefinition>(
        metadata(AssetKind::instrument_definition), InstrumentData{});
    AssetId sound = add<SoundEffectDefinition>(
        metadata(AssetKind::sound_effect_definition, {instrument}), SoundEffectData{});
    AssetId town = song(instrument);
    AssetId battle = song(instrument);

    World()
    {
        set_audio_action_handlers(events, audio);
        events.set_listener([this](const EventReport& report) { reports.push_back(report); });
    }

    template <typename Definition, typename Data>
    AssetId add(const AssetMetadata& info, const Data& data)
    {
        REQUIRE(registry.register_asset(std::make_shared<const Definition>(info, data)));
        return info.id;
    }

    AssetId song(const AssetId& voice)
    {
        MusicData data;
        data.tempo_bpm = 125.0F; // A tick is 40 frames.
        data.patterns = {{768, {{0, 768, 69, 127}}}};
        data.tracks = {{"lead", voice, 1.0F, 0.0F, {{0, 0}}}};
        data.loop_end = 768;
        return add<MusicDefinition>(metadata(AssetKind::music_definition, {voice}), data);
    }

    void render(std::size_t frames)
    {
        std::vector<float> out(frames);
        mixer.render(out);
    }

    // Runs one action as an event and returns how it ended.
    EventReport run(const std::string& type, std::map<std::string, Operand> parameters = {})
    {
        EventData data;
        data.actions = {{"a", type, std::move(parameters), std::nullopt, 0, {}}};
        const auto id = add<EventDefinition>(metadata(AssetKind::event_definition), data);
        const auto before = reports.size();
        const auto started = events.start({{DefinitionScope::asset, id}, hero, {}});
        if (!started) {
            return {0, {}, {}, EventStatus::failed, {}, started.error()};
        }
        REQUIRE(events.update(std::chrono::milliseconds{0}));
        REQUIRE(reports.size() == before + 1);
        return reports.back();
    }

    bool ok(const std::string& type, std::map<std::string, Operand> parameters = {})
    {
        return run(type, std::move(parameters)).status == EventStatus::completed;
    }
};

Operand id(const AssetId& value) { return literal(value); }
Operand integer(std::int64_t value) { return literal(value); }
Operand number(double value) { return literal(value); }
Operand text(const char* value) { return literal(std::string(value)); }

} // namespace

TEST_CASE("A gameplay event plays a sound each time it is triggered", "[game_audio]")
{
    World world;
    REQUIRE(world.ok("audio.play_sound", {{"sound", id(world.sound)}}));
    REQUIRE(world.ok("audio.play_sound",
                     {{"sound", id(world.sound)}, {"volume", number(0.5)}, {"pan", number(-1)}}));
    world.render(64);
    REQUIRE(world.mixer.active_voices() == 2);
    REQUIRE_FALSE(world.ok("audio.play_sound",
                           {{"sound", id(world.sound)}, {"volume", number(2)}}));
}

TEST_CASE("Repeating the current music does not restart it", "[game_audio]")
{
    World world;
    REQUIRE(world.audio.play_music(world.town));
    REQUIRE(world.audio.play_music(world.town)); // Before any block is rendered.
    world.render(400);
    REQUIRE(world.mixer.music_position() == 10);
    REQUIRE(world.audio.play_music(world.town));
    world.render(400);
    REQUIRE(world.mixer.music_position() == 20);
    REQUIRE(world.mixer.resident_songs() == 1);

    // A waiting switch is dropped by asking for the current song again.
    REQUIRE(world.audio.play_music(world.battle,
                                   {.sync = MusicSync::bar, .keep_current = true}));
    world.render(40);
    REQUIRE(world.mixer.music_transition_pending());
    REQUIRE(world.audio.play_music(world.town));
    world.render(40);
    REQUIRE_FALSE(world.mixer.music_transition_pending());
    REQUIRE(world.mixer.music_position() == 22);

    // A paused song resumes where it was.
    REQUIRE(world.audio.pause_music());
    world.render(400);
    REQUIRE(world.audio.play_music(world.town));
    world.render(400);
    REQUIRE(world.mixer.music_state() == MusicState::playing);
    REQUIRE(world.mixer.music_position() == 32);

    REQUIRE(world.ok("audio.play_music",
                     {{"music", id(world.town)}, {"restart", literal(true)}}));
    world.render(400);
    REQUIRE(world.mixer.music_position() == 10);

    // A song that is fading out starts again.
    REQUIRE(world.audio.stop_music(1000));
    world.render(400);
    REQUIRE(world.audio.play_music(world.town));
    world.render(400);
    REQUIRE(world.mixer.music_position() == 10);
}

TEST_CASE("Events control music", "[game_audio]")
{
    World world;
    REQUIRE(world.ok("audio.play_music", {{"music", id(world.town)}}));
    world.render(400);
    REQUIRE(world.ok("audio.pause_music"));
    world.render(64);
    REQUIRE(world.mixer.music_state() == MusicState::paused);
    REQUIRE(world.ok("audio.resume_music"));
    REQUIRE(world.ok("audio.set_loop", {{"start", integer(0)}, {"end", integer(96)}}));
    REQUIRE(world.ok("audio.set_tempo", {{"bpm", number(250)}}));
    world.render(64);
    REQUIRE(world.mixer.music_state() == MusicState::playing);
    const auto before = world.mixer.music_position();
    world.render(400); // 20 ticks at the doubled tempo.
    REQUIRE(world.mixer.music_position() == before + 20);
    world.render(4000);
    REQUIRE(world.mixer.music_position() < 96);
    REQUIRE(world.ok("audio.play_music", {{"music", id(world.battle)},
                                          {"sync", text("loop_end")},
                                          {"fade_ms", integer(100)}}));
    world.render(64);
    REQUIRE(world.mixer.music_transition_pending());
    world.render(4000);
    REQUIRE_FALSE(world.mixer.music_transition_pending());
    REQUIRE(world.ok("audio.fade_music",
                     {{"volume", number(0.5)}, {"duration_ms", integer(10)}}));
    REQUIRE(world.ok("audio.set_bus_volume", {{"bus", text("music")}, {"volume", number(0.5)}}));
    REQUIRE(world.ok("audio.set_bus_pan", {{"bus", text("ui")}, {"pan", number(1)}}));
    REQUIRE(world.ok("audio.set_effects",
                     {{"bus", text("music")}, {"lowpass_hz", number(600)}, {"bits", integer(8)}}));
    REQUIRE(world.ok("audio.set_bus_muted", {{"bus", text("music")}, {"muted", literal(true)}}));
    std::vector<float> out(1024, 1.0F);
    world.mixer.render(out);
    REQUIRE(std::all_of(out.begin(), out.end(), [](float value) { return value == 0.0F; }));
    REQUIRE(world.ok("audio.stop_music", {{"fade_ms", integer(10)}}));
    world.render(400);
    REQUIRE(world.mixer.music_state() == MusicState::stopped);
}

TEST_CASE("Out of range audio parameters fail the action", "[game_audio]")
{
    World world;
    const auto music = id(world.town);
    REQUIRE_FALSE(world.ok("audio.play_music", {{"music", music}, {"sync", text("beat")}}));
    REQUIRE_FALSE(world.ok("audio.play_music", {{"music", music}, {"fade_ms", integer(-1)}}));
    REQUIRE_FALSE(world.ok("audio.play_music", {{"music", music}, {"fade_ms", integer(60001)}}));
    REQUIRE_FALSE(world.ok("audio.set_loop", {{"start", integer(9)}, {"end", integer(9)}}));
    REQUIRE_FALSE(world.ok("audio.set_tempo", {{"bpm", number(1)}}));
    REQUIRE_FALSE(world.ok("audio.set_bus_volume",
                           {{"bus", text("voice")}, {"volume", number(1)}}));
    REQUIRE_FALSE(world.ok("audio.set_effects", {{"bus", text("ui")}, {"bits", integer(17)}}));
}

TEST_CASE("Missing and incompatible audio references are reported", "[game_audio]")
{
    World world;
    const auto code = [](const core::Result<void>& result) {
        REQUIRE_FALSE(result);
        return result.error().code;
    };
    REQUIRE(code(world.audio.play_sound(new_id())) == "audio.reference.missing");
    REQUIRE(code(world.audio.play_music(new_id())) == "audio.reference.missing");
    REQUIRE(code(world.audio.play_sound(world.town)) == "audio.reference.kind");
    REQUIRE(code(world.audio.play_music(world.sound)) == "audio.reference.kind");
    REQUIRE(code(world.audio.play_music(world.song(new_id()))) == "audio.reference.missing");
    REQUIRE(code(world.audio.play_music(world.song(world.sound))) == "audio.reference.kind");

    // Literal references are refused before the event runs.
    const auto report = world.run("audio.play_music", {{"music", id(world.sound)}});
    REQUIRE(report.status == EventStatus::failed);
    REQUIRE(report.error->code == "invalid_reference");
    world.render(64);
    REQUIRE(world.mixer.music_state() == MusicState::stopped);
    REQUIRE(world.mixer.active_voices() == 0);
}

TEST_CASE("Without a device audio does nothing but still checks references", "[game_audio]")
{
    World world;
    GameAudio silent{world.registry, nullptr};
    REQUIRE(silent.play_sound(world.sound));
    REQUIRE(silent.play_music(world.town));
    REQUIRE(silent.stop_music());
    REQUIRE_FALSE(silent.play_music(new_id()));
}

TEST_CASE("Map, scene and gameplay triggers drive the music", "[game_audio]")
{
    World world;
    const auto trigger = [&world](TriggerCategory category, EventData event,
                                  std::map<std::string, Operand> match = {}) {
        const auto event_id =
            world.add<EventDefinition>(metadata(AssetKind::event_definition), event);
        TriggerData data;
        data.category = category;
        data.match = std::move(match);
        data.policy = TriggerPolicy::repeatable;
        data.event = {DefinitionScope::asset, event_id};
        world.add<TriggerDefinition>(metadata(AssetKind::trigger_definition), data);
    };
    const auto one = [](const std::string& type, std::map<std::string, Operand> parameters) {
        EventData data;
        data.actions = {{"a", type, std::move(parameters), std::nullopt, 0, {}}};
        return data;
    };
    trigger(TriggerCategory::map_loaded, one("audio.play_music", {{"music", id(world.town)}}));
    trigger(TriggerCategory::sequence_completed,
            one("audio.stop_music", {{"fade_ms", integer(100)}}), {{"key", text("intro")}});
    // Faster music while health is low.
    EventData hurry = one("audio.set_tempo", {{"bpm", number(250)}});
    Condition low;
    low.type = ConditionType::statistic;
    low.key = "health";
    low.maximum = 25;
    hurry.condition = low;
    trigger(TriggerCategory::item_used, hurry);

    std::vector<std::string> refused;
    world.triggers.set_error_listener(
        [&refused](const AssetId&, const Error& error) { refused.push_back(error.code); });
    const auto publish = [&world](TriggerCategory category, EventPayload fields = {}) {
        world.events.publish(GameplayNotification{category, world.hero, std::move(fields)});
        REQUIRE(world.events.update(std::chrono::milliseconds{0}));
    };
    publish(TriggerCategory::map_loaded);
    world.render(400);
    publish(TriggerCategory::map_loaded); // The same map again.
    publish(TriggerCategory::item_used);  // Healthy: no change.
    world.render(400);
    REQUIRE(world.mixer.music_position() == 20);
    world.context.health = 20;
    publish(TriggerCategory::item_used);
    world.render(400);
    REQUIRE(world.mixer.music_position() == 40);
    // As SequencePlayer sends it. Another scene leaves the music alone.
    publish(TriggerCategory::sequence_completed, {{"key", std::string("outro")}});
    world.render(64);
    REQUIRE(world.mixer.music_state() == MusicState::playing);
    publish(TriggerCategory::sequence_completed, {{"key", std::string("intro")}});
    world.render(1200);
    REQUIRE(world.mixer.music_state() == MusicState::stopped);
    REQUIRE(refused.empty());
}
