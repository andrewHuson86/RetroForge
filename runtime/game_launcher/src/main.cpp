#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/core/version.hpp>
#include <retroforge/engine/animation.hpp>
#include <retroforge/engine/audio.hpp>
#include <retroforge/engine/frame_clock.hpp>
#include <retroforge/engine/identity.hpp>
#include <retroforge/engine/input_system.hpp>
#include <retroforge/engine/inventory_ui.hpp>
#include <retroforge/engine/menus.hpp>
#include <retroforge/engine/progression.hpp>
#include <retroforge/engine/skills.hpp>
#include <retroforge/engine/movement.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/resource_manager.hpp>
#include <retroforge/engine/sprite.hpp>
#include <retroforge/engine/ui.hpp>
#include <retroforge/engine/window_system.hpp>

#include <chrono>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <thread>
#include <vector>

namespace {

namespace core = retroforge::core;

// Stand-ins for project data until assets are loaded from a project.
core::SpriteDefinition demo_definition(
    const char* name, core::AssetId texture, const core::SpriteData& data)
{
    core::AssetMetadata metadata;
    metadata.id = core::AssetId::generate().value();
    metadata.kind = core::AssetKind::sprite;
    metadata.display_name = name;
    metadata.dependencies = {{texture, std::string{core::sprite_texture_role}}};
    return {std::move(metadata), data};
}

core::AnimationDefinition demo_animation(core::AssetId first, core::AssetId second)
{
    core::AssetMetadata metadata;
    metadata.id = core::AssetId::generate().value();
    metadata.kind = core::AssetKind::animation;
    metadata.display_name = "Blink";
    const std::string role{core::animation_sprite_role};
    metadata.dependencies = {{first, role}, {second, role}};
    return {std::move(metadata), {{{first, 400, {}}, {second, 400, {}}}}};
}

// Demo items, a wearer and a chest for the inventory screens.
struct DemoBag {
    core::AssetRegistry registry;
    std::unique_ptr<retroforge::engine::Character> hero;
    std::unique_ptr<retroforge::engine::Container> chest;

    core::AssetMetadata metadata(core::AssetKind kind, const char* name,
                                 const char* description = "")
    {
        core::AssetMetadata data;
        data.id = core::AssetId::generate().value();
        data.kind = kind;
        data.display_name = name;
        data.description = description;
        return data;
    }

    core::AssetId add(std::shared_ptr<const core::AssetDefinition> asset)
    {
        return registry.register_asset(asset) ? asset->id() : core::AssetId{};
    }

