#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/base64.hpp>
#include <cmath>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

class GeneratorPopup : public geode::Popup {
protected:
    int m_sections = 10;
    int m_difficulty = 2;
    int m_speedIndex = 1;
    int m_bpm = 128;

    CCLabelBMFont* m_lengthLabel = nullptr;
    CCLabelBMFont* m_diffLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLabelBMFont* m_bpmLabel = nullptr;

    const std::vector<std::string> m_difficulties = {
        "Auto (1*)", "Easy (2*)", "Normal (3*)", "Hard (4-5*)",
        "Harder (6-7*)", "Insane (8-9*)", "Easy Demon", "Medium Demon",
        "Hard Demon", "Insane Demon", "Extreme Demon",
        "Custom: Flow Sync", "Custom: Memory Maze",
        "Custom: Wave Spam", "Custom: Impossible"
    };

    int detectSongBPM() {
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_level) return 128;

        auto fmod = FMODAudioEngine::sharedEngine();
        float songLenMs = fmod->getMusicTimeMS(0);
        std::string songFile = editor->m_level->getAudioFileName();

        if (songFile.find("StereoMadness") != std::string::npos) return 160;
        if (songFile.find("BackOnTrack") != std::string::npos) return 142;
        if (songFile.find("Polargeist") != std::string::npos) return 138;
        if (songFile.find("DryOut") != std::string::npos) return 140;
        if (songFile.find("BaseAfterBase") != std::string::npos) return 135;
        if (songFile.find("CantLetGo") != std::string::npos) return 140;
        if (songFile.find("Jumper") != std::string::npos) return 145;
        if (songFile.find("TimeMachine") != std::string::npos) return 143;
        if (songFile.find("Cycles") != std::string::npos) return 130;
        if (songFile.find("xStep") != std::string::npos) return 140;
        if (songFile.find("Clutterfunk") != std::string::npos) return 140;
        if (songFile.find("TheoryOfEverything") != std::string::npos) return 138;
        if (songFile.find("Electroman") != std::string::npos) return 140;
        if (songFile.find("Clubstep") != std::string::npos) return 128;
        if (songFile.find("Electrodynamix") != std::string::npos) return 140;
        if (songFile.find("HexagonForce") != std::string::npos) return 140;
        if (songFile.find("BlastProcessing") != std::string::npos) return 140;
        if (songFile.find("Deadlocked") != std::string::npos) return 137;
        if (songFile.find("Fingerdash") != std::string::npos) return 130;
        if (songFile.find("Dash") != std::string::npos) return 128;

