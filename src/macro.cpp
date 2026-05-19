#include "includes.hpp"
#include "ui/game_ui.hpp"
#include "ui/record_layer.hpp"

#include <Geode/modify/PlayLayer.hpp>

#include <array>
#include <cctype>

namespace {
int parseXdBotVersionString(std::string_view version) {
    auto firstSpace = version.find_first_of(" \n\r\t");
    if (firstSpace != std::string_view::npos)
        version = version.substr(0, firstSpace);
    if (!version.empty() && version.front() == 'v')
        version.remove_prefix(1);
    if (version.empty())
        return 0;

    auto parts = geode::utils::string::split(std::string(version), ".");
    if (parts.empty() || parts.size() > 3)
        return 0;
    while (parts.size() < 3)
        parts.push_back("0");

    std::array<int, 3> nums = {};
    for (size_t i = 0; i < nums.size(); ++i) {
        auto part = geode::utils::numFromString<int>(parts[i]);
        if (!part)
            return 0;
        nums[i] = part.unwrap();
    }

    return nums[0] * 1000 + nums[1] * 100 + nums[2];
}

bool isLegacyxdBotVersion(std::string_view botName, int versionCode) {
    if (botName != "xdBot")
        return false;

    if (versionCode <= 0)
        return true;

    if (versionCode < 1000)
        return false;

    return versionCode <= 2500;
}

bool isLegacyxdBotVersion(std::string_view botName, std::string_view version) {
    return isLegacyxdBotVersion(botName, parseXdBotVersionString(version));
}

bool looksLikeTextJson(std::span<uint8_t const> data) {
    for (auto byte : data) {
        if (!std::isspace(static_cast<unsigned char>(byte)))
            return byte == '{' || byte == '[';
    }
    return false;
}

void applyFrameFixData(Macro& macro) {
    for (auto& fix : macro.frameFixes) {
        for (auto& inp : macro.inputs) {
            if (inp.frame != static_cast<uint64_t>(fix.frame))
                continue;

            const auto& frameData = inp.player2 ? fix.p2 : fix.p1;
            inp.xPosition = frameData.pos.x;
            inp.yPosition = frameData.pos.y;
            inp.rotation = frameData.rotation;
        }
    }
}

Macro macroFromLegacy(const LegacyMacro& legacy) {
    Macro macro = Macro::fromLegacy(legacy);
    applyFrameFixData(macro);
    return macro;
}

Macro parseJsonMacro(std::span<uint8_t const> data) {
    Macro macro;

    auto parseResult =
        matjson::parse(std::string_view(reinterpret_cast<char const*>(data.data()), data.size()));
    if (!parseResult)
        parseResult = matjson::msgpack::parse(data);
    if (!parseResult) {
        log::warn("JSON macro parse failed: {}", parseResult.unwrapErr().message);
        return Macro();
    }

    auto const& json = parseResult.unwrap();

    if (auto v = json["author"].asString())
        macro.author = v.unwrap();
    if (auto v = json["description"].asString())
        macro.description = v.unwrap();
    if (auto v = json["duration"].asDouble())
        macro.duration = static_cast<float>(v.unwrap());
    if (auto v = json["gameVersion"].asDouble())
        macro.gameVersion = static_cast<int>(std::round(v.unwrap() * 1000.0));
    if (auto v = json["framerate"].asDouble())
        macro.framerate = v.unwrap();
    if (auto v = json["seed"].asInt())
        macro.seed = static_cast<uintptr_t>(v.unwrap());
    if (auto v = json["coins"].asInt())
        macro.coins = static_cast<int>(v.unwrap());
    if (auto v = json["ldm"].asBool())
        macro.ldm = v.unwrap();
    if (auto v = json["level"]["id"].asInt())
        macro.levelInfo.id = static_cast<uint32_t>(v.unwrap());
    if (auto v = json["level"]["name"].asString())
        macro.levelInfo.name = v.unwrap();
    if (auto v = json["bot"]["name"].asString())
        macro.botInfo.name = v.unwrap();

    std::string rawBotVersion;
    if (auto v = json["bot"]["version"].asString()) {
        rawBotVersion = v.unwrap();
        macro.botInfo.version = parseXdBotVersionString(rawBotVersion);
    } else if (auto v = json["bot"]["version"].asInt()) {
        macro.botInfo.version = static_cast<int>(v.unwrap());
    }

    macro.xdBotMacro = Macro::isBotMacroName(macro.botInfo.name);
    macro.isLegacy = rawBotVersion.empty()
                         ? isLegacyxdBotVersion(macro.botInfo.name, macro.botInfo.version)
                         : isLegacyxdBotVersion(macro.botInfo.name, rawBotVersion);

    int frameOffset = 0;
    if (macro.isLegacy && !rawBotVersion.empty()) {
        auto parsedVersion = parseXdBotVersionString(rawBotVersion);
        if (parsedVersion > 0 && parsedVersion < 2306)
            frameOffset = 1;
    }

    if (json.contains("inputs") && json["inputs"].isArray()) {
        for (auto const& inputJson : json["inputs"].asArray().unwrap()) {
            auto frameVal = inputJson["frame"].asInt();
            if (!frameVal)
                continue;

            input inp;
            inp.frame = static_cast<uint64_t>(frameVal.unwrap()) + frameOffset;
            if (auto v = inputJson["btn"].asInt())
                inp.button = static_cast<uint8_t>(v.unwrap());
            if (auto v = inputJson["2p"].asBool())
                inp.player2 = v.unwrap();
            if (auto v = inputJson["down"].asBool())
                inp.down = v.unwrap();
            macro.inputs.push_back(std::move(inp));
        }
    }

    if (json.contains("frameFixes") && json["frameFixes"].isArray()) {
        for (auto const& frameFixJson : json["frameFixes"].asArray().unwrap()) {
            auto frameVal = frameFixJson["frame"].asInt();
            if (!frameVal)
                continue;

            gdr_legacy::FrameFix fix;
            fix.frame = static_cast<int>(frameVal.unwrap()) + frameOffset;

            if (frameFixJson.contains("player1")) {
                if (auto v = frameFixJson["player1"].asString())
                    fix.p1.pos = dataFromString(v.unwrap());
                if (auto v = frameFixJson["player2"].asString())
                    fix.p2.pos = dataFromString(v.unwrap());
                fix.p1.rotate = false;
                fix.p2.rotate = false;
            } else if (frameFixJson.contains("player1X")) {
                fix.p1.pos =
                    ccp(static_cast<float>(frameFixJson["player1X"].asDouble().unwrapOr(0.0)),
                        static_cast<float>(frameFixJson["player1Y"].asDouble().unwrapOr(0.0)));
                fix.p2.pos =
                    ccp(static_cast<float>(frameFixJson["player2X"].asDouble().unwrapOr(0.0)),
                        static_cast<float>(frameFixJson["player2Y"].asDouble().unwrapOr(0.0)));
                fix.p1.rotate = false;
                fix.p2.rotate = false;
            } else if (frameFixJson.contains("p1")) {
                auto const& p1 = frameFixJson["p1"];
                if (p1.contains("x"))
                    fix.p1.pos.x = static_cast<float>(p1["x"].asDouble().unwrapOr(0.0));
                if (p1.contains("y"))
                    fix.p1.pos.y = static_cast<float>(p1["y"].asDouble().unwrapOr(0.0));
                if (p1.contains("r"))
                    fix.p1.rotation = static_cast<float>(p1["r"].asDouble().unwrapOr(0.0));

                if (frameFixJson.contains("p2")) {
                    auto const& p2 = frameFixJson["p2"];
                    if (p2.contains("x"))
                        fix.p2.pos.x = static_cast<float>(p2["x"].asDouble().unwrapOr(0.0));
                    if (p2.contains("y"))
                        fix.p2.pos.y = static_cast<float>(p2["y"].asDouble().unwrapOr(0.0));
                    if (p2.contains("r"))
                        fix.p2.rotation = static_cast<float>(p2["r"].asDouble().unwrapOr(0.0));
                }
            } else {
                continue;
            }

            macro.frameFixes.push_back(std::move(fix));
        }
    }

    applyFrameFixData(macro);
    return macro;
}
} // namespace

