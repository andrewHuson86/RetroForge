#include <algorithm>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h> // Default dock layout and the toolbar's side bar.
#include <imgui_stdlib.h>

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/editor/session.hpp>
#include <retroforge/editor/settings.hpp>
#include <retroforge/engine/animation.hpp>

#include "widgets.hpp"

using namespace retroforge;
using editor::AssetField;

namespace {

// The folder dialog may answer on another thread.
struct DialogAnswer {
    std::mutex mutex;
    std::optional<std::string> folder;
    std::optional<std::string> image;
    std::string error;
} dialog_answer;

void SDLCALL on_folder(void*, const char* const* files, int) {
    const std::lock_guard lock(dialog_answer.mutex);
    if (!files) dialog_answer.error = SDL_GetError();
    else if (files[0]) dialog_answer.folder = files[0];
}

void SDLCALL on_image(void*, const char* const* files, int) {
    const std::lock_guard lock(dialog_answer.mutex);
    if (!files) dialog_answer.error = SDL_GetError();
    else if (files[0]) dialog_answer.image = files[0];
}

class Editor {
public:
    Editor(SDL_Window* window, SDL_Renderer* renderer, std::string preferences)
        : window_(window), renderer_(renderer), preferences_(std::move(preferences)) {
        if (preferences_.empty()) return;
        auto loaded = editor::load_settings(settings_path());
        if (loaded) settings = std::move(loaded).value();
        else session_.log().write(core::LogLevel::warning, loaded.error().message);
    }

    ~Editor() { SDL_DestroyTexture(image_.texture); }
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    editor::EditorSettings settings;
    bool running{true};

    void open(const std::string& folder) {
        pending_open_ = folder;
        pending_ = Pending::open;
    }
    void request_quit() { pending_ = Pending::quit; }

    void save_settings() {
        if (preferences_.empty()) return;
        const auto saved = editor::save_settings(settings_path(), settings);
        if (!saved) std::fprintf(stderr, "%s\n", saved.error().message.c_str());
    }

    void frame() {
        take_dialog_answer();
        shortcuts();
        menu();
        toolbar();
        dock_space();
        if (settings.show_browser) browser();
        if (settings.show_inspector) inspector();
        if (settings.show_preview) preview();
        if (settings.show_log) log_panel();
        if (settings.show_errors) errors_panel();
        resolve_pending();
        import_popup();
        remove_popup();
    }

private:
    enum class Pending { none, open, close, quit };

    std::filesystem::path settings_path() const {
        return editor::from_utf8(preferences_ + "settings.json");
    }

    void take_dialog_answer() {
        const std::lock_guard lock(dialog_answer.mutex);
        if (dialog_answer.folder) open(*dialog_answer.folder);
        if (dialog_answer.image) {
            import_source_ = *dialog_answer.image;
            const auto stem = editor::utf8(editor::from_utf8(import_source_).stem());
            import_path_ = "textures/" + stem + ".png";
            open_import_ = true;
        }
        if (!dialog_answer.error.empty())
            session_.log().write(core::LogLevel::error, "File dialog: " + dialog_answer.error);
        dialog_answer.image.reset();
        dialog_answer.folder.reset();
        dialog_answer.error.clear();
    }

    void browse() { SDL_ShowOpenFolderDialog(on_folder, nullptr, window_, nullptr, false); }

    void browse_image() {
        static constexpr SDL_DialogFileFilter filter{"PNG images", "png"};
        SDL_ShowOpenFileDialog(on_image, nullptr, window_, &filter, 1, nullptr, false);
    }

    // Import and removal write at once, so unsaved changes must be saved first.
    bool can_change_files() const { return session_.project() && !unsaved(); }

