#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

class GeneratorPopup : public geode::Popup {
protected:
    int m_sections = 8;
    int m_difficulty = 2;
    int m_speedIndex = 1;

    CCLabelBMFont* m_lengthLabel = nullptr;
    CCLabelBMFont* m_diffLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;

    const std::vector<std::string> m_difficulties = {
        "Auto (1*)", "Easy (2*)", "Normal (3*)", "Hard (4-5*)",
        "Harder (6-7*)", "Insane (8-9*)", "Easy Demon", "Medium Demon",
        "Hard Demon", "Insane Demon", "Extreme Demon",
        "Custom: Flow Sync", "Custom: Memory Maze",
        "Custom: Wave Spam", "Custom: Impossible"
    };

    bool init() override {
        if (!Popup::init(380.f, 240.f)) return false;
        this->setTitle("AI & Procedural Level Generator");

        auto lenTitle = CCLabelBMFont::create("Sections:", "bigFont.fnt");
        lenTitle->setScale(0.55f);
        lenTitle->setPosition({85.f, 165.f});
        m_mainLayer->addChild(lenTitle);

        m_lengthLabel = CCLabelBMFont::create("8", "goldFont.fnt");
        m_lengthLabel->setScale(0.7f);
        m_lengthLabel->setPosition({235.f, 165.f});
        m_mainLayer->addChild(m_lengthLabel);

        auto lenMinus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"),
            this, menu_selector(GeneratorPopup::onLengthMinus)
        );
        lenMinus->setPosition({185.f, 165.f});
        m_buttonMenu->addChild(lenMinus);