bool Macro::isBotMacroName(std::string_view botName) {
    return botName == "qBot" || botName == "xdBot";
}

void Macro::recordAction(int frame, int button, bool player2, bool hold) {
    PlayLayer* pl = PlayLayer::get();
    if (!pl)
        return;

    auto& g = Global::get();

    if (g.macro.inputs.empty()) {
        Macro::updateInfo(pl);
        g.macro.framerate = Global::getTPS();
    }

    if (Macro::flipControls())
        player2 = !player2;

    for (int i = (int)g.macro.inputs.size() - 1; i >= 0; i--) {
        auto& last = g.macro.inputs[i];
        if (last.button == button && last.player2 == player2) {
            if (last.down == hold)
                return;
            break;
        }
    }

    if (!hold) {
        bool hasPress = false;
        for (int i = (int)g.macro.inputs.size() - 1; i >= 0; i--) {
            auto& inp = g.macro.inputs[i];
            if (inp.button == button && inp.player2 == player2 && inp.down) {
                hasPress = true;
                break;
            }
        }
        if (!hasPress)
            return;
    }

    PlayerObject* physicsPlayer =
        player2 && pl->m_gameState.m_isDualMode && pl->m_player2 ? pl->m_player2 : pl->m_player1;
    g.macro.inputs.push_back(input(frame, button, player2, hold, physicsPlayer));
}