    bool build()
    {
        namespace engine = retroforge::engine;
        using core::AssetKind;
        const auto layout = add(std::make_shared<const core::EquipmentLayout>(
            metadata(AssetKind::equipment_layout, "Body"),
            core::EquipmentLayoutData{{"hand", "body"}, {"weapon", "armor"}}));
        core::EffectData vigor;
        vigor.timing = core::EffectTiming::timed;
        vigor.duration_ms = 10000;
        vigor.modifiers = {{"strength", 1}};
        const auto effect = add(std::make_shared<const core::EffectDefinition>(
            metadata(AssetKind::effect_definition, "Vigor"), vigor));
        const auto item = [&](const char* name, const char* description, core::ItemData data) {
            return add(std::make_shared<const core::ItemDefinition>(
                metadata(AssetKind::item_definition, name, description), std::move(data)));
        };
        core::ItemData apple;
        apple.weight = 1;
        apple.stack_limit = 10;
        apple.usable = true;
        apple.consumable = true;
        apple.use = core::ItemUseData{};
        apple.use->effects = {effect};
        core::ItemData sword;
        sword.weight = 5;
        sword.equipment = "weapon";
        core::ItemData armor;
        armor.weight = 12;
        armor.equipment = "armor";
        core::ItemData key;
        key.quest_item = true;
        core::ItemData rock;
        rock.weight = 8;
        rock.stack_limit = 5;
        const auto wearable = [&](core::AssetId id, const char* slot,
                                  core::EquipmentStats requirements) {
            auto data = metadata(AssetKind::equipment_definition, "Wearable");
            data.dependencies = {{id, "item"}, {layout, "layout"}};
            core::EquipmentData worn;
            worn.slots = {slot};
            worn.requirements = std::move(requirements);
            add(std::make_shared<const core::EquipmentDefinition>(std::move(data), worn));
        };
        const auto apple_id = item("Apple", "Restores some vigor.", apple);
        const auto sword_id = item("Sword", "A plain blade.", sword);
        const auto armor_id = item("Armor", "Needs strength 5.", armor);
        const auto key_id = item("Old key", "Opens something.", key);
        const auto rock_id = item("Rock", "Very heavy.", rock);
        core::ItemData light;
        light.weight = 1;
        const auto rope_id = item("Rope", "Long and strong.", light);
        const auto torch_id = item("Torch", "Not lit.", light);
        wearable(sword_id, "hand", {});
        wearable(armor_id, "body", {{"strength", 5}});

        auto person = metadata(AssetKind::character_definition, "Hero");
        person.dependencies = {{layout, "layout"}};
        core::CharacterData character;
        character.statistics = {{"strength", 1}};
        character.max_stacks = 8;
        character.max_weight = 40;
        const auto person_id =
            add(std::make_shared<const core::CharacterDefinition>(person, character));
        auto made = engine::Character::create(registry, person_id);
        if (!made) return false;
        hero = std::move(made.value());

        auto box = metadata(AssetKind::container_definition, "Chest");
        box.dependencies = {{rock_id, "content.rocks"}};
        core::ContainerData contents;
        contents.contents = {{"rocks", 2}};
        const auto box_id =
            add(std::make_shared<const core::ContainerDefinition>(box, contents));
        auto chest_made = engine::Container::create(registry, box_id);
        if (!chest_made) return false;
        chest = std::move(chest_made.value());

        auto& bag = hero->inventory();
        return chest->open() && bag.add(apple_id, 3) && bag.add(sword_id, 1) &&
               bag.add(armor_id, 1) && bag.add(key_id, 1) && bag.add(rock_id, 1) &&
               bag.add(rope_id, 1) && bag.add(torch_id, 1);
    }
};

} // namespace

