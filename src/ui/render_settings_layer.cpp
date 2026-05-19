#include "render_settings_layer.hpp"
#include "record_layer.hpp"

namespace {
CCTextInputNode* rawInput(geode::TextInput* input) {
    return input ? input->getInputNode() : nullptr;
}

void styleInput(geode::TextInput* input, cocos2d::CCPoint position, float scale, GLubyte opacity) {
    input->setPosition(position);
    input->setScale(scale);
    auto* bg = input->getBGSprite();
    bg->setOpacity(opacity);
    bg->setColor({0, 0, 0});
}

void configureLegacyRaw(geode::TextInput* input,
                        cocos2d::CCSize contentSize,
                        float maxLabelWidth,
                        float maxLabelScale) {
    auto raw = input->getInputNode();
    raw->m_textField->setAnchorPoint({0.5f, 0.5f});
    raw->m_textLabel->setAnchorPoint({0.5f, 0.5f});
    raw->ignoreAnchorPointForPosition(true);
    raw->setContentSize(contentSize);
    raw->setMaxLabelWidth(maxLabelWidth);
    raw->setMaxLabelScale(maxLabelScale);
}

void setInputEnabled(geode::TextInput* input,
                     bool enabled,
                     GLubyte bgOpacity,
                     GLubyte textOpacity) {
    input->setEnabled(enabled);
    input->getInputNode()->m_textLabel->setOpacity(textOpacity);
    input->getBGSprite()->setOpacity(bgOpacity);
}
} // namespace

void RenderSettingsLayer::textChanged(CCTextInputNode* node) {
    if (secondsInput && secondsInput->getString() != "" && node == rawInput(secondsInput)) {
        std::string value = secondsInput->getString();
        if (value == ".")
            secondsInput->setString("0.");
        else if (std::count(value.begin(), value.end(), '.') == 2)
            return secondsInput->setString(
                mod->getSavedValue<std::string>("render_seconds_after").c_str());
    }

    mod->setSavedValue("render_seconds_after", std::string(secondsInput->getString()));
    mod->setSavedValue("render_args", std::string(argsInput->getString()));
    mod->setSavedValue("render_audio_args", std::string(audioArgsInput->getString()));
    mod->setSavedValue("render_video_args", std::string(videoArgsInput->getString()));
    mod->setSavedValue("render_fade_in_time", std::string(fadeInInput->getString()));
    mod->setSavedValue("render_fade_out_time", std::string(fadeOutInput->getString()));
    mod->setSavedValue("render_file_extension", std::string(extensionInput->getString()));
}

void RenderSettingsLayer::onDefaults(CCObject*) {
    geode::createQuickPopup(
        "Restore",
        "<cr>Restore</c> default render settings?",
        "Cancel",
        "Yes",
        [this](auto, bool btn2) {
            if (!btn2)
                return;
            auto& g = Global::get();

            g.mod->setSavedValue("render_args", std::string("-pix_fmt yuv420p"));
            g.mod->setSavedValue("render_audio_args", std::string(""));
            g.mod->setSavedValue("render_video_args",
                                 std::string("colorspace=all=bt709:iall=bt470bg:fast=1"));
            g.mod->setSavedValue("render_only_song", false);
            g.mod->setSavedValue("render_music_volume", 1.0);
            g.mod->setSavedValue("render_sfx_volume", 1.0);
            g.mod->setSavedValue("render_file_extension", std::string(".mp4"));
            g.mod->setSavedValue("render_fade_in", false);
            g.mod->setSavedValue("render_fade_out", false);
            g.mod->setSavedValue("render_fade_in_time", geode::utils::numToString(2));
            g.mod->setSavedValue("render_fade_out_time", geode::utils::numToString(2));
            g.mod->setSavedValue("render_hide_endscreen", false);
            g.mod->setSavedValue("render_hide_levelcomplete", false);

            auto children = CCScene::get()->getChildrenExt();
            for (auto obj : children) {
                if (auto layer = typeinfo_cast<RecordLayer*>(obj)) {
                    layer->onClose(nullptr);
                    break;
                }
            }

            this->keyBackClicked();
            RecordLayer::openMenu(true);
            RenderSettingsLayer* layer = create();
            layer->m_noElasticity = true;
            layer->show();
        });
}

