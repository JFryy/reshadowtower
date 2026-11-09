#include "model.hpp"
#include <stdexcept>
#include <chrono>
#include <fstream>
#include <limits>
#include <sstream>

static void require(bool condition) {
    if (!condition) throw std::runtime_error("Launcher model check failed");
}

int main() {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("launcher-model-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root / "build-release");
    try {
        { std::ofstream(root / "game.toml") << "[video]\naspect_ratio = '4:3'\nsupersampling = 3\n";
          std::ofstream(root / "build-release/settings.toml") << "[video]\naspect_ratio = 'invalid'\nsupersampling = 9\nunknown = 99\n[audio]\nvolume = 35\nother = 'kept'\n"; }
        auto s = launcher::load(root);
        require(!s.widescreen && s.wideRatio == 0 && s.scale == 3 && s.volume == 35);
        require(s.vsync && s.lowLatency && s.mouseSensitivity == 1.0 && s.stickSensitivity == 1.0 && s.stickDeadzone == 0.15);
        require(s.depthBuffer && s.ambientOcclusion && s.pixelLighting && s.smoothFog);
        require(s.frameUnlock && s.targetFps == 144 && s.smoothCamera && s.smoothObjects);
        require(s.fov == 56 && s.drawDistance == 100);
        require(launcher::gameEnvironment(s)[9].second == "1" && launcher::gameEnvironment(s)[12].second == "1");
        require(!s.outputFiltering && s.fmvFilter == 0 && s.scale == 3 && !s.widescreen);
        require(launcher::postFxPreset(s.postFx) == launcher::PostFxPreset::subtle);
        require(launcher::gameEnvironment(s)[4].second.rfind("1,", 0) == 0);
        launcher::applyPostFxPreset(s.postFx, launcher::PostFxPreset::subtle);
        require(launcher::postFxPreset(s.postFx) == launcher::PostFxPreset::subtle);
        require(s.postFx.enabled && s.postFx.contrast == 1.05f && s.postFx.saturation == .9f &&
                s.postFx.grain == .008f && s.postFx.dither == .1f && s.postFx.bloom == .08f &&
                s.postFx.exposure == 0 && s.postFx.scanlines == .08f && s.postFx.mask == 0 && s.postFx.curvature == 0);
        launcher::applyPostFxPreset(s.postFx, launcher::PostFxPreset::crt);
        require(launcher::postFxPreset(s.postFx) == launcher::PostFxPreset::crt);
        require(s.postFx.enabled && s.postFx.contrast == 1.05f && s.postFx.saturation == 1 &&
                s.postFx.grain == .02f && s.postFx.dither == .25f && s.postFx.bloom == .08f &&
                s.postFx.scanlines == .3f && s.postFx.mask == .15f && s.postFx.curvature == .04f);
        launcher::applyPostFxPreset(s.postFx, launcher::PostFxPreset::original);
        require(launcher::postFxPreset(s.postFx) == launcher::PostFxPreset::original);
        s.vsync = false; s.lowLatency = false; s.mouseSensitivity = 0.05; s.stickSensitivity = 2.5; s.stickDeadzone = 0.3;
        s.depthBuffer = false; s.ambientOcclusion = false; s.pixelLighting = false; s.smoothFog = false;
        s.frameUnlock = false; s.targetFps = 90; s.smoothCamera = false; s.smoothObjects = false;
        s.fov = 90; s.drawDistance = 250;
        launcher::applyGraphicsPreset(s, launcher::GraphicsPreset::balanced);
        require(launcher::graphicsPreset(s) == launcher::GraphicsPreset::balanced);
        require(s.scale == 2 && s.filter && s.geometry && !s.perspective);
        launcher::applyGraphicsPreset(s, launcher::GraphicsPreset::performance);
        require(launcher::graphicsPreset(s) == launcher::GraphicsPreset::performance);
        launcher::applyGraphicsPreset(s, launcher::GraphicsPreset::quality);
        require(launcher::graphicsPreset(s) == launcher::GraphicsPreset::quality);
        s.scale = 3;
        require(launcher::graphicsPreset(s) == launcher::GraphicsPreset::custom);
        s.widescreen = true; s.wideRatio = 0; s.scale = 4; s.volume = 75;
        const auto environment = launcher::gameEnvironment(s);
        require(environment[0].first == "SHADOWTOWER_VOLUME" && environment[0].second == "75");
        require(environment[1].first == "PSX_VSYNC" && environment[1].second == "0");
        require(environment[2].first == "PSX_LOW_LATENCY_INPUT" && environment[2].second == "0");
        require(environment[3].first == "SHADOWTOWER_MOUSE_SENSITIVITY" && environment[3].second == "0.050000");
        require(environment[7].first == "SHADOWTOWER_STICK_SENSITIVITY" && environment[7].second == "2.500000");
        require(environment[8].first == "SHADOWTOWER_STICK_DEADZONE" && environment[8].second == "0.300000");
        require(environment[9].first == "SHADOWTOWER_DEPTH_BUFFER" && environment[9].second == "0");
        require(environment[10].first == "SHADOWTOWER_AMBIENT_OCCLUSION" && environment[10].second == "0");
        require(environment[11].first == "SHADOWTOWER_PIXEL_LIGHTING" && environment[11].second == "0");
        require(environment[12].first == "SHADOWTOWER_SMOOTH_FOG" && environment[12].second == "0");
        require(environment[13].first == "SHADOWTOWER_FRAME_UNLOCK" && environment[13].second == "0");
        require(environment[14].first == "SHADOWTOWER_TARGET_FPS" && environment[14].second == "90");
        require(environment[18].first == "SHADOWTOWER_FOV" && environment[18].second == "90");
        require(environment[19].first == "SHADOWTOWER_DRAW_DISTANCE" && environment[19].second == "250");
        require(environment[15].first == "SHADOWTOWER_SMOOTH_CAMERA" && environment[15].second == "0");
        require(environment[16].first == "SHADOWTOWER_SMOOTH_OBJECTS" && environment[16].second == "0");
        require(environment[17].first == "SHADOWTOWER_CHEATS_FILE" && environment[17].second.empty());
        require(launcher::gameEnvironment(s, "build-release/cheats_active.cht")[17].second ==
                "build-release/cheats_active.cht");
        {
            auto unlocked = s;
            unlocked.vsync = true;
            unlocked.frameUnlock = true;
            require(launcher::gameEnvironment(unlocked)[1].second == "0");
            unlocked.frameUnlock = false;
            require(launcher::gameEnvironment(unlocked)[1].second == "1");
        }
        launcher::save(root, s);
        const auto doc = launcher::parse(root / "build-release/settings.toml");
        require(toml::find<int>(doc, "video", "unknown") == 99);
        require(!launcher::load(root).vsync && !launcher::load(root).lowLatency &&
                launcher::load(root).mouseSensitivity == 0.05);
        require(toml::find<double>(doc, "launcher", "mouse_sensitivity") == 0.05);
        require(launcher::load(root).stickSensitivity == 2.5 && launcher::load(root).stickDeadzone == 0.3);
        {
            const auto reloaded = launcher::load(root);
            require(!reloaded.depthBuffer && !reloaded.ambientOcclusion && !reloaded.pixelLighting && !reloaded.smoothFog);
            require(!reloaded.frameUnlock && reloaded.targetFps == 90 && !reloaded.smoothCamera && !reloaded.smoothObjects);
            require(reloaded.fov == 90 && reloaded.drawDistance == 250);
        }
        require(toml::find<double>(doc, "launcher", "stick_deadzone") == 0.3);
        require(toml::find<std::string>(doc, "audio", "other") == "kept");
        require(launcher::load(root).widescreen && launcher::load(root).wideRatio == 0 && launcher::load(root).volume == 75);
        require(toml::find<std::string>(doc, "video", "aspect_ratio") == "16:9");
        s.fullscreen = true; s.filter = false; s.geometry = false; s.perspective = false;
        s.wideRatio = 1; s.volume = 0;
        launcher::save(root, s);
        const auto saved = launcher::load(root);
        require(saved.widescreen && saved.wideRatio == 1 && saved.fullscreen && saved.volume == 0);
        require(!saved.filter && !saved.geometry && !saved.perspective);
        s.widescreen = false;
        launcher::save(root, s);
        require(!launcher::load(root).widescreen && launcher::load(root).wideRatio == 1);
        require(toml::find<std::string>(launcher::parse(root / "build-release/settings.toml"), "video", "aspect_ratio") == "4:3");
        s = launcher::load(root);
        s.widescreen = true;
        launcher::save(root, s);
        require(toml::find<std::string>(launcher::parse(root / "build-release/settings.toml"), "video", "aspect_ratio") == "21:9");
        s.postFx = {true, -2, .5f, 2, .2f, 1, .75f, .3f, .15f, .2f};
        launcher::save(root, s);
        const auto fxEnv = launcher::gameEnvironment(s);
        require(fxEnv[4].first == "SHADOWTOWER_POSTFX");
        std::istringstream values(fxEnv[4].second);
        values.imbue(std::locale::classic());
        char comma;
        int enabled;
        float fields[9];
        values >> enabled;
        for (auto& value : fields) values >> comma >> value;
        require(enabled == 1 && !values.fail() && fields[0] == s.postFx.exposure &&
                fields[1] == s.postFx.contrast && fields[2] == s.postFx.saturation &&
                fields[3] == s.postFx.grain && fields[4] == s.postFx.dither &&
                fields[5] == s.postFx.bloom && fields[6] == s.postFx.scanlines &&
                fields[7] == s.postFx.mask && fields[8] == s.postFx.curvature);
        require(launcher::load(root).postFx.curvature == .2f);
        s.postFx.fxaa = true;
        s.postFx.sharpen = .5f;
        launcher::save(root, s);
        const auto advanced = launcher::load(root).postFx;
        require(advanced.fxaa && advanced.sharpen == .5f);
        require(launcher::postFxPreset(advanced) == launcher::PostFxPreset::custom);
        const auto advancedEnv = launcher::gameEnvironment(s);
        require(advancedEnv[5].first == "SHADOWTOWER_FXAA" && advancedEnv[5].second == "1");
        require(advancedEnv[6].first == "SHADOWTOWER_SHARPEN" && advancedEnv[6].second == "0.500000");
        for (float invalid : {-.01f, 1.01f, std::numeric_limits<float>::infinity(),
                              std::numeric_limits<float>::quiet_NaN()}) {
            s.postFx.sharpen = invalid;
            bool rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.postFx.sharpen = .5f;
        s.postFx.enabled = false;
        launcher::save(root, s);
        require(launcher::gameEnvironment(s)[4].second == "0" &&
                !launcher::load(root).postFx.enabled && launcher::load(root).postFx.curvature == .2f);
        require(launcher::gameEnvironment(s)[5].second == "0" &&
                launcher::gameEnvironment(s)[6].second == "0");
        require(launcher::load(root).postFx.fxaa && launcher::load(root).postFx.sharpen == .5f);
        const auto beforeInvalid = launcher::parse(root / "build-release/settings.toml");
        for (float invalid : {-.01f, .201f, std::numeric_limits<float>::infinity(),
                              std::numeric_limits<float>::quiet_NaN()}) {
            s.postFx.curvature = invalid;
            bool fxRejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { fxRejected = true; }
            require(fxRejected && !fs::exists(root / "build-release/settings.toml.tmp"));
            require(toml::format(launcher::parse(root / "build-release/settings.toml")) == toml::format(beforeInvalid));
        }
        s.postFx.curvature = .2f;
        std::ofstream(root / "build-release/settings.toml") <<
            "[post_processing]\nenabled = true\nexposure = 3.0\ncontrast = -1.0\nsharpen = 2.0\nunknown = 'kept'\n";
        auto fallback = launcher::load(root);
        const launcher::PostFx defaults = launcher::Settings{}.postFx;
        require(fallback.postFx.enabled && fallback.postFx.exposure == defaults.exposure &&
                fallback.postFx.contrast == defaults.contrast);
        require(!fallback.postFx.fxaa && fallback.postFx.sharpen == 0);
        launcher::save(root, fallback);
        require(toml::find<std::string>(launcher::parse(root / "build-release/settings.toml"),
                                        "post_processing", "unknown") == "kept");
        for (int scale = 5; scale <= launcher::maxRenderScale; ++scale) {
            s.scale = scale;
            launcher::save(root, s);
            require(launcher::load(root).scale == scale);
            require(launcher::graphicsPreset(s) == launcher::GraphicsPreset::custom);
        }
        for (int filter = 0; filter < static_cast<int>(launcher::fmvFilters.size()); ++filter) {
            s.fmvFilter = filter;
            s.outputFiltering = false;
            launcher::save(root, s);
            require(!launcher::load(root).outputFiltering && launcher::load(root).fmvFilter == filter);
            require(toml::find<std::string>(launcher::parse(root / "build-release/settings.toml"),
                                            "video", "fmv_filter") == launcher::fmvFilters[filter]);
            s.outputFiltering = true;
            launcher::save(root, s);
            require(launcher::load(root).outputFiltering && launcher::load(root).fmvFilter == filter);
        }
        std::ofstream(root / "build-release/settings.toml") <<
            "[video]\nantialiasing = false\nfmv_filter = 'invalid'\nsupersampling = 9\nunknown = 99\n";
        auto videoFallback = launcher::load(root);
        require(!videoFallback.outputFiltering && videoFallback.fmvFilter == 0 && videoFallback.scale == 3);
        videoFallback.fmvFilter = 2;
        launcher::overlay(videoFallback, launcher::parse(root / "build-release/settings.toml"));
        require(videoFallback.fmvFilter == 2);
        s.scale = 9;
        bool rejected = false;
        try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected);
        s.scale = 4;
        const auto beforeInvalidVideo = toml::format(launcher::parse(root / "build-release/settings.toml"));
        for (int invalid : {-1, static_cast<int>(launcher::fmvFilters.size())}) {
            s.fmvFilter = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected && !fs::exists(root / "build-release/settings.toml.tmp"));
            require(toml::format(launcher::parse(root / "build-release/settings.toml")) == beforeInvalidVideo);
        }
        s.fmvFilter = 0;
        for (double invalid : {0.049, 10.001, std::numeric_limits<double>::infinity(),
                               std::numeric_limits<double>::quiet_NaN()}) {
            s.mouseSensitivity = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.mouseSensitivity = 1.0;
        for (int invalid : {19, 361}) {
            s.targetFps = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.targetFps = 60;
        for (int invalid : {49, 111}) {
            s.fov = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.fov = 56;
        for (int invalid : {99, 401}) {
            s.drawDistance = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.drawDistance = 100;
        for (double invalid : {0.099, 5.001, std::numeric_limits<double>::quiet_NaN()}) {
            s.stickSensitivity = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.stickSensitivity = 1.0;
        for (double invalid : {-0.01, 0.901, std::numeric_limits<double>::infinity()}) {
            s.stickDeadzone = invalid;
            rejected = false;
            try { launcher::save(root, s); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected);
        }
        s.stickDeadzone = 0.15;
        std::ofstream(root / "build-release/settings.toml") <<
            "[launcher]\nvsync = false\nlow_latency = false\nmouse_sensitivity = 11.0\n"
            "stick_sensitivity = 6.0\nstick_deadzone = 0.95\nextra = 42\n";
        require(launcher::load(root).mouseSensitivity == 1.0);
        require(launcher::load(root).stickSensitivity == 1.0 && launcher::load(root).stickDeadzone == 0.15);
        require(!launcher::load(root).vsync && !launcher::load(root).lowLatency);
        s.mouseSensitivity = 10.0;
        launcher::save(root, s);
        require(toml::find<int>(launcher::parse(root / "build-release/settings.toml"), "launcher", "extra") == 42);
        require(!launcher::ready(root));
        std::ofstream(root / "build-release/settings.toml") << "[broken";
        bool malformedRejected = false;
        try { launcher::save(root, launcher::Settings{}); }
        catch (const std::exception&) { malformedRejected = true; }
        require(malformedRejected);
        std::ifstream broken(root / "build-release/settings.toml");
        std::string preserved;
        std::getline(broken, preserved);
        require(preserved == "[broken");
        broken.close();
        const auto notice = launcher::setAsideCorruptSettings(root);
        require(notice.find("settings.toml.corrupt-") != std::string::npos);
        require(!fs::exists(root / "build-release/settings.toml"));
        int asideCount = 0;
        for (const auto& entry : fs::directory_iterator(root / "build-release")) {
            if (entry.path().filename().u8string().rfind("settings.toml.corrupt-", 0) != 0) continue;
            std::ifstream aside(entry.path());
            std::string kept;
            std::getline(aside, kept);
            require(kept == "[broken");
            ++asideCount;
        }
        require(asideCount == 1);
        launcher::Settings outOfRange;
        outOfRange.volume = 150;
        std::string rejection;
        try { launcher::save(root, outOfRange); } catch (const std::invalid_argument& e) { rejection = e.what(); }
        require(rejection == "Cannot save settings: Volume is 150; allowed range is 0 to 100.");
        outOfRange = launcher::Settings{};
        outOfRange.postFx.grain = .5f;
        require(launcher::invalidSetting(outOfRange).rfind("Film grain is 0.5;", 0) == 0);
        outOfRange = launcher::Settings{};
        outOfRange.stickDeadzone = 0.95;
        require(launcher::invalidSetting(outOfRange) == "Stick deadzone is 0.95; allowed range is 0 to 0.9");
        outOfRange = launcher::Settings{};
        outOfRange.postFx.curvature = launcher::postFxField("curvature").range.high;
        require(launcher::invalidSetting(outOfRange).empty());
        require(launcher::setupStage("[setup 2/3] Generating game code") == "2 / 3  Generating game code");
        require(launcher::setupStage("[setup 1/1] Building the game from source\r") == "1 / 1  Building the game from source");
        require(launcher::setupStage("Building the game...").empty() && launcher::setupStage("[setup x/3] Bad").empty() &&
                launcher::setupStage("[setup 1/] Bad").empty() && launcher::setupStage("[setup 1/2] ").empty());
        for (const auto preset : {launcher::PostFxPreset::original, launcher::PostFxPreset::subtle, launcher::PostFxPreset::crt}) {
            launcher::PostFx fx;
            fx.sharpen = .5f;
            launcher::applyPostFxPreset(fx, preset);
            require(launcher::postFxPreset(fx) == preset);
        }
        for (const auto& values : launcher::graphicsPresets) {
            launcher::Settings graphics;
            launcher::applyGraphicsPreset(graphics, values.preset);
            require(launcher::graphicsPreset(graphics) == values.preset && graphics.scale == values.scale);
        }
        require(launcher::load(root).mouseSensitivity == 1.0);
        require(launcher::setAsideCorruptSettings(root).empty());
        launcher::save(root, launcher::Settings{});
        require(launcher::setAsideCorruptSettings(root).empty());
        std::ofstream(root / "build-release" / launcher::executable(root).filename()) << "abc";
        std::ofstream(root / ".build-ready") << "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n";
        require(launcher::ready(root));
        std::ofstream(root / "build-release" / launcher::executable(root).filename(), std::ios::app) << "x";
        require(!launcher::ready(root));
    } catch (...) { fs::remove_all(root); throw; }
    fs::remove_all(root);
}
