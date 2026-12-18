#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

class GeneratorPopup : public geode::Popup {
protected:
    int m_sections = 6;     // Length (number of sections)
    int m_difficulty = 1;   // 0 = Easy, 1 = Normal, 2 = Hard
    int m_speedIndex = 1;   // 0 = 0.5x, 1 = 1x, 2 = 2x, 3 = 3x, 4 = 4x

    CCLabelBMFont* m_lengthLabel = nullptr;
    CCLabelBMFont* m_diffLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;

    bool init() override {
        if (!Popup::init(360.f, 230.f)) return false;

        this->setTitle("AI & Procedural Level Generator");

        // --- 1. LENGTH ROW ---
        auto lenTitle = CCLabelBMFont::create("Sections:", "bigFont.fnt");
        lenTitle->setScale(0.55f);
        lenTitle->setPosition({85.f, 155.f});
        m_mainLayer->addChild(lenTitle);

        m_lengthLabel = CCLabelBMFont::create("6", "goldFont.fnt");
        m_lengthLabel->setScale(0.7f);
        m_lengthLabel->setPosition({220.f, 155.f});
        m_mainLayer->addChild(m_lengthLabel);

        auto lenMinus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"),
            this, menu_selector(GeneratorPopup::onLengthMinus)
        );
        lenMinus->setPosition({175.f, 155.f});
        m_buttonMenu->addChild(lenMinus);

        auto lenPlus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onLengthPlus)
        );
        lenPlus->setPosition({265.f, 155.f});
        m_buttonMenu->addChild(lenPlus);

        // --- 2. DIFFICULTY ROW ---
        auto diffTitle = CCLabelBMFont::create("Difficulty:", "bigFont.fnt");
        diffTitle->setScale(0.55f);
        diffTitle->setPosition({85.f, 115.f});
        m_mainLayer->addChild(diffTitle);

        m_diffLabel = CCLabelBMFont::create("Normal", "goldFont.fnt");
        m_diffLabel->setScale(0.65f);
        m_diffLabel->setPosition({220.f, 115.f});
        m_mainLayer->addChild(m_diffLabel);

        auto diffBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onCycleDifficulty)
        );
        diffBtn->setPosition({285.f, 115.f});
        m_buttonMenu->addChild(diffBtn);

        // --- 3. SPEED ROW ---
        auto speedTitle = CCLabelBMFont::create("Base Speed:", "bigFont.fnt");
        speedTitle->setScale(0.55f);
        speedTitle->setPosition({85.f, 75.f});
        m_mainLayer->addChild(speedTitle);

        m_speedLabel = CCLabelBMFont::create("1x", "goldFont.fnt");
        m_speedLabel->setScale(0.7f);
        m_speedLabel->setPosition({220.f, 75.f});
        m_mainLayer->addChild(m_speedLabel);

        auto speedBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onCycleSpeed)
        );
        speedBtn->setPosition({285.f, 75.f});
        m_buttonMenu->addChild(speedBtn);

        // --- GENERATE BUTTON ---
        auto genSpr = ButtonSprite::create("Generate!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto genBtn = CCMenuItemSpriteExtra::create(
            genSpr, this, menu_selector(GeneratorPopup::onGenerate)
        );
        genBtn->setPosition({180.f, 30.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    void onLengthMinus(CCObject*) {
        if (m_sections > 2) m_sections -= 2;
        m_lengthLabel->setString(std::to_string(m_sections).c_str());
    }

    void onLengthPlus(CCObject*) {
        if (m_sections < 30) m_sections += 2;
        m_lengthLabel->setString(std::to_string(m_sections).c_str());
    }

    void onCycleDifficulty(CCObject*) {
        m_difficulty = (m_difficulty + 1) % 3;
        const char* names[] = {"Easy", "Normal", "Hard"};
        m_diffLabel->setString(names[m_difficulty]);
    }

    void onCycleSpeed(CCObject*) {
        m_speedIndex = (m_speedIndex + 1) % 5;
        const char* speeds[] = {"0.5x", "1x", "2x", "3x", "4x"};
        m_speedLabel->setString(speeds[m_speedIndex]);
    }

    void addObj(std::string& levelStr, int id, float x, float y, float rot = 0.f) {
        levelStr += fmt::format("1,{},2,{},3,{},6,{};", id, x, y, rot);
    }

    void onGenerate(CCObject*) {
        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui) return;

        std::string songFile = editor->m_level->getAudioFileName();
        std::size_t songSeed = std::hash<std::string>{}(songFile);
        std::mt19937 rng(static_cast<unsigned int>(songSeed + std::rand()));

        // Speed Portal IDs: 0.5x (200), 1x (201), 2x (202), 3x (203), 4x (1334)
        int speedPortals[] = {200, 201, 202, 203, 1334};
        int chosenSpeedID = speedPortals[m_speedIndex];

        std::string generatedObjects = "";
        float currentX = 300.f;
        float groundY = 15.f;

        // Place initial speed portal
        addObj(generatedObjects, chosenSpeedID, currentX - 60.f, groundY + 60.f);

        // Adjust corridor tightness & spike density by difficulty
        float ceilingOffset = (m_difficulty == 0) ? 240.f : (m_difficulty == 1 ? 210.f : 180.f);
        int spikeInterval = (m_difficulty == 0) ? 6 : (m_difficulty == 1 ? 4 : 3);

        for (int section = 0; section < m_sections; ++section) {
            int mode = rng() % 3;

            if (mode == 0) {
                // CUBE
                addObj(generatedObjects, 12, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    if (step > 1 && step % spikeInterval == 0) {
                        addObj(generatedObjects, 8, currentX, groundY + 30.f);
                        if (m_difficulty == 2) {
                            addObj(generatedObjects, 36, currentX, groundY + 80.f); // Extra orb in Hard
                        }
                    }
                    currentX += 30.f;
                }
            } else if (mode == 1) {
                // SHIP
                addObj(generatedObjects, 13, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    addObj(generatedObjects, 1, currentX, groundY + ceilingOffset);
                    if (step > 1 && step % spikeInterval == 0) {
                        addObj(generatedObjects, 8, currentX, groundY + 30.f);
                    }
                    currentX += 30.f;
                }
            } else {
                // WAVE
                addObj(generatedObjects, 660, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    float waveShift = (step % 4 < 2) ? 30.f : 0.f;
                    addObj(generatedObjects, 1, currentX, groundY + waveShift);
                    addObj(generatedObjects, 1, currentX, groundY + ceilingOffset - 30.f + waveShift);
                    currentX += 30.f;
                }
            }
            currentX += 60.f;
        }

        editor->createObjectsFromString(generatedObjects.c_str(), true, true);
        ui->updateButtons();
        this->onClose(nullptr);
    }

public:
    static GeneratorPopup* create() {
        auto ret = new GeneratorPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(MyEditorTool, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        auto myButton = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png"),
            this,
            menu_selector(MyEditorTool::onMyToolButton)
        );

        auto menu = CCMenu::create();
        menu->addChild(myButton);
        menu->setPosition({50.f, 150.f});
        this->addChild(menu);

        return true;
    }

    void onMyToolButton(CCObject*) {
        GeneratorPopup::create()->show();
    }
};
