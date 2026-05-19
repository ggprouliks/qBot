#pragma once

#include "../includes.hpp"

class RenderSettingsLayer : public geode::Popup, public TextInputDelegate {

  public:
    SliderNode* sfxSlider = nullptr;
    SliderNode* musicSlider = nullptr;
    TextInput* argsInput = nullptr;
    TextInput* audioArgsInput = nullptr;
    TextInput* secondsInput = nullptr;
    TextInput* videoArgsInput = nullptr;
    TextInput* fadeInInput = nullptr;
    TextInput* fadeOutInput = nullptr;
    TextInput* extensionInput = nullptr;

    Mod* mod = nullptr;

  private:
    bool init() override;

  public:
    STATIC_CREATE(RenderSettingsLayer)

    void open(CCObject*) {
        create()->show();
    }
    void close(CCObject*) {
        keyBackClicked();
    }

    void textChanged(CCTextInputNode* node) override;
    void onSlider(SliderNode*, float);
    void onDefaults(CCObject*);
    void showInfoPopup(CCObject*);
};