int main()
{
    retroforge::engine::WindowSystem window;
    const auto window_result = window.initialize();
    if (!window_result) {
        std::cerr << "Failed to initialize RetroForge window: "
                  << window_result.error().message << '\n';
        return 1;
    }

    retroforge::engine::PixelArtRenderer renderer;
    retroforge::engine::PixelArtRendererConfig renderer_config;
    renderer_config.logical_width = 320;
    renderer_config.logical_height = 180;
    renderer_config.integer_scaling = true;

    const auto renderer_result = renderer.initialize(window, renderer_config);
    if (!renderer_result) {
        std::cerr << "Failed to initialize pixel-art renderer: "
                  << renderer_result.error().message << '\n';
        window.shutdown();
        return 1;
    }

    retroforge::engine::ResourceManager resources;
    const auto resources_ready = resources.initialize(renderer);
    const auto base = retroforge::engine::executable_directory();
    if (!resources_ready || !base) {
        std::cerr << (!resources_ready ? resources_ready.error() : base.error()).message << '\n';
        return 1;
    }
    const auto image_id = core::AssetId::generate().value();
    const auto sheet_id = core::AssetId::generate().value();
    const auto load = [&](const char* name, const char* file) {
        const auto loaded = resources.load_texture(name, base.value() / "assets" / file);
        return loaded
            ? resources.texture(loaded.value())
            : core::Result<retroforge::engine::TextureResource>::failure(loaded.error());
    };
    const auto image = load("demo_sprite", "demo_sprite.png");
    const auto sheet = load("demo_sheet", "demo_sheet.png");
    if (!image || !sheet) {
        std::cerr << (!image ? image.error() : sheet.error()).message << '\n';
        return 1;
    }

    // The sheet holds two 16x16 frames side by side.
    constexpr core::RectI arrow{0, 0, 16, 16};
    constexpr core::RectI flag{16, 0, 16, 16};
    const auto player = demo_definition("Player", image_id, {{}, {64, 64}, {32, 32}});
    struct Placed {
        core::SpriteDefinition definition;
        core::Vec2i position;
    };
    const std::vector<Placed> scenery{
        {demo_definition("Arrow", sheet_id, {arrow, {32, 32}, {16, 32}}), {48, 132}},
        {demo_definition("Arrow mirrored", sheet_id, {arrow, {32, 32}, {16, 32}, {}, true}), {88, 132}},
        {demo_definition("Flag", sheet_id, {flag, {}, {8, 16}}), {232, 132}},
        {demo_definition("Flag upside down", sheet_id, {flag, {}, {8, 16}, {}, false, true}), {256, 132}},
        {demo_definition("Flag large", sheet_id, {flag, {48, 48}, {24, 48}}), {284, 132}},
    };

    // One animated sprite, alternating between the two sheet images.
    const auto blink_arrow = demo_definition("Blink arrow", sheet_id, {arrow, {32, 32}, {16, 32}});
    const auto blink_flag = demo_definition("Blink flag", sheet_id, {flag, {32, 32}, {16, 32}});
    retroforge::engine::AnimationController blink;
    const auto blinking = blink.start(std::make_shared<core::AnimationDefinition>(
        demo_animation(blink_arrow.id(), blink_flag.id())));
    if (!blinking) {
        std::cerr << blinking.error().message << '\n';
        return 1;
    }

    std::ifstream ui_file(base.value() / "assets" / "demo_ui.json");
    const std::string ui_document{std::istreambuf_iterator<char>(ui_file), {}};
    auto ui_screens = retroforge::engine::parse_ui_screens(ui_document);
    if (!ui_screens) {
        std::cerr << ui_screens.error().message << '\n';
        return 1;
    }
    retroforge::engine::Ui ui;
    if (const auto loaded = ui.load(std::move(ui_screens).value()); !loaded) {
        std::cerr << loaded.error().message << '\n';
        return 1;
    }
    retroforge::engine::StandardMenus menus{ui};
    auto menu_settings = retroforge::engine::parse_menu_settings(ui_document);
    if (!menu_settings || !menus.set_settings(std::move(menu_settings).value())) {
        std::cerr << "Could not read the menu settings.\n";
        return 1;
    }
    // Demo saves last only while the runtime runs.
    std::vector<std::string> save_slots(3);
    int saves = 0;
    menus.set_slots(save_slots);
    DemoBag demo;
    if (!demo.build()) {
        std::cerr << "Could not create the demonstration inventory.\n";
        return 1;
    }
    retroforge::engine::EffectStore effects{demo.registry};
    retroforge::engine::ProgressionStore progression{demo.registry};
    retroforge::engine::SkillStore skills{demo.registry, progression};
    retroforge::engine::SpellStore spells{demo.registry, skills, effects};
    retroforge::engine::ItemUser item_user{demo.registry, effects, spells};
    retroforge::engine::InventoryUi inventory_ui{
        ui, demo.registry, *demo.hero, &item_user, demo.chest.get()};

    const retroforge::engine::UiImageLookup ui_images = [&](std::string_view name) {
        std::optional<retroforge::engine::SpriteDrawCommand> command;
        if (name == "flag") {
            command.emplace();
            command->texture = sheet.value().texture;
            command->source = flag;
        }
        if (name == "blink") {
            command.emplace();
            command->texture = sheet.value().texture;
            command->source = blink.sprite_id() == blink_arrow.id() ? arrow : flag;
        }
        return command;
    };

    std::cout << retroforge::engine::identity() << " v"
              << retroforge::core::version()
              << " - pixel-art renderer ready. Move with WASD, arrows or a gamepad; F11 toggles fullscreen; M or gamepad Start opens the menu; T toggles a test tone; Escape, gamepad Back or close to exit.\n";

    namespace engine = retroforge::engine;
    bool runtime_failed = false;
    using retroforge::engine::Action;
    using retroforge::engine::WindowEventType;

    // One input player owns the keyboard and every gamepad.
    retroforge::engine::InputSystem input;
    const auto player_one = input.add_player();
    if (const auto assigned = input.assign(retroforge::engine::keyboard_device, player_one); !assigned) {
        std::cerr << assigned.error().message << '\n';
        return 1;
    }
    retroforge::engine::FixedStepClock clock;
    auto previous = std::chrono::steady_clock::now();
    engine::EntityManager entities;
    engine::ComponentManager components{entities};
    engine::CollisionSystem collisions{entities, components};
    engine::MovementSystem movement{entities, components, collisions};
    if (const auto registered = engine::register_built_in_components(components); !registered) {
        std::cerr << registered.error().message << '\n';
        return 1;
    }
    const auto add_box = [&](core::Vec2f position, core::BoundingBox bounds) {
        const auto id = entities.create();
        engine::TransformComponent transform;
        transform.position = position;
        engine::ColliderComponent collider;
        collider.bounds = bounds;
        const bool added = components.attach(id, transform) && components.attach(id, collider);
        return added ? id : core::EntityId{};
    };

    // The player's position is the center of its sprite.
    const auto hero = add_box({176, 88}, {{-32, -32}, {32, 32}});
    engine::MovementComponent walking;
    walking.speed = 120;
    walking.acceleration = 900;
    walking.deceleration = 900;
    const bool hero_added = static_cast<bool>(components.attach(hero, walking));

    // Walls just outside the screen, and one visible block.
    const float width = static_cast<float>(renderer_config.logical_width);
    const float height = static_cast<float>(renderer_config.logical_height);
    constexpr core::RectI block{248, 40, 32, 48};
    const bool walls_added =
        add_box({0, 0}, {{-16, 0}, {0, height}}).value != 0 &&
        add_box({width, 0}, {{0, 0}, {16, height}}).value != 0 &&
        add_box({0, 0}, {{0, -16}, {width, 0}}).value != 0 &&
        add_box({0, height}, {{0, 0}, {width, 16}}).value != 0 &&
        add_box({248, 40}, {{0, 0}, {32, 48}}).value != 0;
    if (!hero_added || !walls_added) {
        std::cerr << "Could not create the demonstration entities.\n";
        return 1;
    }

    // Audio is optional: the game still runs without a device.
    engine::AudioSystem audio;
    if (const auto started = audio.initialize(); !started) {
        std::cerr << started.error().message << '\n';
    }
    bool tone_on = false;

    // Generated demo sounds until sample assets can be loaded from disk.
    const auto demo_sample = [&audio](float frequency, float seconds, bool fade) {
        engine::AudioSample sample;
        const auto frames = static_cast<int>(seconds * static_cast<float>(sample.sample_rate));
        for (int i = 0; i < frames; ++i) {
            const float time = static_cast<float>(i) / static_cast<float>(sample.sample_rate);
            const float level = fade ? 0.3F * (1.0F - time / seconds) : 0.1F;
            sample.data.push_back(level * std::sin(6.2831853F * frequency * time));
        }
        engine::SampleId id;
        if (auto* mixer = audio.mixer()) {
            if (const auto loaded = mixer->load_sample(std::move(sample))) {
                id = loaded.value();
            }
        }
        return id;
    };
    const auto beep = demo_sample(880.0F, 0.4F, true);
    const auto hum = demo_sample(220.0F, 1.0F, false); // Whole cycles, so it loops cleanly.
    engine::VoiceId hum_voice;
    float beep_pan = -1.0F;

    // Synthesizer preview: I plays the next instrument, O the next sound effect.
    using retroforge::core::Waveform;
    const std::array<std::pair<const char*, retroforge::core::InstrumentData>, 5> instruments{{
        {"square", {}},
        {"triangle", {.waveform = Waveform::triangle}},
        {"sawtooth", {.waveform = Waveform::sawtooth, .volume = 0.3F}},
        {"sine with vibrato",
         {.waveform = Waveform::sine, .release_ms = 300, .vibrato_hz = 6.0F,
          .vibrato_cents = 60.0F}},
        {"noise", {.waveform = Waveform::noise, .volume = 0.3F}},
    }};
    struct DemoEffect {
        const char* name;
        std::size_t instrument;
        retroforge::core::SoundEffectData data;
    };
    const std::array<DemoEffect, 3> demo_effects{{
        {"jump", 0, {.note = 60, .duration_ms = 150, .slide_semitones = 12.0F}},
        {"laser", 2, {.note = 84, .duration_ms = 200, .slide_semitones = -36.0F}},
        {"explosion", 4, {.note = 57, .duration_ms = 400, .slide_semitones = -24.0F}},
    }};
    std::size_t next_instrument = 0;
    std::size_t next_effect = 0;
    const auto preview = [&audio](const char* name,
                                  const retroforge::core::InstrumentData& instrument,
                                  const engine::SynthNote& note) {
        if (auto* mixer = audio.mixer()) {
            if (const auto played = mixer->play_note(instrument, note); played) {
                std::cout << "Synth: " << name << '\n';
            } else {
                std::cerr << played.error().message << '\n';
            }
        }
    };

    // Demo song: P plays or pauses, K stops, L changes the tempo. Positions are
    // in ticks, 96 to a quarter note.
    engine::SongId demo_song;
    engine::SongId other_song; // N switches between the two.
    if (auto* mixer = audio.mixer()) {
        retroforge::core::MusicData music;
        music.loop_start = 768; // Two bars of bass alone, then a four-bar loop.
        music.loop_end = 2304;
        retroforge::core::MusicPattern bass{768, {}};
        retroforge::core::MusicPattern lead{768, {}};
        for (std::uint32_t beat = 0; beat < 8; ++beat) {
            bass.notes.push_back({beat * 96, 48, beat < 4 ? 45U : 41U, 110});
        }
        const std::array<std::uint32_t, 8> melody{69, 72, 76, 72, 65, 69, 72, 69};
        for (std::uint32_t i = 0; i < melody.size(); ++i) {
            lead.notes.push_back({i * 96, 72, melody[i], 90});
        }
        music.patterns = {bass, lead};
        // The instruments are passed in directly, so the ids only need to be set.
        const auto id = retroforge::core::AssetId::generate();
        if (id) {
            music.tracks = {
                {"bass", id.value(), 0.6F, -0.3F, {{0, 0}, {0, 768}, {0, 1536}}},
                {"lead", id.value(), 0.4F, 0.3F, {{1, 768}, {1, 1536}}}};
            const std::array song_instruments{instruments[1].second, instruments[0].second};
            if (const auto loaded = mixer->load_song(music, song_instruments)) {
                demo_song = loaded.value();
            } else {
                std::cerr << loaded.error().message << '\n';
            }
            // The second song is the first a fourth higher.
            for (auto& pattern : music.patterns) {
                for (auto& note : pattern.notes) note.note += 5;
            }
            if (const auto loaded = mixer->load_song(music, song_instruments)) {
                other_song = loaded.value();
            } else {
                std::cerr << loaded.error().message << '\n';
            }
        }
    }
    const std::array<float, 3> tempos{120.0F, 180.0F, 80.0F};
    std::size_t tempo_index = 0;
    bool on_other_song = false;
    bool short_loop = false;
    const std::array<std::pair<const char*, engine::BusEffects>, 6> bus_presets{{
        {"off", {}},
        {"low-pass", {.lowpass_hz = 600.0F}},
        {"echo", {.delay_ms = 300.0F, .delay_feedback = 0.4F, .delay_mix = 0.6F}},
        {"reverb", {.reverb_size = 0.8F, .reverb_mix = 0.7F}},
        {"distortion", {.drive = 0.6F}},
        {"retro crush", {.bits = 4, .downsample = 6}},
    }};
    std::size_t effect_index = 0;
    const std::array<float, 3> rates{1.0F, 1.25F, 0.75F};
    std::size_t rate_index = 0;

    int menu_scale = 1;
    bool in_game = false;   // Started from the title, so M and Start pause.
    bool menu_locked = false; // At the title or game over, which M cannot close.
    while (window.is_open()) {
        bool toggle_menu = false;
        for (const auto& event : window.poll_events()) {
            if (event.type == WindowEventType::key_pressed &&
                event.key == retroforge::engine::Key::f11) {
                const auto toggled = window.set_fullscreen(!window.is_fullscreen());
                if (!toggled) {
                    std::cerr << toggled.error().message << '\n';
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::t) {
                const engine::AudioCommand command{tone_on
                    ? engine::AudioCommandType::stop_test_tone
                    : engine::AudioCommandType::start_test_tone};
                if (const auto sent = audio.submit(command); sent) {
                    tone_on = !tone_on;
                    std::cout << (tone_on ? "Test tone on.\n" : "Test tone off.\n");
                } else {
                    std::cerr << sent.error().message << '\n';
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::y) {
                if (auto* mixer = audio.mixer()) {
                    if (const auto played = mixer->play(beep, {.pan = beep_pan}); played) {
                        beep_pan = -beep_pan;
                    } else {
                        std::cerr << played.error().message << '\n';
                    }
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::u) {
                if (auto* mixer = audio.mixer()) {
                    if (hum_voice.value != 0) {
                        if (mixer->stop(hum_voice)) {
                            hum_voice = {};
                        }
                    } else if (const auto played = mixer->play(
                                   hum, {.bus = engine::AudioBus::ambience, .loop = true})) {
                        hum_voice = played.value();
                    } else {
                        std::cerr << played.error().message << '\n';
                    }
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::i) {
                const auto& [name, instrument] = instruments[next_instrument];
                next_instrument = (next_instrument + 1) % instruments.size();
                preview(name, instrument, {engine::note_frequency(69), 500});
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::o) {
                const auto& effect = demo_effects[next_effect];
                next_effect = (next_effect + 1) % demo_effects.size();
                preview(effect.name, instruments[effect.instrument].second,
                        engine::effect_note(effect.data));
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::p) {
                if (auto* mixer = audio.mixer()) {
                    // The state is from the last audio block.
                    const auto state = mixer->music_state();
                    if (state == engine::MusicState::playing) {
                        if (mixer->pause_music()) std::cout << "Music paused.\n";
                    } else if (state == engine::MusicState::paused) {
                        if (mixer->resume_music()) std::cout << "Music resumed.\n";
                    } else if (mixer->play_music(demo_song)) {
                        tempo_index = 0;
                        rate_index = 0;
                        short_loop = false;
                        on_other_song = false;
                        std::cout << "Music playing.\n";
                    }
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::k) {
                if (auto* mixer = audio.mixer(); mixer && mixer->stop_music()) {
                    std::cout << "Music stopped.\n";
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::l) {
                auto* mixer = audio.mixer();
                if (mixer && mixer->music_state() != engine::MusicState::stopped) {
                    const auto next = (tempo_index + 1) % tempos.size();
                    if (mixer->set_music_tempo(tempos[next])) {
                        tempo_index = next;
                        std::cout << "Tempo: " << tempos[next] << '\n';
                    }
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::n) {
                auto* mixer = audio.mixer();
                const bool other = !on_other_song;
                if (mixer && mixer->switch_music(other ? other_song : demo_song,
                        {.sync = engine::MusicSync::bar, .fade_ms = 1000})) {
                    on_other_song = other;
                    tempo_index = 0;
                    rate_index = 0;
                    short_loop = false;
                    std::cout << "Crossfade at the next bar.\n";
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::b) {
                auto* mixer = audio.mixer();
                if (mixer && mixer->music_transition_pending() &&
                    mixer->cancel_music_transition()) {
                    on_other_song = !on_other_song;
                    std::cout << "Switch cancelled.\n";
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::h) {
                if (auto* mixer = audio.mixer(); mixer && mixer->fade_out_music(2000)) {
                    std::cout << "Music fading out.\n";
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::g) {
                const auto next = (effect_index + 1) % bus_presets.size();
                if (auto* mixer = audio.mixer(); mixer &&
                    mixer->set_bus_effects(engine::AudioBus::music, bus_presets[next].second)) {
                    effect_index = next;
                    std::cout << "Music effect: " << bus_presets[next].first << '\n';
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::v) {
                auto* mixer = audio.mixer();
                const auto next = (rate_index + 1) % rates.size();
                if (mixer && mixer->music_state() != engine::MusicState::stopped &&
                    mixer->set_music_rate(rates[next])) {
                    rate_index = next;
                    std::cout << "Rate: " << rates[next] << '\n';
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::c) {
                auto* mixer = audio.mixer();
                if (mixer && mixer->music_state() != engine::MusicState::stopped &&
                    mixer->set_music_loop(768, short_loop ? 2304 : 1152)) {
                    short_loop = !short_loop;
                    std::cout << (short_loop ? "Loop: one bar.\n" : "Loop: four bars.\n");
                }
            } else if (event.type == WindowEventType::key_pressed &&
                       event.key == engine::Key::m) {
                toggle_menu = true;
            } else if (event.type == WindowEventType::gamepad_button_pressed &&
                       event.button == engine::GamepadButton::start &&
                       input.player_of(event.device) == player_one) {
                toggle_menu = true;
            } else if (event.type == WindowEventType::key_pressed) {
                input.control_down(engine::keyboard_device, engine::Control::of(event.key));
            } else if (event.type == WindowEventType::key_released) {
                input.control_up(engine::keyboard_device, engine::Control::of(event.key));
            } else if (event.type == WindowEventType::focus_lost) {
                input.release_all();
            } else if (event.type == WindowEventType::gamepad_connected) {
                input.connect(event.device);
                if (const auto assigned = input.assign(event.device, player_one); !assigned) {
                    std::cerr << assigned.error().message << '\n';
                }
                std::cout << "Gamepad connected.\n";
            } else if (event.type == WindowEventType::gamepad_disconnected) {
                input.disconnect(event.device);
                std::cout << "Gamepad disconnected.\n";
            } else if (event.type == WindowEventType::gamepad_button_pressed) {
                input.control_down(event.device, engine::Control::of(event.button));
            } else if (event.type == WindowEventType::gamepad_button_released) {
                input.control_up(event.device, engine::Control::of(event.button));
            } else if (event.type == WindowEventType::gamepad_axis_moved) {
                input.axis_moved(event.device, event.axis, event.axis_value);
            }
        }
        if (!window.is_open()) {
            break;
        }

        if (toggle_menu && !menu_locked) {
            if (ui.is_open()) {
                ui.close();
            } else if (const auto opened = ui.open(in_game ? "pause" : "menu"); !opened) {
                std::cerr << opened.error().message << '\n';
            }
            menus.refresh();
        }
        // Switching context releases held controls, so none acts twice.
        const auto sync_context = [&] {
            static_cast<void>(input.set_context(player_one,
                ui.is_open() ? engine::InputContext::menu : engine::InputContext::gameplay));
        };
        sync_context();

        const auto now = std::chrono::steady_clock::now();
        const int steps = clock.advance(now - previous);
        previous = now;
        const auto& actions = *input.actions(player_one);
        for (int step = 0; step < steps; ++step) {
            // The open menu takes the input and pauses movement.
            if (ui.is_open()) {
                const auto event = ui.handle(actions);
                if (const auto sound = ui.take_sound(); !sound.empty()) {
                    std::cout << "Sound: " << sound << '\n';
                }
                if (event && event->element == "scale") {
                    menu_scale = menu_scale == 1 ? 2 : 1;
                } else if (event && event->element == "title") {
                    ui.close();
                    menu_locked = static_cast<bool>(ui.open("title"));
                } else if (event && event->element == "end_game") {
                    menu_locked = static_cast<bool>(ui.change("game_over"));
                } else if (event) {
                    inventory_ui.handle(*event);
                    if (const auto request = menus.handle(*event)) {
                        using Type = engine::MenuRequest::Type;
                        switch (request->type) {
                        case Type::new_game:
                        case Type::continue_game:
                        case Type::load_game:
                            in_game = true;
                            menu_locked = false;
                            std::cout << (request->type == Type::new_game ? "New game.\n"
                                          : request->type == Type::continue_game ? "Continue.\n"
                                                                                 : "Load game.\n");
                            break;
                        case Type::save_game:
                            save_slots[request->slot] = "Save " + std::to_string(++saves);
                            menus.set_slots(save_slots);
                            break;
                        case Type::quit_to_title:
                            in_game = false;
                            menu_locked = true;
                            break;
                        case Type::quit:
                            window.request_close();
                            break;
                        case Type::setting_changed:
                            std::cout << "Setting " << request->setting << ": "
                                      << request->value << '\n';
                            break;
                        case Type::resume:
                            break;
                        }
                    }
                }
                menus.refresh();
                if (const auto shown = inventory_ui.refresh(); !shown) {
                    std::cerr << shown.error().message << '\n';
                    runtime_failed = true;
                    window.request_close();
                }
                // The inventory screens only fit the logical canvas at size 1.
                static_cast<void>(ui.set_scale(ui.screen() == "menu" ? menu_scale : 1));
                ui.update(clock.step());
                sync_context();
            } else {
                if (actions.pressed(Action::cancel)) {
                    window.request_close();
                }
                const int dx = static_cast<int>(actions.held(Action::move_right)) -
                               static_cast<int>(actions.held(Action::move_left));
                const int dy = static_cast<int>(actions.held(Action::move_down)) -
                               static_cast<int>(actions.held(Action::move_up));
                components.find<engine::MovementComponent>(hero)->command = {
                    {static_cast<float>(dx), static_cast<float>(dy)}};
                movement.step(clock.step());
            }
            // The demo frames raise no events.
            static_cast<void>(blink.update(clock.step()));
            input.end_step();
        }

        const auto begin = renderer.begin_frame({18, 24, 38, 255});
        if (!begin) {
            std::cerr << "Could not begin frame: " << begin.error().message << '\n';
            runtime_failed = true;
            break;
        }

        const auto background = renderer.draw_rectangle(
            {12, 12, 296, 156}, {32, 46, 68, 255}, 0);
        const auto ground = renderer.draw_rectangle(
            {12, 132, 296, 36}, {42, 92, 74, 255}, 1);
        const auto panel = renderer.draw_rectangle(
            {24, 24, 92, 48}, {80, 54, 112, 220}, 2);
        const auto foreground = renderer.draw_rectangle(
            {176, 92, 112, 24}, {210, 104, 64, 192}, 4);

        const auto obstacle = renderer.draw_rectangle(block, {190, 190, 200, 255}, 4);

        bool sprites_drawn = true;
        const auto draw = [&](const core::SpriteDefinition& definition,
                              core::Vec2i position, int layer) {
            // Both textures are loaded, so the asset ID only picks between them.
            const auto& texture =
                definition.texture_id().value() == image_id ? image : sheet;
            const auto command = retroforge::engine::make_sprite_command(
                definition, texture.value(), position, layer);
            sprites_drawn = command && renderer.draw_sprite(command.value()) && sprites_drawn;
        };
        for (const auto& placed : scenery) {
            draw(placed.definition, placed.position, 3);
        }
        const bool first = blink.sprite_id() == blink_arrow.id();
        draw(first ? blink_arrow : blink_flag, {144, 132}, 3);
        const auto position = components.find<engine::TransformComponent>(hero)->position;
        draw(player,
             {static_cast<std::int32_t>(std::lround(position.x)),
              static_cast<std::int32_t>(std::lround(position.y))},
             5);

        const auto ui_quads = ui.quads(
            {renderer_config.logical_width, renderer_config.logical_height}, ui_images);
        const bool ui_drawn = ui_quads && engine::draw_ui(renderer, ui_quads.value(), 10);

        if (!background || !ground || !panel || !sprites_drawn || !foreground || !obstacle || !ui_drawn) {
            std::cerr << "Could not queue demonstration drawing commands.\n";
            runtime_failed = true;
            break;
        }

        const auto presented = renderer.present();
        if (!presented) {
            std::cerr << "Rendering failed: " << presented.error().message << '\n';
            runtime_failed = true;
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }

    audio.shutdown();
    resources.shutdown();
    renderer.shutdown();
    window.shutdown();
    return runtime_failed ? 1 : 0;
}
