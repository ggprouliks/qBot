#include "clickbot_layer.hpp"

void ClickbotLayer::updateLabels() {
    auto& g = Global::get();

    for (size_t i = 0; i < buttonNames.size(); i++) {
        matjson::Value data = g.mod->getSavedValue<matjson::Value>(buttonNames[i]);

        ClickSetting settings = matjson::Serialize<ClickSetting>::from_json(data);

        std::string filename = settings.path.filename().string();

        if (!std::filesystem::exists(settings.path))
            filename = "N/A";

        labels[i]->setString(filename.c_str());
        labels[i]->limitLabelWidth(72.f, 1.f, 0.01f);
        labels[i]->updateLabel();
    }
}

bool ClickbotLayer::init() {
    if (!Popup::init(432, 250, Utils::getTexture().c_str()))
        return false;
    setTitle("ClickBot");
    m_title->setPositionY(m_title->getPositionY() + 5);

    cocos2d::CCPoint offset =
        (CCDirector::sharedDirector()->getWinSize() - m_mainLayer->getContentSize()) / 2;
    m_mainLayer->setPosition(m_mainLayer->getPosition() - offset);
    m_closeBtn->setPosition(m_closeBtn->getPosition() + offset);
    m_bgSprite->setPosition(m_bgSprite->getPosition() + offset);
    m_title->setPosition(m_title->getPosition() + offset);

    Utils::setBackgroundColor(m_bgSprite);

    CCMenu* menu = CCMenu::create();
    m_mainLayer->addChild(menu);

    NineSlice* bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-79, -10));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({245, 203});
    menu->addChild(bg);

    CCLabelBMFont* lbl = CCLabelBMFont::create("Clicks", "goldFont.fnt");
    lbl->setPosition(ccp(-80, 78));
    lbl->setScale(0.625);
    menu->addChild(lbl);

    lbl = CCLabelBMFont::create("Hold Click", "bigFont.fnt");
    lbl->setPosition(ccp(-142, 57));
    lbl->setScale(0.35);
    menu->addChild(lbl);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setScale(0.375);
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-150, 35));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("easter egg", "chatFont.fnt");
    lbl->setPosition(ccp(-150, 35));
    menu->addChild(lbl);
    labels.push_back(lbl);

    CCSprite* spr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
    spr->setScale(0.375f);

    CCMenuItemSpriteExtra* btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto sender) {
        openClickSettings(sender);
    });
    btn->setPosition(ccp(-94, 35));
    btn->setID("hold_click");
    menu->addChild(btn);

    lbl = CCLabelBMFont::create("Release Click", "bigFont.fnt");
    lbl->setPosition(ccp(-21, 57));
    lbl->setScale(0.35);
    menu->addChild(lbl);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setScale(0.375);
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-29, 35));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("easter egg", "chatFont.fnt");
    lbl->setPosition(ccp(-29, 35));
    lbl->setScale(0.425);
    menu->addChild(lbl);
    labels.push_back(lbl);

    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto sender) {
        openClickSettings(sender);
    });
    btn->setPosition(ccp(27, 35));
    btn->setID("release_click");
    menu->addChild(btn);

    lbl = CCLabelBMFont::create("Hold Left", "bigFont.fnt");
    lbl->setPosition(ccp(-142, 0));
    lbl->setScale(0.35);
    menu->addChild(lbl);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setScale(0.375);
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-150, -22));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("easter egg", "chatFont.fnt");
    lbl->setPosition(ccp(-150, -22));
    lbl->setScale(0.425);
    menu->addChild(lbl);
    labels.push_back(lbl);

    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto sender) {
        openClickSettings(sender);
    });
    btn->setPosition(ccp(-94, -22));
    btn->setID("hold_left");
    menu->addChild(btn);

    lbl = CCLabelBMFont::create("Release Left", "bigFont.fnt");
    lbl->setPosition(ccp(-21, -0));
    lbl->setScale(0.35);
    menu->addChild(lbl);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setScale(0.375);
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-29, -22));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("easter egg", "chatFont.fnt");
    lbl->setPosition(ccp(-29, -22));
    lbl->setScale(0.425);
    menu->addChild(lbl);
    labels.push_back(lbl);

    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto sender) {
        openClickSettings(sender);
    });
    btn->setPosition(ccp(27, -22));
    btn->setID("release_left");
    menu->addChild(btn);

    lbl = CCLabelBMFont::create("Hold Right", "bigFont.fnt");
    lbl->setPosition(ccp(-142, -57));
    lbl->setScale(0.35);
    menu->addChild(lbl);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setScale(0.375);
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-150, -79));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("easter egg", "chatFont.fnt");
    lbl->setPosition(ccp(-150, -79));
    lbl->setScale(0.425);
    menu->addChild(lbl);
    labels.push_back(lbl);

    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto sender) {
        openClickSettings(sender);
    });
    btn->setPosition(ccp(-94, -79));
    btn->setID("hold_right");
    menu->addChild(btn);

    lbl = CCLabelBMFont::create("Release Right", "bigFont.fnt");
    lbl->setPosition(ccp(-21, -57));
    lbl->setScale(0.35);
    menu->addChild(lbl);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setScale(0.375);
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(-29, -79));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("easter egg", "chatFont.fnt");
    lbl->setPosition(ccp(-29, -79));
    lbl->setScale(0.425);
    menu->addChild(lbl);
    labels.push_back(lbl);

    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto sender) {
        openClickSettings(sender);
    });
    btn->setPosition(ccp(27, -79));
    btn->setID("release_right");
    menu->addChild(btn);

    bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setColor({0, 0, 0});
    bg->setOpacity(78);
    bg->setPosition(ccp(128, -10));
    bg->setAnchorPoint({0.5, 0.5});
    bg->setContentSize({148, 203});
    menu->addChild(bg);

    lbl = CCLabelBMFont::create("Settings", "goldFont.fnt");
    lbl->setPosition(ccp(128, 78));
    lbl->setScale(0.625);
    menu->addChild(lbl);

    int volume = Mod::get()->getSavedValue<int64_t>("clickbot_volume");

    volumeSlider = SliderNode::create([](SliderNode*, float) {});
    volumeSlider->setMax(1.f);
    volumeSlider->setPosition(ccp(128, 49));
    volumeSlider->setScale(0.52f);
    volumeSlider->setValue(volume / 300.f);
    menu->addChild(volumeSlider);

    volumeLabel = CCLabelBMFont::create(("Master Volume (" + std::to_string(volume) + "%)").c_str(),
                                        "goldFont.fnt");
    volumeLabel->setPosition(ccp(128, 35));
    volumeLabel->setScale(0.35f);
    menu->addChild(volumeLabel);
    volumeSlider->setSlideCallback([this](SliderNode* sender, float value) {
        updateVolume(sender, value);
    });

    float pitch = Mod::get()->getSavedValue<float>("clickbot_pitch");

    pitchSlider = SliderNode::create([](SliderNode*, float) {});
    pitchSlider->setMax(1.f);
    pitchSlider->setPosition(ccp(128, 7));
    pitchSlider->setScale(0.52f);
    pitchSlider->setValue(pitch / 3.f);
    menu->addChild(pitchSlider);

    pitchLabel =
        CCLabelBMFont::create(("Master Pitch (" + fmt::format("{:.1f}", pitch) + ")").c_str(),
                              "goldFont.fnt");
    pitchLabel->setPosition(ccp(128, -7));
    pitchLabel->setScale(0.35f);
    menu->addChild(pitchLabel);
    pitchSlider->setSlideCallback([this](SliderNode* sender, float value) {
        updatePitch(sender, value);
    });

    CCMenuItemToggler* toggle =
        CCMenuItemExt::createTogglerWithStandardSprites(1.f, [](auto sender) {
            auto* item = static_cast<CCMenuItemToggler*>(sender);
            bool value = !item->isToggled();
            Mod::get()->setSavedValue(item->getID(), value);
            auto& g = Global::get();
            if (item->getID() == "clickbot_playing_only")
                g.clickbotOnlyPlaying = value;
            if (item->getID() == "clickbot_holding_only")
                g.clickbotOnlyHolding = value;
            Clickbot::updateSounds();
        });
    toggle->setScale(0.55f);
    toggle->setPosition(ccp(73, -40));
    toggle->toggle(Mod::get()->getSavedValue<bool>("clickbot_playing_only"));
    toggle->setID("clickbot_playing_only");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Playing Macro Only", "bigFont.fnt");
    lbl->setPosition(ccp(88, -40));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setScale(0.3f);
    menu->addChild(lbl);

    toggle = CCMenuItemExt::createTogglerWithStandardSprites(1.f, [](auto sender) {
        auto* item = static_cast<CCMenuItemToggler*>(sender);
        bool value = !item->isToggled();
        Mod::get()->setSavedValue(item->getID(), value);
        auto& g = Global::get();
        if (item->getID() == "clickbot_playing_only")
            g.clickbotOnlyPlaying = value;
        if (item->getID() == "clickbot_holding_only")
            g.clickbotOnlyHolding = value;
        Clickbot::updateSounds();
    });
    toggle->setScale(0.55f);
    toggle->setPosition(ccp(73, -70));
    toggle->toggle(Mod::get()->getSavedValue<bool>("clickbot_holding_only"));
    toggle->setID("clickbot_holding_only");
    menu->addChild(toggle);

    lbl = CCLabelBMFont::create("Hold Only", "bigFont.fnt");
    lbl->setPosition(ccp(88, -70));
    lbl->setAnchorPoint({0, 0.5});
    lbl->setScale(0.3f);
    menu->addChild(lbl);

    updateLabels();

    return true;
}

