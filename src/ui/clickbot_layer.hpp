#pragma once

#include "../includes.hpp"
#include "../hacks/clickbot.hpp"
#include "record_layer.hpp"
#include <fmt/format.h>
#include <optional>

const std::unordered_map<int, std::string> buttons = {{1, ""}};

class ClickSettingsLayer : public geode::Popup {

  private:
    ClickSetting settings;
    std::string button;

    SliderNode* volumeSlider = nullptr;
    SliderNode* pitchSlider = nullptr;

    CCLabelBMFont* filenameLabel = nullptr;
    CCLabelBMFont* volumeLabel = nullptr;
    CCLabelBMFont* pitchLabel = nullptr;

    CCMenuItemToggler* disableToggle = nullptr;
    async::TaskHolder<Result<std::optional<std::filesystem::path>>> m_pickTask;
    bool isPickingFile = false;

    bool init(std::string button, geode::Popup* layer);

  public:
    geode::Popup* clickbotLayer = nullptr;

    static ClickSettingsLayer* create(std::string button, geode::Popup* layer);

    void saveSettings() {
        matjson::Value data = matjson::Serialize<ClickSetting>::to_json(settings);
        Mod::get()->setSavedValue(button, data);

        Clickbot::updateSounds();
    }

    void onSelectFile(CCObject*);

    void onDisable(CCObject* obj) {
        CCMenuItemToggler* toggle = static_cast<CCMenuItemToggler*>(obj);

        settings.disabled = !toggle->isToggled();

        saveSettings();
    }

    void updateVolume(SliderNode*, float value) {
        settings.volume = static_cast<int>(value * 300.f);

        volumeLabel->setString(("Volume (" + std::to_string(settings.volume) + "%)").c_str());

        saveSettings();
    }

    void updatePitch(SliderNode*, float value) {
        settings.pitch = value * 3.f;

        auto pitchStr = fmt::format("{:.1f}", settings.pitch);

        if (pitchStr == "1.0")
            settings.pitch = 1.f;

        pitchLabel->setString(("Pitch (" + pitchStr + ")").c_str());

        saveSettings();
    }

    void onRestore(CCObject*);
};

class ClickbotLayer : public geode::Popup {

    SliderNode* volumeSlider = nullptr;
    SliderNode* pitchSlider = nullptr;

    CCLabelBMFont* volumeLabel = nullptr;
    CCLabelBMFont* pitchLabel = nullptr;

  private:
    bool init() override;

  public:
    STATIC_CREATE(ClickbotLayer)

    std::vector<CCLabelBMFont*> labels;

    void open(CCObject*) {
        ClickbotLayer::create()->show();
    }

    void openClickSettings(CCObject* obj) {
        std::string id = static_cast<CCMenuItemSpriteExtra*>(obj)->getID();
        ClickSettingsLayer::create(id, static_cast<geode::Popup*>(this))->show();
    }

    void updateLabels();

    void updateVolume(SliderNode*, float value) {
        int volume = static_cast<int>(value * 300.f);

        volumeLabel->setString(("Master Volume (" + std::to_string(volume) + "%)").c_str());

        Mod::get()->setSavedValue("clickbot_volume", volume);
    }

    void updatePitch(SliderNode*, float value) {
        float pitch = value * 3.f;

        auto pitchStr = fmt::format("{:.1f}", pitch);

        if (pitchStr == "1.0")
            pitch = 1.f;

        pitchLabel->setString(("Master Pitch (" + pitchStr + ")").c_str());

        Mod::get()->setSavedValue("clickbot_pitch", pitch);
    }
};