    void import_popup() {
        if (open_import_ && session_.project()) ImGui::OpenPopup("Import PNG");
        open_import_ = false;
        if (!ImGui::BeginPopupModal("Import PNG", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
        ImGui::TextUnformatted(import_source_.c_str());
        ImGui::InputText("Path in project", &import_path_);
        if (unsaved()) ImGui::TextUnformatted("Save the changes before importing.");
        ImGui::BeginDisabled(!can_change_files() || import_path_.empty());
        // A failed import keeps the popup open, so the path can be corrected.
        if (ImGui::Button("Import")) {
            const auto imported =
                session_.import_media(editor::from_utf8(import_source_), import_path_);
            if (imported) {
                import_error_.clear();
                refresh_issues();
                ImGui::CloseCurrentPopup();
            } else {
                import_error_ = imported.error().message;
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            import_error_.clear();
            ImGui::CloseCurrentPopup();
        }
        if (!import_error_.empty()) ImGui::TextUnformatted(import_error_.c_str());
        ImGui::EndPopup();
    }

    void remove_popup() {
        if (open_remove_) ImGui::OpenPopup("Remove asset");
        open_remove_ = false;
        if (!ImGui::BeginPopupModal("Remove asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
        const auto* entry = session_.project() ? session_.project()->find(remove_id_) : nullptr;
        if (!entry) {
            ImGui::CloseCurrentPopup();
        } else {
            ImGui::Text("Delete %s?", entry->relative_path.c_str());
            ImGui::TextUnformatted("This cannot be undone and clears the undo history.");
            ImGui::TextUnformatted("Image files are kept.");
            if (ImGui::Button("Delete")) {
                if (session_.remove_asset(remove_id_)) refresh_issues(); // The log says why not.
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    void refresh_issues() {
        const auto* project = session_.project();
        issues_ = project ? project->issues() : core::ValidationResult{};
        // Cached, because finding duplicates parses every document.
        duplicates_ = project ? editor::duplicate_groups(*project)
                              : std::vector<editor::DuplicateGroup>{};
        // Do not keep filtering by a kind that no asset has any more.
        const auto kinds = project ? editor::asset_kinds(*project) : std::vector<core::AssetKind>{};
        if (kind_ && std::find(kinds.begin(), kinds.end(), *kind_) == kinds.end()) kind_.reset();
    }

    // Writes typed but uncommitted inspector text to the selected asset.
    void commit() {
        const auto* entry = session_.selected();
        if (entry && entry->definition->id() == edit_id_) {
            if (name_edited_) (void)session_.set_field(AssetField::display_name, name_);
            if (description_edited_) (void)session_.set_field(AssetField::description, description_);
            if (name_edited_ || description_edited_) refresh_issues();
        }
        name_edited_ = description_edited_ = false;
    }

    void undo() { commit(); (void)session_.undo(); refresh_issues(); }
    void redo() { commit(); (void)session_.redo(); refresh_issues(); }
    void save() { commit(); (void)session_.save_all(); }
    bool unsaved() const { return session_.dirty() || name_edited_ || description_edited_; }

    void shortcuts() {
        constexpr auto global = ImGuiInputFlags_RouteGlobal;
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, global)) browse();
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, global)) save();
        if (ImGui::GetIO().WantTextInput) return; // Text fields have their own undo.
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, global)) undo();
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, global)) redo();
    }