ClickSettingsLayer* ClickSettingsLayer::create(std::string button, geode::Popup* layer) {
    ClickSettingsLayer* ret = new ClickSettingsLayer();
    if (ret->init(button, layer)) {
        ret->autorelease();
        return ret;
    }

    delete ret;
    return nullptr;
}

bool ClickSettingsLayer::init(std::string button, geode::Popup* layer) {
    if (!Popup::init(250, 173, Utils::getTexture().c_str()))
        return false;
    cocos2d::CCPoint offset =
        (CCDirector::sharedDirector()->getWinSize() - m_mainLayer->getContentSize()) / 2;
    m_mainLayer->setPosition(m_mainLayer->getPosition() - offset);
    m_closeBtn->setPosition(m_closeBtn->getPosition() + offset);
    m_bgSprite->setPosition(m_bgSprite->getPosition() + offset);

    Utils::setBackgroundColor(m_bgSprite);

    CCMenu* menu = CCMenu::create();
    m_mainLayer->addChild(menu);

    this->button = button;
    this->clickbotLayer = layer;

    matjson::Value data = Mod::get()->getSavedValue<matjson::Value>(button);
    settings = matjson::Serialize<ClickSetting>::from_json(data);
    std::string filename = settings.path.filename().string();

    if (!std::filesystem::exists(settings.path))
        filename = "N/A";

    NineSlice* bg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    bg->setColor({0, 0, 0});
    bg->setScale(0.6f);
    bg->setOpacity(88);
    bg->setPosition(ccp(-37.5, 52));
    bg->setContentSize({230, 55});
    menu->addChild(bg);

    filenameLabel = CCLabelBMFont::create(filename.c_str(), "chatFont.fnt");
    filenameLabel->setPosition(ccp(-37.5, 52));
    filenameLabel->limitLabelWidth(125.f, 0.675f, 0.01f);
    filenameLabel->updateLabel();
    menu->addChild(filenameLabel);

    ButtonSprite* spr = ButtonSprite::create("Select");
    spr->setScale(0.6f);

    CCMenuItemSpriteExtra* btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto) {
        onSelectFile(nullptr);
    });
    btn->setPosition(ccp(77, 52));
    menu->addChild(btn);

    volumeSlider = SliderNode::create([](SliderNode*, float) {});
    volumeSlider->setMax(1.f);
    volumeSlider->setPosition(ccp(-42, 7));
    volumeSlider->setScale(0.64f);
    volumeSlider->setValue(settings.volume / 300.f);
    menu->addChild(volumeSlider);

    volumeLabel = CCLabelBMFont::create(
        ("Volume (" + std::to_string(settings.volume) + "%)").c_str(), "goldFont.fnt");
    volumeLabel->setPosition(ccp(-42, -9));
    volumeLabel->setScale(0.45f);
    menu->addChild(volumeLabel);
    volumeSlider->setSlideCallback([this](SliderNode* sender, float value) {
        updateVolume(sender, value);
    });

    pitchSlider = SliderNode::create([](SliderNode*, float) {});
    pitchSlider->setMax(1.f);
    pitchSlider->setPosition(ccp(-42, -40));
    pitchSlider->setScale(0.64f);
    pitchSlider->setValue(settings.pitch / 3.f);
    menu->addChild(pitchSlider);

    pitchLabel = CCLabelBMFont::create(
        ("Pitch (" + fmt::format("{:.1f}", settings.pitch) + ")").c_str(), "goldFont.fnt");
    pitchLabel->setPosition(ccp(-42, -56));
    pitchLabel->setScale(0.45f);
    menu->addChild(pitchLabel);
    pitchSlider->setSlideCallback([this](SliderNode* sender, float value) {
        updatePitch(sender, value);
    });

    disableToggle = CCMenuItemExt::createTogglerWithStandardSprites(1.f, [this](auto) {
        onDisable(disableToggle);
    });
    disableToggle->setScale(0.7f);
    disableToggle->setPosition(ccp(76, -9));
    disableToggle->toggle(settings.disabled);
    menu->addChild(disableToggle);

    CCLabelBMFont* lbl = CCLabelBMFont::create("Disable", "bigFont.fnt");
    lbl->setPosition(ccp(76, -32));
    lbl->setScale(0.45f);
    menu->addChild(lbl);

    spr = ButtonSprite::create("Restore");
    spr->setScale(0.425f);
    btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto) {
        onRestore(nullptr);
    });
    btn->setPosition({89, -69});
    menu->addChild(btn);

    return true;
}