void Macro::recordFrameFix(int frame, PlayerObject* p1, PlayerObject* p2) {
    float p1Rotation = p1 ? p1->getRotation() : 0.f;
    float p2Rotation = p2 ? p2->getRotation() : 0.f;

    if (p1) {
        while (p1Rotation < 0 || p1Rotation > 360)
            p1Rotation += p1Rotation < 0 ? 360.f : -360.f;
    }
    if (p2) {
        while (p2Rotation < 0 || p2Rotation > 360)
            p2Rotation += p2Rotation < 0 ? 360.f : -360.f;
    }

    gdr_legacy::FrameData p1Data;
    if (p1) {
        p1Data.pos = p1->getPosition();
        p1Data.rotation = p1Rotation;
    }

    gdr_legacy::FrameData p2Data;
    if (p2) {
        p2Data.pos = p2->getPosition();
        p2Data.rotation = p2Rotation;
    }

    Global::get().macro.frameFixes.push_back({frame, p1Data, p2Data});
}

bool Macro::flipControls() {
    PlayLayer* pl = PlayLayer::get();
    if (!pl)
        return GameManager::get()->getGameVariable(GameVar::Flip2PlayerControls);

    return pl->m_isPlatformer ? false
                              : GameManager::get()->getGameVariable(GameVar::Flip2PlayerControls);
}

void Macro::autoSave(GJGameLevel* level, int number) {
    if (!level)
        level = PlayLayer::get() != nullptr ? PlayLayer::get()->m_level : nullptr;
    if (!level)
        return;

    std::string levelname = level->m_levelName;
#ifdef GEODE_IS_IOS
    std::filesystem::path autoSavesPath = Mod::get()->getSaveDir() / "autosaves";
#else
    std::filesystem::path autoSavesPath =
        Mod::get()->getSettingValue<std::filesystem::path>("autosaves_folder");
#endif
    std::filesystem::path path = autoSavesPath / fmt::format("autosave_{}_{}", levelname, number);

    if (!std::filesystem::exists(autoSavesPath))
        return;

    std::string username = GJAccountManager::sharedState() != nullptr
                               ? GJAccountManager::sharedState()->m_username
                               : "";
    int result = Macro::save(username,
                             fmt::format("AutoSave {} in level {}", number, levelname),
                             geode::utils::string::pathToString(path));

    if (result != 0)
        log::debug("Failed to autosave macro. ID: {}. Path: {}", result, path);
}