    void menu() {
        if (!ImGui::BeginMainMenuBar()) return;
        const bool open_project = session_.project() != nullptr;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Open project...", "Ctrl+O")) browse();
            if (ImGui::BeginMenu("Open recent", !settings.recent_projects.empty())) {
                for (const auto& path : settings.recent_projects)
                    if (ImGui::MenuItem(path.c_str())) open(path);
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem("Import PNG...", nullptr, false, can_change_files())) browse_image();
            if (ImGui::MenuItem("Save all", "Ctrl+S", false, open_project)) save();
            if (ImGui::MenuItem("Close project", nullptr, false, open_project)) pending_ = Pending::close;
            ImGui::Separator();
            if (ImGui::MenuItem("Exit")) request_quit();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            const auto& history = session_.history();
            const auto undo_text = "Undo " + history.undo_label();
            const auto redo_text = "Redo " + history.redo_label();
            if (ImGui::MenuItem(undo_text.c_str(), "Ctrl+Z", false, history.can_undo())) undo();
            if (ImGui::MenuItem(redo_text.c_str(), "Ctrl+Y", false, history.can_redo())) redo();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Assets", nullptr, &settings.show_browser);
            ImGui::MenuItem("Inspector", nullptr, &settings.show_inspector);
            ImGui::MenuItem("Preview", nullptr, &settings.show_preview);
            ImGui::MenuItem("Log", nullptr, &settings.show_log);
            ImGui::MenuItem("Errors", nullptr, &settings.show_errors);
            ImGui::Separator();
            for (const float scale : {1.0f, 1.25f, 1.5f, 2.0f}) {
                const auto label = "UI scale " + std::to_string(static_cast<int>(scale * 100)) + "%";
                if (ImGui::MenuItem(label.c_str(), nullptr, settings.ui_scale == scale))
                    settings.ui_scale = scale;
            }
            if (ImGui::MenuItem("Reset layout")) {
                reset_layout_ = true;
                settings.show_browser = settings.show_inspector = settings.show_preview =
                    settings.show_log = settings.show_errors = true;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    void toolbar() {
        const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y * 2;
        if (ImGui::BeginViewportSideBar("##toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, height,
                                        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
            if (ImGui::Button("Open")) browse();
            ImGui::SameLine();
            ImGui::BeginDisabled(!unsaved());
            if (ImGui::Button("Save all")) save();
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!session_.history().can_undo());
            if (ImGui::Button("Undo")) undo();
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!session_.history().can_redo());
            if (ImGui::Button("Redo")) redo();
            ImGui::EndDisabled();
            ImGui::SameLine();
            const auto* project = session_.project();
            ImGui::TextUnformatted(!project ? "No project open" : project->name().c_str());
            if (project && unsaved()) {
                ImGui::SameLine();
                ImGui::TextUnformatted("(unsaved changes)");
            }
        }
        ImGui::End();
    }

    void dock_space() {
        const ImGuiID id = ImGui::GetID("dock");
        if (reset_layout_ || !ImGui::DockBuilderGetNode(id)) {
            reset_layout_ = false;
            ImGui::DockBuilderRemoveNode(id);
            ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(id, ImGui::GetMainViewport()->WorkSize);
            ImGuiID centre = id;
            const ImGuiID bottom = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, 0.25f, nullptr, &centre);
            const ImGuiID left = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Left, 0.25f, nullptr, &centre);
            const ImGuiID right = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Right, 0.4f, nullptr, &centre);
            ImGui::DockBuilderDockWindow("Assets", left);
            ImGui::DockBuilderDockWindow("Inspector", right);
            ImGui::DockBuilderDockWindow("Preview", centre);
            ImGui::DockBuilderDockWindow("Log", bottom);
            ImGui::DockBuilderDockWindow("Errors", bottom);
            ImGui::DockBuilderFinish(id);
        }
        ImGui::DockSpaceOverViewport(id, ImGui::GetMainViewport());
    }

    void browser() {
        if (ImGui::Begin("Assets", &settings.show_browser)) {
            const auto* project = session_.project();
            if (!project) {
                ImGui::TextWrapped("Open a folder that holds retroforge.project.json.");
                if (ImGui::Button("Browse...")) browse();
                ImGui::InputText("Path", &path_);
                const bool valid = editor::is_project_folder(path_);
                ImGui::BeginDisabled(!valid);
                if (ImGui::Button("Open path")) open(path_);
                ImGui::EndDisabled();
                if (!valid && !path_.empty()) ImGui::TextWrapped("No project file in that folder.");
            } else {
                ImGui::InputTextWithHint("##filter", "Filter by name, kind or path", &filter_);
                kind_filter(*project);
                ImGui::Checkbox("Duplicates only", &duplicates_only_);
                const auto* selected = session_.selected();
                const auto current =
                    selected ? std::optional(selected->definition->id()) : std::nullopt;
                const auto clicked = duplicates_only_
                    ? duplicate_list(*project, current)
                    : widgets::asset_list(editor::asset_choices(*project, kind_, filter_), current);
                if (clicked) {
                    commit();
                    session_.select(clicked);
                }
            }
        }
        ImGui::End();
    }

    void kind_filter(const editor::Project& project) {
        const auto label = [](core::AssetKind kind) { return std::string(editor::kind_label(kind)); };
        const auto preview = kind_ ? label(*kind_) : std::string("All kinds");
        if (!ImGui::BeginCombo("Kind", preview.c_str())) return;
        if (ImGui::Selectable("All kinds", !kind_)) kind_.reset();
        for (const auto kind : editor::asset_kinds(project))
            if (ImGui::Selectable(label(kind).c_str(), kind_ == kind)) kind_ = kind;
        ImGui::EndCombo();
    }

    // Returns the asset clicked this frame.
    std::optional<core::AssetId> duplicate_list(
        const editor::Project& project, std::optional<core::AssetId> selected) {
        std::optional<core::AssetId> clicked;
        bool any = false;
        int index = 0;
        for (const auto& group : duplicates_) {
            const auto members = editor::duplicate_choices(project, group, kind_, filter_);
            if (members.empty()) continue;
            any = true;
            ImGui::PushID(index++); // An asset can be in two groups.
            ImGui::SeparatorText(group.same_content ? "Same content" : "Same name and kind");
            if (const auto id = widgets::asset_list(members, selected)) clicked = id;
            ImGui::PopID();
        }
        if (!any)
            ImGui::TextWrapped(duplicates_.empty() ? "No duplicates found."
                                                   : "No duplicates match the filters.");
        return clicked;
    }

    void inspector() {
        if (ImGui::Begin("Inspector", &settings.show_inspector)) {
            if (const auto* entry = session_.selected()) {
                const auto& metadata = entry->definition->metadata();
                if (edit_id_ != metadata.id) {
                    edit_id_ = metadata.id;
                    editing_ = name_edited_ = description_edited_ = false;
                }
                if (!editing_ && !name_edited_ && !description_edited_) {
                    name_ = metadata.display_name;
                    description_ = metadata.description;
                }
                ImGui::PushID(metadata.id.to_string().c_str());
                ImGui::TextWrapped("%s", entry->relative_path.c_str());
                widgets::id_display(metadata.id);
                ImGui::Text("Kind %s", std::string(editor::kind_label(metadata.kind)).c_str());
                bool done = false;
                name_edited_ |= ImGui::InputText("Name", &name_);
                editing_ = ImGui::IsItemActive();
                done |= ImGui::IsItemDeactivatedAfterEdit();
                description_edited_ |= ImGui::InputTextMultiline("Description", &description_);
                editing_ |= ImGui::IsItemActive();
                done |= ImGui::IsItemDeactivatedAfterEdit();
                ImGui::SeparatorText("Dependencies");
                auto go_to = widgets::reference_list(
                    editor::reference_list(*session_.project(), *entry));
                ImGui::SeparatorText("Used by");
                const auto dependents = editor::dependent_list(*session_.project(), *entry);
                if (dependents.empty()) ImGui::TextWrapped("No asset declares a dependency on this one.");
                ImGui::PushID("dependents"); // Both lists number their rows from 0.
                if (const auto clicked = widgets::reference_list(dependents)) go_to = clicked;
                ImGui::PopID();
                ImGui::Separator();
                ImGui::BeginDisabled(!can_change_files());
                if (ImGui::Button("Remove asset...")) {
                    remove_id_ = metadata.id;
                    open_remove_ = true;
                }
                ImGui::EndDisabled();
                ImGui::PopID();
                if (done || go_to) commit(); // Last: this replaces the definition used above.
                if (go_to) session_.select(go_to);
            } else {
                ImGui::TextUnformatted("No asset selected.");
            }
        }
        ImGui::End();
    }

    void preview() {
        if (ImGui::Begin("Preview", &settings.show_preview, ImGuiWindowFlags_HorizontalScrollbar)) {
            const auto* entry = session_.selected();
            if (!entry) {
                ImGui::TextWrapped("No asset selected.");
            } else if (entry->definition->kind() == core::AssetKind::texture) {
                texture_preview(entry->definition->id());
            } else if (entry->definition->kind() == core::AssetKind::sprite) {
                sprite_preview(entry->definition->id());
            } else if (auto animation = std::dynamic_pointer_cast<const core::AnimationDefinition>(
                           entry->definition)) {
                animation_preview(std::move(animation));
            } else {
                ImGui::TextWrapped("No preview for this kind yet.");
            }
        }
        ImGui::End();
    }

    void sprite_preview(core::AssetId id) {
        const auto sprite = editor::sprite_layout(*session_.project(), id);
        if (!sprite) {
            ImGui::TextWrapped("The sprite is missing or is not a sprite.");
            return;
        }
        const auto& image = load_image(id);
        if (!image.texture) ImGui::TextWrapped("Layout only. %s", image_error_.c_str());
        ImGui::SliderFloat("Zoom", &zoom_, 1.0f, 16.0f, "%.0fx");
        widgets::image_preview(*sprite, image, zoom_);
    }

    void texture_preview(core::AssetId id) {
        const auto& image = load_image(id);
        if (!image.texture) {
            ImGui::TextWrapped("%s", image_error_.c_str());
            return;
        }
        ImGui::Text("%dx%d pixels", image.width, image.height);
        ImGui::SliderFloat("Zoom", &zoom_, 1.0f, 16.0f, "%.0fx");
        const ImVec2 size(image.width * zoom_, image.height * zoom_);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        widgets::pixel_image(image.texture, at, ImVec2(at.x + size.x, at.y + size.y), {0, 0}, {1, 1});
        ImGui::Dummy(size);
    }

    // Keeps the last image, and reads it again when the file changes. Call once
    // a frame at most: replacing a texture that was already drawn is not safe.
    const widgets::PreviewImage& load_image(core::AssetId id) {
        const auto path = editor::preview_image_path(*session_.project(), id);
        std::error_code error;
        const auto time = path ? std::filesystem::last_write_time(path.value(), error)
                               : std::filesystem::file_time_type{};
        const auto file = path ? path.value() : std::filesystem::path{};
        if (path && file == image_file_ && time == image_time_) return image_;
        SDL_DestroyTexture(image_.texture);
        image_ = {};
        image_file_ = file;
        image_time_ = time;
        if (!path) {
            image_error_ = path.error().message;
            return image_;
        }
        SDL_Surface* surface = SDL_LoadPNG(editor::utf8(file).c_str());
        if (surface) image_.texture = SDL_CreateTextureFromSurface(renderer_, surface);
        if (image_.texture) {
            image_.width = surface->w;
            image_.height = surface->h;
        } else {
            image_error_ = std::string("The image cannot be shown: ") + SDL_GetError();
        }
        SDL_DestroySurface(surface);
        return image_;
    }

    // Plays with the runtime's controller, so timing matches the game.
    void animation_preview(std::shared_ptr<const core::AnimationDefinition> animation) {
        const auto changed = player_.change(std::move(animation));
        if (!changed) {
            ImGui::TextWrapped("%s", changed.error().message.c_str());
            return;
        }
        (void)player_.update(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::duration<float>(ImGui::GetIO().DeltaTime)));
        if (ImGui::Button("Restart")) (void)player_.restart();
        if (const auto id = player_.sprite_id()) {
            ImGui::Text("Frame %d", static_cast<int>(*player_.frame_index()) + 1);
            sprite_preview(*id);
        }
    }

    void log_panel() {
        if (ImGui::Begin("Log", &settings.show_log)) {
            if (ImGui::Button("Clear")) session_.log().clear();
            for (const auto& entry : session_.log().entries()) {
                const bool bad = entry.level >= core::LogLevel::warning;
                if (bad) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 120, 100, 255));
                ImGui::TextWrapped("%s", entry.message.c_str());
                if (bad) ImGui::PopStyleColor();
            }
        }
        ImGui::End();
    }

    void errors_panel() {
        if (ImGui::Begin("Errors", &settings.show_errors)) {
            if (issues_.empty()) ImGui::TextUnformatted("No problems.");
            for (const auto& issue : issues_.messages()) {
                const auto text = editor::issue_text(session_.project(), issue);
                if (ImGui::Selectable(text.c_str()) && issue.asset_id) {
                    commit();
                    session_.select(issue.asset_id);
                }
            }
        }
        ImGui::End();
    }

    // Opening, closing and quitting ask first when changes would be lost.
    void resolve_pending() {
        if (pending_ == Pending::none) return;
        if (unsaved()) {
            if (!ImGui::IsPopupOpen("Unsaved changes")) ImGui::OpenPopup("Unsaved changes");
            if (!ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
            ImGui::TextUnformatted("Save the changes first?");
            bool proceed = false;
            if (ImGui::Button("Save all")) {
                save();
                proceed = !session_.dirty();
                if (!proceed) pending_ = Pending::none; // The log says why.
            }
            ImGui::SameLine();
            const bool discard = ImGui::Button("Discard");
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) pending_ = Pending::none;
            if (proceed || discard || pending_ == Pending::none) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            if (!(proceed || discard)) return;
        }
        const auto action = pending_;
        pending_ = Pending::none;
        name_edited_ = description_edited_ = false;
        if (action == Pending::quit) {
            running = false;
            return;
        }
        if (action == Pending::close) {
            session_.close();
        } else if (session_.open(editor::from_utf8(pending_open_))) {
            settings.add_recent(pending_open_);
        }
        edit_id_ = {};
        refresh_issues();
    }

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    std::string preferences_;
    editor::Session session_;
    core::ValidationResult issues_;
    std::vector<editor::DuplicateGroup> duplicates_;
    std::optional<core::AssetKind> kind_;
    bool duplicates_only_{};
    Pending pending_{Pending::none};
    std::string pending_open_, path_, filter_, name_, description_;
    core::AssetId edit_id_{}, remove_id_{};
    std::string import_source_, import_path_, import_error_;
    bool open_import_{}, open_remove_{};
    bool editing_{}, name_edited_{}, description_edited_{}, reset_layout_{};
    float zoom_{8.0f};
    widgets::PreviewImage image_;
    std::filesystem::path image_file_;
    std::filesystem::file_time_type image_time_{};
    std::string image_error_;
    engine::AnimationController player_;
};