void ClickSettingsLayer::onSelectFile(CCObject*) {
    if (isPickingFile)
        return;

    file::FilePickOptions::Filter textFilter;
    textFilter.description = "Macro Files";
    textFilter.files = {"*.mp3", "*.ogg"};

    file::FilePickOptions fileOptions;
    fileOptions.filters.push_back(textFilter);

    auto weakThis = geode::WeakRef(this);
    isPickingFile = true;

    m_pickTask.spawn(
        file::pick(file::PickMode::OpenFile, {Mod::get()->getResourcesDir(), {textFilter}}),
        [weakThis](auto res) {
            auto self = weakThis.lock();
            if (!self)
                return;

            self->isPickingFile = false;

            if (!res.isOk())
                return;

            auto pathOpt = res.unwrap();
            if (!pathOpt)
                return;

            std::filesystem::path path = pathOpt.value();

            self->filenameLabel->setString(path.filename().string().c_str());
            self->settings.path = path;
            self->saveSettings();

            if (auto layer = static_cast<ClickbotLayer*>(self->clickbotLayer)) {
                layer->updateLabels();
            }
        });
}

void ClickSettingsLayer::onRestore(CCObject*) {
    pitchSlider->setValue(0.33333333f);
    volumeSlider->setValue(0.33333333f);

    disableToggle->toggle(false);

    settings.disabled = false;

    std::filesystem::path path =
        Mod::get()->getResourcesDir() / fmt::format("default_{}.mp3", button);

    filenameLabel->setString(path.filename().string().c_str());

    settings.path = path;
    saveSettings();

    static_cast<ClickbotLayer*>(clickbotLayer)->updateLabels();
}