void Macro::tryAutosave(GJGameLevel* level, CheckpointObject* cp) {
    auto& g = Global::get();

    if (g.state != state::recording)
        return;
    if (!g.autosaveEnabled)
        return;
    if (!g.checkpoints.contains(cp))
        return;

#ifdef GEODE_IS_IOS
    std::filesystem::path autoSavesPath = g.mod->getSaveDir() / "autosaves";
#else
    std::filesystem::path autoSavesPath =
        g.mod->getSettingValue<std::filesystem::path>("autosaves_folder");
#endif

    if (!std::filesystem::exists(autoSavesPath))
        return log::debug("Failed to access auto saves path.");

    std::string levelname = level->m_levelName;
    std::filesystem::path path =
        autoSavesPath / fmt::format("autosave_{}_{}", levelname, g.currentSession);
    std::error_code ec;
    std::filesystem::remove(geode::utils::string::pathToString(path) + ".gdr", ec);
    if (ec)
        log::warn("Failed to remove previous autosave");

    autoSave(level, g.currentSession);
}

void Macro::updateInfo(PlayLayer* pl) {
    if (!pl)
        return;

    auto& g = Global::get();

    GJGameLevel* level = pl->m_level;
    if (level->m_lowDetailModeToggled != g.macro.ldm)
        g.macro.ldm = level->m_lowDetailModeToggled;

    int id = level->m_levelID.value();
    if (static_cast<int>(g.macro.levelInfo.id) != id)
        g.macro.levelInfo.id = id;

    std::string name = level->m_levelName;
    if (name != g.macro.levelInfo.name)
        g.macro.levelInfo.name = name;

    std::string author = GJAccountManager::sharedState()->m_username;
    if (g.macro.author != author)
        g.macro.author = author;

    if (g.macro.author == "")
        g.macro.author = "N/A";

    g.macro.botInfo.name = "qBot";
    g.macro.botInfo.version = getModVersionCode();
    g.macro.platformer = pl->m_isPlatformer;
    g.macro.xdBotMacro = true;
}

void Macro::applyPhysicsInput(PlayerObject* player, const input& inp) {
    if (!player)
        return;

    if (inp.xPosition == 0.f && inp.yPosition == 0.f && inp.rotation == 0.f &&
        inp.xVelocity == 0.0 && inp.yVelocity == 0.0)
        return;

    player->setPosition({inp.xPosition, inp.yPosition});
    player->setRotation(inp.rotation);
    player->m_platformerXVelocity = inp.xVelocity;
    player->m_yVelocity = inp.yVelocity;
}

void Macro::updateTPS() {
    auto& g = Global::get();

    if (g.state != state::none && !g.macro.inputs.empty()) {
        if (g.previousTps == 0.f) {
            g.previousTpsEnabled = g.tpsEnabled;
            g.previousTps = g.tps;
        }

        g.setTps(g.macro.framerate);
        g.setTpsEnabled(g.macro.framerate != 240.f);

    } else if (g.previousTps != 0.f) {
        g.setTpsEnabled(g.previousTpsEnabled);
        g.setTps(g.previousTps);
        g.previousTps = 0.f;
    }

    if (g.layer)
        static_cast<RecordLayer*>(g.layer)->updateTPS();
}

void Macro::syncPlaybackStateToFrame(int frame) {
    auto& g = Global::get();

    g.currentAction = 0;
    while (g.currentAction < g.macro.inputs.size() &&
           g.macro.inputs[g.currentAction].frame < static_cast<uint64_t>(frame))
        g.currentAction++;

    g.currentFrameFix = 0;
    while (g.currentFrameFix < g.macro.frameFixes.size() &&
           g.macro.frameFixes[g.currentFrameFix].frame < frame)
        g.currentFrameFix++;
}