void apply_scale(float scale) {
    ImGuiStyle style;
    ImGui::StyleColorsDark(&style);
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
    ImGui::GetStyle() = style;
}

int fail(const char* what) {
    std::fprintf(stderr, "%s: %s\n", what, SDL_GetError());
    SDL_Quit();
    return 1;
}

} // namespace

int main(int argc, char** argv) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("SDL_Init");
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("RetroForge Editor", 1280, 720,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer))
        return fail("Window creation");
    SDL_SetRenderVSync(renderer, 1);

    std::string preferences;
    if (char* path = SDL_GetPrefPath("RetroForge", "Editor")) {
        preferences = path;
        SDL_free(path);
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
    const std::string layout = preferences + "layout.ini";
    io.IniFilename = preferences.empty() ? nullptr : layout.c_str();
    if (!ImGui_ImplSDL3_InitForSDLRenderer(window, renderer) || !ImGui_ImplSDLRenderer3_Init(renderer))
        return fail("Dear ImGui backend");

    {
        Editor app(window, renderer, preferences);
        if (argc > 1) app.open(argv[1]);
        float applied_scale = 0;
        while (app.running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT) app.request_quit();
            }
            if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
                SDL_WaitEventTimeout(nullptr, 100);
                // A quit request still has to be answered in a frame.
            }
            const float density = std::max(SDL_GetWindowPixelDensity(window), 1.0f);
            const float display = std::max(SDL_GetWindowDisplayScale(window) / density, 1.0f);
            if (const float scale = display * app.settings.ui_scale; scale != applied_scale)
                apply_scale(applied_scale = scale);

            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();
            app.frame();
            ImGui::Render();
            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 24, 24, 28, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
            SDL_RenderPresent(renderer);
        }
        app.save_settings();
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