        std::size_t h = std::hash<std::string>{}(songFile) + static_cast<std::size_t>(songLenMs);
        return 110 + static_cast<int>(h % 66);
    }

    std::string generateHumanLevelName(std::mt19937& rng) {
        std::vector<std::string> prefixes = {
            "Neon", "Solar", "Cyber", "Astral", "Velvet", "Crimson", "Lunar",
            "Hyper", "Phantom", "Electric", "Midnight", "Crystal", "Sonic",
            "Cobalt", "Aether", "Silent", "Golden", "Vortex", "Apex", "Nova"
        };
        std::vector<std::string> suffixes = {
            "Horizon", "Overdrive", "Pulse", "Mirage", "Odyssey", "Echoes",
            "Rift", "Catalyst", "Genesis", "Abyss", "Circuit", "Skyline",
            "Zenith", "Tempest", "Drifter", "Core", "Syndrome", "Realm"
        };
        if (m_difficulty == 14) return "Silent " + suffixes[rng() % suffixes.size()] + " Infinity";
        if (m_difficulty == 13) return prefixes[rng() % prefixes.size()] + " Circles";
        return prefixes[rng() % prefixes.size()] + " " + suffixes[rng() % suffixes.size()];
    }

    std::string generateHumanDescription(const std::string& levelName, std::mt19937& rng) {
        std::vector<std::string> templates = {
            "Synced to {} BPM! Built with fast transitions, orbs, and portals. GLHF!",
            "Welcome to {}! Watch out for the duals and gravity flips on the drop.",
            "Full beat-synced {} layout featuring all 8 gamemodes. Enjoy the flow!",
            "Took a lot of tuning to sync every click to {} BPM. Good luck!",
            "High-energy gameplay through {} with speed changes and tight timings!"
        };
        std::string chosen = templates[rng() % templates.size()];
        if (chosen.find("BPM") != std::string::npos) {
            return fmt::format(fmt::runtime(chosen), m_bpm);
        }
        return fmt::format(fmt::runtime(chosen), levelName);
    }

    bool init() override {
        if (!Popup::init(390.f, 265.f)) return false;
        this->setTitle("AI Gameplay & Layout Generator");

        m_bpm = detectSongBPM();

        auto bpmTitle = CCLabelBMFont::create("Song BPM:", "bigFont.fnt");
        bpmTitle->setScale(0.52f);
        bpmTitle->setPosition({85.f, 195.f});
        m_mainLayer->addChild(bpmTitle);

        m_bpmLabel = CCLabelBMFont::create(fmt::format("{} BPM", m_bpm).c_str(), "goldFont.fnt");
        m_bpmLabel->setScale(0.62f);
        m_bpmLabel->setPosition({245.f, 195.f});
        m_mainLayer->addChild(m_bpmLabel);

        auto bpmMinus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"),
            this, menu_selector(GeneratorPopup::onBpmMinus)
        );
        bpmMinus->setPosition({175.f, 195.f});
        m_buttonMenu->addChild(bpmMinus);

        auto bpmPlus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onBpmPlus)
        );
        bpmPlus->setPosition({315.f, 195.f});
        m_buttonMenu->addChild(bpmPlus);

        auto lenTitle = CCLabelBMFont::create("Sections:", "bigFont.fnt");
        lenTitle->setScale(0.52f);
        lenTitle->setPosition({85.f, 155.f});
        m_mainLayer->addChild(lenTitle);

        m_lengthLabel = CCLabelBMFont::create("10", "goldFont.fnt");
        m_lengthLabel->setScale(0.65f);
        m_lengthLabel->setPosition({245.f, 155.f});
        m_mainLayer->addChild(m_lengthLabel);

        auto lenMinus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"),
            this, menu_selector(GeneratorPopup::onLengthMinus)
        );
        lenMinus->setPosition({185.f, 155.f});
        m_buttonMenu->addChild(lenMinus);

        auto lenPlus = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onLengthPlus)
        );
        lenPlus->setPosition({305.f, 155.f});
        m_buttonMenu->addChild(lenPlus);

        auto diffTitle = CCLabelBMFont::create("Difficulty:", "bigFont.fnt");
        diffTitle->setScale(0.52f);
        diffTitle->setPosition({85.f, 115.f});
        m_mainLayer->addChild(diffTitle);

        m_diffLabel = CCLabelBMFont::create(m_difficulties[m_difficulty].c_str(), "goldFont.fnt");
        m_diffLabel->setScale(0.52f);
        m_diffLabel->setPosition({250.f, 115.f});
        m_mainLayer->addChild(m_diffLabel);

        auto diffPrev = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"),
            this, menu_selector(GeneratorPopup::onPrevDifficulty)
        );
        diffPrev->setPosition({160.f, 115.f});
        m_buttonMenu->addChild(diffPrev);

        auto diffNext = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onNextDifficulty)
        );
        diffNext->setPosition({340.f, 115.f});
        m_buttonMenu->addChild(diffNext);

        auto speedTitle = CCLabelBMFont::create("Start Speed:", "bigFont.fnt");
        speedTitle->setScale(0.52f);
        speedTitle->setPosition({85.f, 75.f});
        m_mainLayer->addChild(speedTitle);

        m_speedLabel = CCLabelBMFont::create("1x", "goldFont.fnt");
        m_speedLabel->setScale(0.65f);
        m_speedLabel->setPosition({245.f, 75.f});
        m_mainLayer->addChild(m_speedLabel);

        auto speedBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"),
            this, menu_selector(GeneratorPopup::onCycleSpeed)
        );
        speedBtn->setPosition({305.f, 75.f});
        m_buttonMenu->addChild(speedBtn);

        auto genSpr = ButtonSprite::create("Build Gameplay!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto genBtn = CCMenuItemSpriteExtra::create(
            genSpr, this, menu_selector(GeneratorPopup::onGenerate)
        );
        genBtn->setPosition({195.f, 30.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    void onBpmMinus(CCObject*) {
        if (m_bpm > 60) m_bpm -= 2;
        m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str());
    }

    void onBpmPlus(CCObject*) {
        if (m_bpm < 240) m_bpm += 2;
        m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str());
    }

    void onLengthMinus(CCObject*) {
        if (m_sections > 4) m_sections -= 2;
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
        std::size_t songSeed = std::hash<std::string>{}(songFile) + m_bpm;
        std::mt19937 rng(static_cast<unsigned int>(songSeed + std::rand()));

        // 1. HUMAN-LIKE LEVEL NAME, BASE64 DESCRIPTION, AND STARTING SETTINGS
        std::string newName = generateHumanLevelName(rng);
        std::string rawDesc = generateHumanDescription(newName, rng);
        editor->m_level->m_levelName = newName;
        editor->m_level->m_levelDesc = geode::utils::base64::encode(rawDesc);

        int startGamemode = rng() % 8;
        if (m_difficulty == 13) startGamemode = 4; // Wave Spam starts as Wave

        if (editor->m_levelSettings) {
            editor->m_levelSettings->m_startMode = startGamemode;
            editor->m_levelSettings->m_startSpeed = static_cast<Speed>(m_speedIndex);
            editor->m_levelSettings->m_startMini = (m_difficulty >= 9 && (rng() % 3 == 0));
            editor->m_levelSettings->m_startDual = false;
        }

        // 2. BEAT SPACING CALCULATION
        float speedUnitsPerSec[] = {251.16f, 311.58f, 387.42f, 468.0f, 576.0f};
        float unitsPerBeat = (60.0f / static_cast<float>(m_bpm)) * speedUnitsPerSec[m_speedIndex];

        int speedPortals[] = {200, 201, 202, 203, 1334};
        int modePortals[] = {12, 13, 47, 111, 660, 745, 1331, 1933};
        int allOrbs[] = {36, 141, 84, 1022, 1333, 1704, 1751}; // Yellow, Pink, Blue, Green, Red, Black, Dash
        int allPads[] = {35, 140, 67, 1332}; // Yellow, Pink, Blue, Red

        std::string generatedObjects = "";
        float currentX = 300.f;
        float groundY = 15.f;

        addObj(generatedObjects, speedPortals[m_speedIndex], currentX - 60.f, groundY + 60.f);
        addObj(generatedObjects, modePortals[startGamemode], currentX - 30.f, groundY + 60.f);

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

        bool inDual = false;
        bool inMini = false;

        for (int section = 0; section < m_sections; ++section) {
            int mode = isWaveSpam ? 4 : (section == 0 ? startGamemode : static_cast<int>(rng() % 8));

            // Dynamic Speed Portal on Demons / Flow Sync / Impossible
            if ((isDemon || isFlowSync || isImpossible) && section > 0 && section % 2 == 0) {
                addObj(generatedObjects, speedPortals[2 + (rng() % 3)], currentX - 30.f, groundY + 95.f);
            }

            // Size Portal (101 = Mini, 99 = Normal)
            if (section > 0 && section % 3 == 0 && !isAuto) {
                inMini = !inMini;
                addObj(generatedObjects, inMini ? 101 : 99, currentX - 15.f, groundY + 95.f);
            }

            // Dual Portal (286 = Dual On, 287 = Dual Off) on Hard+ sections
            if (m_difficulty >= 5 && section > 1 && section % 4 == 0) {
                inDual = !inDual;
                addObj(generatedObjects, inDual ? 286 : 287, currentX, groundY + 115.f);
            }

            // Gamemode Portal
            addObj(generatedObjects, modePortals[mode], currentX, groundY + 60.f);

            for (int beat = 0; beat < 4; ++beat) {
                float beatStartX = currentX;
                float beatEndX = currentX + unitsPerBeat;

                for (float bx = beatStartX; bx < beatEndX; bx += 30.f) {
                    float yShift = (mode == 4 && (beat % 2 == 1)) ? 30.f : 0.f;
                    addObj(generatedObjects, 1, bx, groundY + yShift);

                    if (mode == 1 || mode == 2 || mode == 3 || mode == 4 || mode == 6 || mode == 7 || inDual) {
                        float topY = (mode == 2) ? 150.f : (mode == 6 ? 180.f : ceilingOffset);
                        addObj(generatedObjects, 1, bx, groundY + topY + yShift);
                    }
                }

                // Rich Gameplay Mechanics per Mode & Difficulty
                if (isAuto) {
                    int autoPad = allPads[beat % 4];
                    addObj(generatedObjects, autoPad, beatStartX, groundY + 20.f);
                } else if (mode == 0 || mode == 5) {
                    // Cube & Robot: Spikes, Slopes (ID 349), Breakable Blocks (ID 143), Orbs & Pads
                    if (beat % 2 == 0) {
                        addObj(generatedObjects, 8, beatStartX, groundY + 30.f);
                        int orbID = isMemory ? 84 : allOrbs[rng() % 7];
                        addObj(generatedObjects, orbID, beatStartX, groundY + 80.f);
                    } else {
                        addObj(generatedObjects, 349, beatStartX, groundY + 30.f); // Slope ramp
                        addObj(generatedObjects, 143, beatStartX + 30.f, groundY + 60.f); // Breakable block
                    }
                } else if (mode == 1 || mode == 3 || mode == 7) {
                    // Ship, UFO, Swing: Gravity Portals (10 = Normal, 11 = Upside Down), Green/Black Orbs, Spikes
                    addObj(generatedObjects, 8, beatStartX, groundY + 30.f);
                    if ((isDemon || isFlowSync) && beat == 2) {
                        addObj(generatedObjects, (rng() % 2 == 0) ? 11 : 10, beatStartX + 15.f, groundY + 90.f);
                    }
                    if (mode == 7 || isFlowSync) {
                        addObj(generatedObjects, 1022, beatStartX + 30.f, groundY + (ceilingOffset / 2.f));
                    }
                } else if (mode == 2 || mode == 6) {
                    // Ball & Spider: Alternating floor/ceiling spikes + Blue Gravity Orbs + Pink Pads
                    bool bottom = (beat % 2 == 0);
                    float roofY = (mode == 2) ? 120.f : 150.f;
                    addObj(generatedObjects, 8, beatStartX, bottom ? groundY + 30.f : groundY + roofY, bottom ? 0.f : 180.f);
                    if (isDemon || isMemory || isFlowSync) {
                        addObj(generatedObjects, 84, beatStartX + 30.f, groundY + 75.f);
                    }
                } else if (mode == 4) {
                    // Wave: Slopes + tight spikes on Demons/Impossible
                    if (isDemon || isImpossible) {
                        addObj(generatedObjects, 8, beatStartX, groundY + 30.f);
                    }
                }

                // Mirror Portal (45 = Mirror On, 46 = Mirror Off) on Memory Maze
                if (isMemory && beat == 3 && section % 2 == 1) {
                    addObj(generatedObjects, 45, beatEndX - 15.f, groundY + 75.f);
                }

                currentX = beatEndX;
            }
            currentX += 30.f;
        }

        // Reset Dual/Mirror at the end so the level finishes cleanly
        if (inDual) addObj(generatedObjects, 287, currentX, groundY + 60.f);
        if (isMemory) addObj(generatedObjects, 46, currentX + 30.f, groundY + 60.f);

        editor->createObjectsFromString(generatedObjects.c_str(), true, true);
        ui->updateButtons();
        this->onClose(nullptr);

        FLAlertLayer::create(
            "Gameplay Generated!",
            fmt::format("Name: <cy>{}</c>\nDesc: <cg>{}</c>", newName, rawDesc),
            "Let's Play!"
        )->show();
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