        auto lenPlus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onLengthPlus)
        );
        lenPlus->setPosition({285.f, 165.f});
        m_buttonMenu->addChild(lenPlus);

        auto diffTitle = CCLabelBMFont::create("Difficulty:", "bigFont.fnt");
        diffTitle->setScale(0.55f);
        diffTitle->setPosition({85.f, 120.f});
        m_mainLayer->addChild(diffTitle);

        m_diffLabel = CCLabelBMFont::create(m_difficulties[m_difficulty].c_str(), "goldFont.fnt");
        m_diffLabel->setScale(0.55f);
        m_diffLabel->setPosition({245.f, 120.f});
        m_mainLayer->addChild(m_diffLabel);

        auto diffPrev = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"),
            this, menu_selector(GeneratorPopup::onPrevDifficulty)
        );
        diffPrev->setPosition({160.f, 120.f});
        m_buttonMenu->addChild(diffPrev);

        auto diffNext = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onNextDifficulty)
        );
        diffNext->setPosition({330.f, 120.f});
        m_buttonMenu->addChild(diffNext);

        auto speedTitle = CCLabelBMFont::create("Base Speed:", "bigFont.fnt");
        speedTitle->setScale(0.55f);
        speedTitle->setPosition({85.f, 75.f});
        m_mainLayer->addChild(speedTitle);

        m_speedLabel = CCLabelBMFont::create("1x", "goldFont.fnt");
        m_speedLabel->setScale(0.7f);
        m_speedLabel->setPosition({235.f, 75.f});
        m_mainLayer->addChild(m_speedLabel);

        auto speedBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onCycleSpeed)
        );
        speedBtn->setPosition({285.f, 75.f});
        m_buttonMenu->addChild(speedBtn);

        auto genSpr = ButtonSprite::create("Generate!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto genBtn = CCMenuItemSpriteExtra::create(
            genSpr, this, menu_selector(GeneratorPopup::onGenerate)
        );
        genBtn->setPosition({190.f, 30.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    void onLengthMinus(CCObject*) {
        if (m_sections > 2) m_sections -= 2;
        m_lengthLabel->setString(std::to_string(m_sections).c_str());
    }

    void onLengthPlus(CCObject*) {
        if (m_sections < 40) m_sections += 2;
        m_lengthLabel->setString(std::to_string(m_sections).c_str());
    }

    void onPrevDifficulty(CCObject*) {
        int count = static_cast<int>(m_difficulties.size());
        m_difficulty = (m_difficulty - 1 + count) % count;
        m_diffLabel->setString(m_difficulties[m_difficulty].c_str());
    }

    void onNextDifficulty(CCObject*) {
        int count = static_cast<int>(m_difficulties.size());
        m_difficulty = (m_difficulty + 1) % count;
        m_diffLabel->setString(m_difficulties[m_difficulty].c_str());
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

        int speedPortals[] = {200, 201, 202, 203, 1334};
        std::string generatedObjects = "";
        float currentX = 300.f;
        float groundY = 15.f;

        addObj(generatedObjects, speedPortals[m_speedIndex], currentX - 60.f, groundY + 60.f);

        bool isAuto = (m_difficulty == 0);
        bool isDemon = (m_difficulty >= 6 && m_difficulty <= 10);
        bool isFlowSync = (m_difficulty == 11);
        bool isMemory = (m_difficulty == 12);
        bool isWaveSpam = (m_difficulty == 13);
        bool isImpossible = (m_difficulty == 14);

        float ceilingOffset = 240.f;
        if (m_difficulty >= 3 && m_difficulty <= 5) ceilingOffset = 210.f;
        else if (isDemon) ceilingOffset = 180.f - (m_difficulty - 6) * 8.f;
        else if (isWaveSpam || isImpossible) ceilingOffset = 135.f;

        int spikeInterval = 6;
        if (m_difficulty >= 3 && m_difficulty <= 5) spikeInterval = 4;
        else if (isDemon || isFlowSync) spikeInterval = 3;
        else if (isImpossible) spikeInterval = 2;

        for (int section = 0; section < m_sections; ++section) {
            int mode = isWaveSpam ? 4 : static_cast<int>(rng() % 8);

            if ((isDemon || isFlowSync || isImpossible) && section > 0 && section % 2 == 0) {
                addObj(generatedObjects, speedPortals[2 + (rng() % 3)], currentX - 30.f, groundY + 90.f);
            }

            if (mode == 0) {
                addObj(generatedObjects, 12, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    if (isAuto && step % 4 == 2) addObj(generatedObjects, 35, currentX, groundY + 20.f);
                    else if (!isAuto && step > 1 && step % spikeInterval == 0) {
                        addObj(generatedObjects, 8, currentX, groundY + 30.f);
                        if (isDemon || isFlowSync || isImpossible) addObj(generatedObjects, 36, currentX, groundY + 80.f);
                    }
                    currentX += 30.f;
                }
            } else if (mode == 1) {
                addObj(generatedObjects, 13, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    addObj(generatedObjects, 1, currentX, groundY + ceilingOffset);
                    if (!isAuto && step > 1 && step % spikeInterval == 0) {
                        addObj(generatedObjects, 8, currentX, groundY + 30.f);
                        if (isDemon || isImpossible) addObj(generatedObjects, 8, currentX, groundY + ceilingOffset - 30.f, 180.f);
                    }
                    currentX += 30.f;
                }
            } else if (mode == 2) {
                addObj(generatedObjects, 47, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    addObj(generatedObjects, 1, currentX, groundY + 150.f);
                    if (!isAuto && step % spikeInterval == 2) {
                        bool onFloor = (step / spikeInterval) % 2 == 0;
                        addObj(generatedObjects, 8, currentX, onFloor ? groundY + 30.f : groundY + 120.f, onFloor ? 0.f : 180.f);
                        if (isMemory) addObj(generatedObjects, 84, currentX + 15.f, groundY + 75.f);
                    }
                    currentX += 30.f;
                }
            } else if (mode == 3) {
                addObj(generatedObjects, 111, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    addObj(generatedObjects, 1, currentX, groundY + ceilingOffset);
                    if (!isAuto && step > 1 && step % spikeInterval == 0) {
                        addObj(generatedObjects, 1, currentX, groundY + 30.f);
                        addObj(generatedObjects, 8, currentX, groundY + 60.f);
                    }
                    currentX += 30.f;
                }
            } else if (mode == 4) {
                addObj(generatedObjects, 660, currentX, groundY + 60.f);
                for (int step = 0; step < 12; ++step) {
                    float waveShift = (step % 4 < 2) ? 30.f : 0.f;
                    addObj(generatedObjects, 1, currentX, groundY + waveShift);
                    addObj(generatedObjects, 1, currentX, groundY + ceilingOffset - 30.f + waveShift);
                    if (isImpossible && step % 3 == 1) addObj(generatedObjects, 8, currentX, groundY + 30.f + waveShift);
                    currentX += 30.f;
                }
            } else if (mode == 5) {
                addObj(generatedObjects, 745, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    if (isAuto && step == 4) addObj(generatedObjects, 140, currentX, groundY + 20.f);
                    else if (!isAuto && step == 4) {
                        addObj(generatedObjects, 1, currentX, groundY + 30.f);
                        addObj(generatedObjects, 1, currentX, groundY + 60.f);
                        if (isDemon || isImpossible) addObj(generatedObjects, 8, currentX, groundY + 90.f);
                    }
                    currentX += 30.f;
                }
            } else if (mode == 6) {
                addObj(generatedObjects, 1331, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    addObj(generatedObjects, 1, currentX, groundY + 180.f);
                    if (!isAuto && step > 1 && step % spikeInterval == 0) {
                        bool bottom = (step % 2 == 0);
                        addObj(generatedObjects, 8, currentX, bottom ? groundY + 30.f : groundY + 150.f, bottom ? 0.f : 180.f);
                    }
                    currentX += 30.f;
                }
            } else {
                addObj(generatedObjects, 1933, currentX, groundY + 60.f);
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);
                    addObj(generatedObjects, 1, currentX, groundY + ceilingOffset);
                    if (!isAuto && step % spikeInterval == 2) {
                        addObj(generatedObjects, 1022, currentX, groundY + (ceilingOffset / 2.f));
                    }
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
        if (!EditorUI::init(editorLayer)) return false;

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