LegacyMacro Macro::toLegacy() const {
    LegacyMacro legacy;
    legacy.author = author;
    legacy.description = description;
    legacy.duration = duration;
    legacy.gameVersion = static_cast<float>(gameVersion) / 1000.0f;
    legacy.framerate = framerate;
    legacy.seed = seed;
    legacy.coins = coins;
    legacy.ldm = ldm;
    legacy.botInfo.name = botInfo.name;
    legacy.botInfo.version = getModVersionString();
    legacy.levelInfo.id = levelInfo.id;
    legacy.levelInfo.name = levelInfo.name;

    for (const auto& inp : inputs) {
        legacy.inputs.push_back(
            legacy_input(static_cast<int>(inp.frame), inp.button, inp.player2, inp.down));
    }

    legacy.frameFixes = frameFixes;

    return legacy;
}

Macro Macro::fromLegacy(const LegacyMacro& legacy) {
    Macro macro;
    macro.author = legacy.author;
    macro.description = legacy.description;
    macro.duration = legacy.duration;
    macro.gameVersion = static_cast<int>(std::round(legacy.gameVersion * 1000.0f));
    macro.framerate = legacy.framerate;
    macro.seed = legacy.seed;
    macro.coins = legacy.coins;
    macro.ldm = legacy.ldm;
    macro.platformer = false;
    macro.botInfo.name = legacy.botInfo.name;

    macro.botInfo.version = parseXdBotVersionString(legacy.botInfo.version);
    macro.isLegacy = isLegacyxdBotVersion(legacy.botInfo.name, legacy.botInfo.version);

    macro.levelInfo.id = legacy.levelInfo.id;
    macro.levelInfo.name = legacy.levelInfo.name;
    macro.frameFixes = legacy.frameFixes;

    for (const auto& inp : legacy.inputs) {
        macro.inputs.push_back(input(static_cast<uint64_t>(inp.frame),
                                     static_cast<uint8_t>(inp.button),
                                     inp.player2,
                                     inp.down));
    }

    macro.xdBotMacro = Macro::isBotMacroName(legacy.botInfo.name);

    return macro;
}

gdr::Result<std::vector<uint8_t>> Macro::exportGDR2() {
    sortInputs();
    return gdr::Replay<Macro, input>::exportData();
}

std::vector<uint8_t> Macro::exportGDR1() {
    LegacyMacro legacy = toLegacy();
    return legacy.exportData(false);
}

std::vector<uint8_t> Macro::exportJSON() {
    LegacyMacro legacy = toLegacy();
    return legacy.exportData(true);
}

void Macro::saveExtension(binary_writer& writer) const {
    writer << static_cast<uint32_t>(geode::Mod::get()->getVersion().getMajor());
    writer << static_cast<uint32_t>(geode::Mod::get()->getVersion().getMinor());
    writer << static_cast<uint32_t>(geode::Mod::get()->getVersion().getPatch());

    writer << static_cast<uint64_t>(frameFixes.size());

    for (const auto& fix : frameFixes) {
        writer << static_cast<uint64_t>(fix.frame);
        writer << fix.p1.pos.x;
        writer << fix.p1.pos.y;
        writer << fix.p1.rotation;
        writer << fix.p1.rotate;
        writer << fix.p2.pos.x;
        writer << fix.p2.pos.y;
        writer << fix.p2.rotation;
        writer << fix.p2.rotate;
    }
}