bool RenderSettingsLayer::init() {
    if (!Popup::init(396, 277, Utils::getTexture().c_str()))
        return false;
    setTitle("Render Settings");
#ifndef GEODE_IS_IOS
    bool usingApi = Renderer::shouldUseAPI();
#endif

    cocos2d::CCPoint offset =
        (CCDirector::sharedDirector()->getWinSize() - m_mainLayer->getContentSize()) / 2;
    m_mainLayer->setPosition(m_mainLayer->getPosition() - offset);
    m_closeBtn->setPosition(m_closeBtn->getPosition() + offset);
    m_bgSprite->setPosition(m_bgSprite->getPosition() + offset);
    m_title->setPosition(m_title->getPosition() + offset);

    mod = Mod::get();
    Utils::setBackgroundColor(m_bgSprite);

    if (mod->getSavedValue<std::string>("render_seconds_after") == "")
        mod->setSavedValue("render_seconds_after", geode::utils::numToString(0));

#ifndef GEODE_IS_IOS
    auto const rowInputOpacity = static_cast<GLubyte>(usingApi ? 40 : 75);
#else
    constexpr GLubyte rowInputOpacity = 75;
#endif

    CCMenu* menu = CCMenu::create();
    m_mainLayer->addChild(menu);
    menu->setPositionX(menu->getPositionX() - 67);

    CCLabelBMFont* lbl = CCLabelBMFont::create("Extra Args:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, 88));
    lbl->setAnchorPoint({0, 0.5});
#ifndef GEODE_IS_IOS
    lbl->setOpacity(usingApi ? 90 : 200);
#else
    lbl->setOpacity(200);
#endif
    lbl->setScale(0.325);
    menu->addChild(lbl);

    argsInput = TextInput::create(185.f, "args", "chatFont.fnt");
    styleInput(argsInput, {42, 87}, 0.75f, rowInputOpacity);
    configureLegacyRaw(argsInput, {120.f, 20.f}, 110.f, 0.6f);
    argsInput->setString(mod->getSavedValue<std::string>("render_args").c_str());
    argsInput->setDelegate(this);
    argsInput->setFilter(" 0123456789abcdefghijklmnopqrstuvwxyz-_:;.\"\\/[](){}+=<>|!*&'%@");
    menu->addChild(argsInput);

    lbl = CCLabelBMFont::create("Audio Args:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, 55));
    lbl->setAnchorPoint({0, 0.5});
#ifndef GEODE_IS_IOS
    lbl->setOpacity(usingApi ? 90 : 200);
#else
    lbl->setOpacity(200);
#endif
    lbl->setScale(0.325);
    menu->addChild(lbl);

    audioArgsInput = TextInput::create(185.f, "audio args", "chatFont.fnt");
    styleInput(audioArgsInput, {41, 55}, 0.75f, rowInputOpacity);
    configureLegacyRaw(audioArgsInput, {180.f, 20.f}, 165.f, 0.6f);
    audioArgsInput->setString(mod->getSavedValue<std::string>("render_audio_args").c_str());
    audioArgsInput->setDelegate(this);
    audioArgsInput->setFilter(" 0123456789abcdefghijklmnopqrstuvwxyz-_:;.\"\\/[](){}+=<>|!*&'%@");
    menu->addChild(audioArgsInput);

    lbl = CCLabelBMFont::create("Video Args:", "bigFont.fnt");
    lbl->setAnchorPoint({0, 0.5});
#ifndef GEODE_IS_IOS
    lbl->setOpacity(usingApi ? 90 : 200);
#else
    lbl->setOpacity(200);
#endif
    lbl->setScale(0.325f);
    lbl->setPosition({-105, 24});
    menu->addChild(lbl);

    videoArgsInput = TextInput::create(185.f, "video args", "chatFont.fnt");
    styleInput(videoArgsInput, {41, 24}, 0.75f, rowInputOpacity);
    configureLegacyRaw(videoArgsInput, {180.f, 20.f}, 165.f, 0.6f);
#ifndef GEODE_IS_IOS
    videoArgsInput->setString(
        usingApi ? "" : mod->getSavedValue<std::string>("render_video_args").c_str());
#else
    videoArgsInput->setString(mod->getSavedValue<std::string>("render_video_args").c_str());
#endif
    videoArgsInput->setFilter(" 0123456789abcdefghijklmnopqrstuvwxyz-_:;.\"\\/[](){}+=<>|!*&'%@");
    videoArgsInput->setDelegate(this);
    menu->addChild(videoArgsInput);

    lbl = CCLabelBMFont::create("Render after completion:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, -5));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    secondsInput = TextInput::create(41.f, "sec", "chatFont.fnt");
    styleInput(secondsInput, {65, -6}, 0.75f, 90);
    configureLegacyRaw(secondsInput, {41.f, 20.f}, 26.f, 0.7f);
    secondsInput->setString(mod->getSavedValue<std::string>("render_seconds_after").c_str());
    secondsInput->setDelegate(this);
    secondsInput->setMaxCharCount(2);
    secondsInput->setFilter("0123456789.");
    menu->addChild(secondsInput);

    lbl = CCLabelBMFont::create("s", "chatFont.fnt");
    lbl->setPosition(ccp(84, -5));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setScale(0.825);
    menu->addChild(lbl);

    lbl = CCLabelBMFont::create("File Extension:", "bigFont.fnt");
    lbl->setPosition(ccp(110, -5));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.3f);
    menu->addChild(lbl);

    extensionInput = TextInput::create(46.f, "", "chatFont.fnt");
    styleInput(extensionInput, ccp(209, -5), 0.8f, 90);
    extensionInput->setString(
        Mod::get()->getSavedValue<std::string>("render_file_extension").c_str());
    extensionInput->setDelegate(this);
    extensionInput->setFilter("abcdefghijklmnñopqrstuvwxyz0123456789.");
    menu->addChild(extensionInput);

    lbl = CCLabelBMFont::create("Fade In:", "bigFont.fnt");
    lbl->setPosition(ccp(25, -32));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    fadeInInput = TextInput::create(50.f, "s", "bigFont.fnt");
    styleInput(fadeInInput, ccp(100, -32), 0.5f, 90);
    fadeInInput->setString(Mod::get()->getSavedValue<std::string>("render_fade_in_time").c_str());
    fadeInInput->setDelegate(this);
    fadeInInput->setFilter("0123456789.");
    menu->addChild(fadeInInput);

    CCMenuItemToggler* toggle =
        CCMenuItemExt::createTogglerWithStandardSprites(1.f, [this](auto sender) {
            auto* item = static_cast<CCMenuItemToggler*>(sender);
            Mod::get()->setSavedValue(item->getID(), !item->isToggled());
        });
    toggle->setPosition(ccp(130, -32));
    toggle->setScale(0.555);
    toggle->toggle(mod->getSavedValue<bool>("render_fade_in"));
    toggle->setID("render_fade_in");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Fade Out:", "bigFont.fnt");
    lbl->setPosition(ccp(25, -58));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    fadeOutInput = TextInput::create(50.f, "s", "bigFont.fnt");
    styleInput(fadeOutInput, ccp(100, -58), 0.5f, 90);
    fadeOutInput->setString(Mod::get()->getSavedValue<std::string>("render_fade_out_time").c_str());
    fadeOutInput->setDelegate(this);
    fadeOutInput->setFilter("0123456789.");
    menu->addChild(fadeOutInput);

    toggle = CCMenuItemExt::createTogglerWithStandardSprites(1.f, [this](auto sender) {
        auto* item = static_cast<CCMenuItemToggler*>(sender);
        Mod::get()->setSavedValue(item->getID(), !item->isToggled());
    });
    toggle->setPosition(ccp(130, -58));
    toggle->setScale(0.555);
    toggle->toggle(mod->getSavedValue<bool>("render_fade_out"));
    toggle->setID("render_fade_out");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Hide Endscreen:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, -32));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.325);
    menu->addChild(lbl);

    toggle = CCMenuItemExt::createTogglerWithStandardSprites(1.f, [this](auto sender) {
        auto* item = static_cast<CCMenuItemToggler*>(sender);
        Mod::get()->setSavedValue(item->getID(), !item->isToggled());
    });
    toggle->setPosition(ccp(0, -32));
    toggle->setScale(0.555);
    toggle->toggle(mod->getSavedValue<bool>("render_hide_endscreen"));
    toggle->setID("render_hide_endscreen");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Hide Level Complete:", "bigFont.fnt");
    lbl->setPosition(ccp(-105, -58));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setOpacity(200);
    lbl->setScale(0.25);
    menu->addChild(lbl);

    toggle = CCMenuItemExt::createTogglerWithStandardSprites(1.f, [this](auto sender) {
        auto* item = static_cast<CCMenuItemToggler*>(sender);
        Mod::get()->setSavedValue(item->getID(), !item->isToggled());
    });
    toggle->setPosition(ccp(0, -58));
    toggle->setScale(0.555);
    toggle->toggle(mod->getSavedValue<bool>("render_hide_levelcomplete"));
    toggle->setID("render_hide_levelcomplete");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("SFX Volume", "goldFont.fnt");
    lbl->setScale(0.475f);
    lbl->setPosition({188, 42});
    menu->addChild(lbl);

    sfxSlider = SliderNode::create([](SliderNode*, float) {});
    sfxSlider->setMax(1.f);
    sfxSlider->setPosition({188, 24});
    sfxSlider->setScale(0.545f);
    sfxSlider->setValue(Mod::get()->getSavedValue<double>("render_sfx_volume"));
    menu->addChild(sfxSlider);

    lbl = CCLabelBMFont::create("Music Volume", "goldFont.fnt");
    lbl->setScale(0.475f);
    lbl->setPosition({188, 87});
    menu->addChild(lbl);

    musicSlider = SliderNode::create([](SliderNode*, float) {});
    musicSlider->setMax(1.f);
    musicSlider->setPosition({188, 69});
    musicSlider->setScale(0.545f);
    musicSlider->setValue(Mod::get()->getSavedValue<double>("render_music_volume"));
    menu->addChild(musicSlider);

    sfxSlider->setSlideCallback([this](SliderNode* sender, float value) {
        onSlider(sender, value);
    });
    musicSlider->setSlideCallback([this](SliderNode* sender, float value) {
        onSlider(sender, value);
    });

    ButtonSprite* spr = ButtonSprite::create("OK");
    spr->setScale(0.875);
    CCMenuItemSpriteExtra* btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto) {
        close(nullptr);
    });
    btn->setPosition(ccp(67, -115));
    menu->addChild(btn);

    spr = ButtonSprite::create("Restore Defaults");
    spr->setScale(0.375f);
    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto) {
        onDefaults(nullptr);
    });
    btn->setPosition({211, -118});
    menu->addChild(btn);