void Macro::parseExtension(binary_reader& reader) {
    auto parseFrameFixes =
        [](binary_reader& stream, uint64_t count, std::vector<gdr_legacy::FrameFix>& out) {
            out.clear();
            out.reserve(count);

            for (uint64_t i = 0; i < count; i++) {
                gdr_legacy::FrameFix fix;
                uint64_t frame = 0;
                stream >> frame;
                if (stream.empty() && count != 0 && i + 1 != count)
                    return false;

                fix.frame = static_cast<int>(frame);
                stream >> fix.p1.pos.x;
                stream >> fix.p1.pos.y;
                stream >> fix.p1.rotation;
                stream >> fix.p1.rotate;
                stream >> fix.p2.pos.x;
                stream >> fix.p2.pos.y;
                stream >> fix.p2.rotation;
                stream >> fix.p2.rotate;

                out.push_back(fix);
            }

            return true;
        };

    auto original = reader.data();

    {
        binary_reader versionedReader(original);
        uint32_t major = 0, minor = 0, patch = 0;
        uint64_t count = 0;

        versionedReader >> major;
        versionedReader >> minor;
        versionedReader >> patch;
        versionedReader >> count;

        std::vector<gdr_legacy::FrameFix> parsedFixes;
        bool plausibleVersion = major >= 1 && major <= 10 && minor < 100 && patch < 100;

        if (plausibleVersion && parseFrameFixes(versionedReader, count, parsedFixes) &&
            versionedReader.empty()) {
            isLegacy = botInfo.name == "xdBot" &&
                       geode::VersionInfo(major, minor, patch) <= geode::VersionInfo(2, 5, 0);
            frameFixes = std::move(parsedFixes);
            reader.skip(original.size());
            return;
        }
    }

    {
        binary_reader legacyReader(original);
        uint64_t count = 0;
        legacyReader >> count;

        std::vector<gdr_legacy::FrameFix> parsedFixes;
        if (parseFrameFixes(legacyReader, count, parsedFixes) && legacyReader.empty()) {
            isLegacy = isLegacyxdBotVersion(botInfo.name, botInfo.version);
            frameFixes = std::move(parsedFixes);
            reader.skip(original.size());
            return;
        }
    }

    frameFixes.clear();
}

Macro Macro::importData(std::vector<uint8_t>& data) {
    std::span<uint8_t const> raw(data.data(), data.size());

    if (looksLikeTextJson(raw)) {
        Macro macro = parseJsonMacro(raw);
        if (!macro.inputs.empty() || !macro.botInfo.name.empty() || !macro.levelInfo.name.empty())
            return macro;
    }

    bool shouldTryGDR2 = data.size() >= 3 && data[0] == 'G' && data[1] == 'D' && data[2] == 'R';

    if (shouldTryGDR2) {
        std::span<uint8_t> span(data.data(), data.size());
        auto result = gdr::Replay<Macro, input>::importData(span);
        if (result.isOk()) {
            Macro macro = std::move(result).unwrap();
            macro.xdBotMacro = Macro::isBotMacroName(macro.botInfo.name);
            macro.isLegacy = false;
            return macro;
        }
        log::warn("Primary GDR import failed: {}", result.unwrapErr());
    }

    {
        LegacyMacro legacy = LegacyMacro::importData(data);
        if (!legacy.inputs.empty() || !legacy.botInfo.name.empty()) {
            return macroFromLegacy(legacy);
        }
    }

    log::error("Failed to import macro data in any format");
    return Macro();
}

int Macro::save(std::string author, std::string desc, std::string path, SaveFormat format) {
    auto& g = Global::get();

    if (g.macro.inputs.empty())
        return 31;

    std::string extension;
    switch (format) {
    case SaveFormat::GDR2:
        extension = ".gdr2";
        break;
    case SaveFormat::GDR1:
        extension = ".gdr";
        break;
    case SaveFormat::JSON:
        extension = ".gdr.json";
        break;
    }

    int iterations = 0;

    while (std::filesystem::exists(path + extension)) {
        iterations++;

        if (iterations > 1) {
            int length = 3 + geode::utils::numToString(iterations - 1).length();
            path.erase(path.length() - length, length);
        }

        path += fmt::format(" ({})", geode::utils::numToString(iterations));
    }

    path += extension;

    log::debug("Saving macro to path: {}", path);

    g.macro.author = author;
    g.macro.description = desc;
    g.macro.duration = g.macro.inputs.back().frame / g.macro.framerate;

    std::vector<uint8_t> data;

    switch (format) {
    case SaveFormat::GDR2: {
        auto result = g.macro.exportGDR2();
        if (result.isErr()) {
            log::error("GDR2 export failed: {}", result.unwrapErr());
            return 23;
        }
        data = std::move(result).unwrap();
        break;
    }
    case SaveFormat::GDR1:
        data = g.macro.exportGDR1();
        break;
    case SaveFormat::JSON:
        data = g.macro.exportJSON();
        break;
    }

    if (data.empty())
        return 23;

    auto writeResult = geode::utils::file::writeBinary(path, data);
    if (writeResult.isErr()) {
        log::error("Failed to write file: {}", writeResult.unwrapErr());
        return 20;
    }

    return 0;
}

bool Macro::loadXDFile(std::filesystem::path path) {
    Macro newMacro = Macro::XDtoGDR(path);
    if (newMacro.description == "fail")
        return false;

    Global::get().macro = newMacro;
    return true;
}

Macro Macro::XDtoGDR(std::filesystem::path path) {
    Macro newMacro;
    newMacro.author = "N/A";
    newMacro.description = "N/A";
    newMacro.gameVersion =
        static_cast<int>(std::round(static_cast<double>(GEODE_GD_VERSION) * 1000.0));

    auto readResult = geode::utils::file::readString(path);
    if (readResult.isErr()) {
        newMacro.description = "fail";
        return newMacro;
    }

    float fpsMultiplier = 1.f;

    auto lines = geode::utils::string::split(readResult.unwrap(), "\n");
    for (auto& line : lines) {
        auto action = geode::utils::string::split(line, "|");

        if (action.empty())
            continue;

        if (action.size() < 4) {
            if (action[0] == "android")
                fpsMultiplier = 4.f;
            else
                fpsMultiplier =
                    240.f / geode::utils::numFromString<float>(action[0]).unwrapOr(240.f);
            continue;
        }

        int frame = static_cast<int>(
            round(geode::utils::numFromString<float>(action[0]).unwrapOr(0.f) * fpsMultiplier));
        int button = geode::utils::numFromString<int>(action[2]).unwrapOr(0);
        bool hold = action[1] == "1";
        bool player2 = action[3] == "1";
        bool posOnly = action.size() > 4 && action[4] == "1";

        if (!posOnly)
            newMacro.inputs.push_back(input(frame, button, player2, hold));
        else {
            cocos2d::CCPoint p1Pos =
                ccp(geode::utils::numFromString<float>(action[5]).unwrapOr(0.f),
                    geode::utils::numFromString<float>(action[6]).unwrapOr(0.f));
            cocos2d::CCPoint p2Pos =
                ccp(geode::utils::numFromString<float>(action[11]).unwrapOr(0.f),
                    geode::utils::numFromString<float>(action[12]).unwrapOr(0.f));
            newMacro.frameFixes.push_back({frame, {p1Pos, 0.f, false}, {p2Pos, 0.f, false}});
        }
    }

    newMacro.xdBotMacro = true;
    newMacro.isLegacy = true;
    return newMacro;
}

void Macro::resetState(bool cp) {
    auto& g = Global::get();

    g.restart = false;
    g.state = state::none;

    if (!cp)
        g.checkpoints.clear();

    Interface::updateLabels();
    Interface::updateButtons();
}

void Macro::togglePlaying() {
    if (Global::hasIncompatibleMods() || Global::enabledIncompatibleGDSettings())
        return;

    auto& g = Global::get();

    if (g.layer) {
        static_cast<RecordLayer*>(g.layer)->playing->toggle(Global::get().state != state::playing);
        static_cast<RecordLayer*>(g.layer)->togglePlaying();
    } else {
        RecordLayer* layer = RecordLayer::create();
        layer->togglePlaying();
        layer->onClose(nullptr);
    }
}

void Macro::toggleRecording() {
    if (Global::hasIncompatibleMods() || Global::enabledIncompatibleGDSettings())
        return;

    auto& g = Global::get();

    if (g.layer) {
        static_cast<RecordLayer*>(g.layer)->recording->toggle(Global::get().state !=
                                                              state::recording);
        static_cast<RecordLayer*>(g.layer)->toggleRecording();
    } else {
        RecordLayer* layer = RecordLayer::create();
        layer->toggleRecording();
        layer->onClose(nullptr);
    }
}

bool Macro::shouldStep() {
    auto& g = Global::get();

    if (g.stepFrame)
        return true;
    if (Global::getMacroFrame() == 0)
        return true;

    return false;
}