#ifndef GEODE_IS_IOS
    if (usingApi) {
        rawInput(argsInput)->m_textLabel->setOpacity(100);
        rawInput(audioArgsInput)->m_textLabel->setOpacity(100);
        rawInput(videoArgsInput)->m_textLabel->setOpacity(100);
        argsInput->setEnabled(false);
        audioArgsInput->setEnabled(false);
        videoArgsInput->setEnabled(false);

        extensionInput->setEnabled(false);
        extensionInput->getInputNode()->m_textLabel->setOpacity(100);
        extensionInput->getBGSprite()->setOpacity(40);

        fadeOutInput->setEnabled(false);
        fadeOutInput->getInputNode()->m_textLabel->setOpacity(100);
        fadeOutInput->getBGSprite()->setOpacity(40);

        fadeInInput->setEnabled(false);
        fadeInInput->getInputNode()->m_textLabel->setOpacity(100);
        fadeInInput->getBGSprite()->setOpacity(40);

        sfxSlider->setEnabled(false);
        musicSlider->setEnabled(false);
        sfxSlider->setOpacity(100);
        musicSlider->setOpacity(100);
    } else {
        setInputEnabled(argsInput, true, rowInputOpacity, 255);
        setInputEnabled(audioArgsInput, true, rowInputOpacity, 255);
        setInputEnabled(videoArgsInput, true, rowInputOpacity, 255);
        setInputEnabled(extensionInput, true, 90, 255);
        setInputEnabled(fadeInInput, true, 90, 255);
        setInputEnabled(fadeOutInput, true, 90, 255);

        sfxSlider->setEnabled(true);
        musicSlider->setEnabled(true);
        sfxSlider->setOpacity(255);
        musicSlider->setOpacity(255);
    }
#endif

    return true;
}

void RenderSettingsLayer::onSlider(SliderNode*, float) {
    Mod::get()->setSavedValue("render_sfx_volume", sfxSlider->getValue());
    Mod::get()->setSavedValue("render_music_volume", musicSlider->getValue());
}

void RenderSettingsLayer::showInfoPopup(CCObject*) {
    FLAlertLayer::create("Record Audio",
                         "Records the game's audio and adds it to the video, "
                         "capturing all song and SFX triggers.",
                         "OK")
        ->show();
}
