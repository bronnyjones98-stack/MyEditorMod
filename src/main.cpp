#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/base64.hpp>
#include <cmath>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

struct PlannedObject {
    std::string objString;
    float x;
    float y;
};

// Live Watch Controller that moves a virtual cursor, pans camera, and builds step-by-step
class LiveBuilderNode : public CCNode {
public:
    std::vector<PlannedObject> m_queue;
    size_t m_index = 0;
    CCSprite* m_cursor = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    std::string m_levelName;
    std::string m_levelDesc;

    static LiveBuilderNode* create(std::vector<PlannedObject>&& queue, std::string name, std::string desc) {
        auto ret = new LiveBuilderNode();
        if (ret && ret->init(std::move(queue), std::move(name), std::move(desc))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool init(std::vector<PlannedObject>&& queue, std::string name, std::string desc) {
        if (!CCNode::init()) return false;
        m_queue = std::move(queue);
        m_levelName = std::move(name);
        m_levelDesc = std::move(desc);

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        // Virtual AI Mouse Cursor
        m_cursor = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        if (!m_cursor) m_cursor = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        m_cursor->setRotation(135.f);
        m_cursor->setScale(0.75f);
        m_cursor->setColor({0, 255, 220});
        m_cursor->setPosition({winSize.width / 2.f, winSize.height / 2.f});
        this->addChild(m_cursor, 999);

        // Live Progress Banner at top of screen
        m_statusLabel = CCLabelBMFont::create("AI Builder: Initializing...", "goldFont.fnt");
        m_statusLabel->setScale(0.55f);
        m_statusLabel->setPosition({winSize.width / 2.f, winSize.height - 28.f});
        this->addChild(m_statusLabel, 999);

        // Build 3 objects per frame (~180 objects/sec) so you can watch it construct live!
        this->schedule(schedule_selector(LiveBuilderNode::onBuildStep), 0.016f);
        return true;
    }

    void onBuildStep(float) {
        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui || m_index >= m_queue.size()) {
            this->unschedule(schedule_selector(LiveBuilderNode::onBuildStep));
            if (ui) ui->updateButtons();
            if (m_cursor) m_cursor->removeFromParent();
            if (m_statusLabel) m_statusLabel->removeFromParent();

            FLAlertLayer::create(
                "AI Live Build Complete!",
                fmt::format("Built <cy>{}</c> ({} objects)\n<cg>{}</c>", m_levelName, m_queue.size(), m_levelDesc),
                "Play Now!"
            )->show();
            this->removeFromParent();
            return;
        }

        std::string batchStr = "";
        float lastX = 300.f;
        float lastY = 90.f;

        int batchCount = 3;
        for (int i = 0; i < batchCount && m_index < m_queue.size(); ++i, ++m_index) {
            batchStr += m_queue[m_index].objString;
            lastX = m_queue[m_index].x;
            lastY = m_queue[m_index].y;
        }

        editor->createObjectsFromString(batchStr.c_str(), false, false);

        // Smoothly pan the editor camera to follow the active build X position
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        if (editor->m_objectLayer) {
            float zoom = editor->m_objectLayer->getScale();
            float targetCamX = (winSize.width * 0.35f) - (lastX * zoom);
            float currCamX = editor->m_objectLayer->getPositionX();
            editor->m_objectLayer->setPositionX(currCamX + (targetCamX - currCamX) * 0.25f);

            // Move the virtual AI mouse cursor right over the exact object being placed
            CCPoint worldPos = editor->m_objectLayer->convertToWorldSpace({lastX, lastY});
            m_cursor->setPosition({
                std::clamp(worldPos.x + 12.f, 40.f, winSize.width - 40.f),
                std::clamp(worldPos.y - 12.f, 40.f, winSize.height - 40.f)
            });
        }

        int pct = static_cast<int>((static_cast<float>(m_index) / m_queue.size()) * 100.f);
        m_statusLabel->setString(fmt::format("AI Building '{}': {}% ({}/{})", m_levelName, pct, m_index, m_queue.size()).c_str());
    }
};
class GeneratorPopup : public geode::Popup {
protected:
    int m_sections = 10;
    int m_difficulty = 2;
    int m_speedIndex = 1;
    int m_bpm = 128;
    int m_portalChaos = 1; // 0 = Low, 1 = Normal, 2 = Chaos
    bool m_includeTriggers = true;
    bool m_watchLive = true;

    CCLabelBMFont* m_lengthLabel = nullptr;
    CCLabelBMFont* m_diffLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLabelBMFont* m_bpmLabel = nullptr;
    CCLabelBMFont* m_portalLabel = nullptr;
    CCLabelBMFont* m_trigLabel = nullptr;
    CCLabelBMFont* m_watchLabel = nullptr;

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
            "Synced to {} BPM! Built with fast portals, orbs, and triggers. GLHF!",
            "Welcome to {}! Watch out for the duals, teleports, and gravity flips!",
            "Full beat-synced {} layout featuring all 8 gamemodes. Enjoy the flow!",
            "Watched the AI build this live at {} BPM! Can you beat it?",
            "High-energy gameplay through {} with speed portals and tight timings!"
        };
        std::string chosen = templates[rng() % templates.size()];
        if (chosen.find("BPM") != std::string::npos) return fmt::format(fmt::runtime(chosen), m_bpm);
        return fmt::format(fmt::runtime(chosen), levelName);
    }

    void addStepperRow(const char* title, CCLabelBMFont*& valLabel, const char* initialVal, float y, SEL_MenuHandler prevSel, SEL_MenuHandler nextSel, float valScale = 0.55f) {
        auto lbl = CCLabelBMFont::create(title, "bigFont.fnt");
        lbl->setScale(0.45f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({28.f, y});
        m_mainLayer->addChild(lbl);

        valLabel = CCLabelBMFont::create(initialVal, "goldFont.fnt");
        valLabel->setScale(valScale);
        valLabel->setPosition({265.f, y});
        m_mainLayer->addChild(valLabel);

        auto prevBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"), this, prevSel
        );
        prevBtn->setScale(0.85f);
        prevBtn->setPosition({180.f, y});
        m_buttonMenu->addChild(prevBtn);

        auto nextBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"), this, nextSel
        );
        nextBtn->setScale(0.85f);
        nextBtn->setPosition({350.f, y});
        m_buttonMenu->addChild(nextBtn);
    }

    bool init() override {
        if (!Popup::init(410.f, 295.f)) return false;
        this->setTitle("AI Live Level & Gameplay Studio");

        m_bpm = detectSongBPM();

        addStepperRow("Song BPM:", m_bpmLabel, fmt::format("{} BPM", m_bpm).c_str(), 235.f,
            menu_selector(GeneratorPopup::onBpmMinus), menu_selector(GeneratorPopup::onBpmPlus));
        addStepperRow("Sections:", m_lengthLabel, "10", 203.f,
            menu_selector(GeneratorPopup::onLengthMinus), menu_selector(GeneratorPopup::onLengthPlus));
        addStepperRow("Difficulty:", m_diffLabel, m_difficulties[m_difficulty].c_str(), 171.f,
            menu_selector(GeneratorPopup::onPrevDifficulty), menu_selector(GeneratorPopup::onNextDifficulty), 0.48f);
        addStepperRow("Start Speed:", m_speedLabel, "1x", 139.f,
            menu_selector(GeneratorPopup::onPrevSpeed), menu_selector(GeneratorPopup::onNextSpeed));
        addStepperRow("Portal Chaos:", m_portalLabel, "Normal", 107.f,
            menu_selector(GeneratorPopup::onTogglePortal), menu_selector(GeneratorPopup::onTogglePortal));
        addStepperRow("Beat Triggers:", m_trigLabel, "ON", 75.f,
            menu_selector(GeneratorPopup::onToggleTriggers), menu_selector(GeneratorPopup::onToggleTriggers));
        addStepperRow("Watch AI Build:", m_watchLabel, "ON (Live)", 43.f,
            menu_selector(GeneratorPopup::onToggleWatch), menu_selector(GeneratorPopup::onToggleWatch));

        auto genSpr = ButtonSprite::create("Start AI Build!", "goldFont.fnt", "GJ_button_01.png", 0.78f);
        auto genBtn = CCMenuItemSpriteExtra::create(
            genSpr, this, menu_selector(GeneratorPopup::onGenerate)
        );
        genBtn->setPosition({205.f, 16.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    void onBpmMinus(CCObject*) { if (m_bpm > 60) m_bpm -= 2; m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str()); }
    void onBpmPlus(CCObject*) { if (m_bpm < 240) m_bpm += 2; m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str()); }
    void onLengthMinus(CCObject*) { if (m_sections > 4) m_sections -= 2; m_lengthLabel->setString(std::to_string(m_sections).c_str()); }
    void onLengthPlus(CCObject*) { if (m_sections < 40) m_sections += 2; m_lengthLabel->setString(std::to_string(m_sections).c_str()); }
    void onPrevDifficulty(CCObject*) { int c = m_difficulties.size(); m_difficulty = (m_difficulty - 1 + c) % c; m_diffLabel->setString(m_difficulties[m_difficulty].c_str()); }
    void onNextDifficulty(CCObject*) { int c = m_difficulties.size(); m_difficulty = (m_difficulty + 1) % c; m_diffLabel->setString(m_difficulties[m_difficulty].c_str()); }
    void onPrevSpeed(CCObject*) { m_speedIndex = (m_speedIndex + 4) % 5; const char* s[] = {"0.5x", "1x", "2x", "3x", "4x"}; m_speedLabel->setString(s[m_speedIndex]); }
    void onNextSpeed(CCObject*) { m_speedIndex = (m_speedIndex + 1) % 5; const char* s[] = {"0.5x", "1x", "2x", "3x", "4x"}; m_speedLabel->setString(s[m_speedIndex]); }
    void onTogglePortal(CCObject*) { m_portalChaos = (m_portalChaos + 1) % 3; const char* p[] = {"Low", "Normal", "CHAOS"}; m_portalLabel->setString(p[m_portalChaos]); }
    void onToggleTriggers(CCObject*) { m_includeTriggers = !m_includeTriggers; m_trigLabel->setString(m_includeTriggers ? "ON" : "OFF"); }
    void onToggleWatch(CCObject*) { m_watchLive = !m_watchLive; m_watchLabel->setString(m_watchLive ? "ON (Live)" : "OFF (Instant)"); }

    void queueObj(std::vector<PlannedObject>& plan, int id, float x, float y, float rot = 0.f) {
        plan.push_back({fmt::format("1,{},2,{},3,{},6,{};", id, x, y, rot), x, y});
    }

    void queueRaw(std::vector<PlannedObject>& plan, std::string raw, float x, float y) {
        plan.push_back({std::move(raw), x, y});
    }
    void onGenerate(CCObject*) {
        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui) return;

        std::string songFile = editor->m_level->getAudioFileName();
        std::size_t songSeed = std::hash<std::string>{}(songFile) + m_bpm;
        std::mt19937 rng(static_cast<unsigned int>(songSeed + std::rand()));

        std::string newName = generateHumanLevelName(rng);
        std::string rawDesc = generateHumanDescription(newName, rng);
        editor->m_level->m_levelName = newName;
        editor->m_level->m_levelDesc = geode::utils::base64::encode(rawDesc);

        int startGamemode = rng() % 8;
        if (m_difficulty == 13) startGamemode = 4;

        if (editor->m_levelSettings) {
            editor->m_levelSettings->m_startMode = startGamemode;
            editor->m_levelSettings->m_startSpeed = static_cast<Speed>(m_speedIndex);
            editor->m_levelSettings->m_startMini = (m_difficulty >= 9 && (rng() % 3 == 0));
            editor->m_levelSettings->m_startDual = false;
        }

        float speedUnitsPerSec[] = {251.16f, 311.58f, 387.42f, 468.0f, 576.0f};
        float unitsPerBeat = (60.0f / static_cast<float>(m_bpm)) * speedUnitsPerSec[m_speedIndex];

        int speedPortals[] = {200, 201, 202, 203, 1334};
        int modePortals[] = {12, 13, 47, 111, 660, 745, 1331, 1933};
        int allOrbs[] = {36, 141, 84, 1022, 1333, 1704, 1751, 3004}; // Includes Spider Orb (3004)
        int allPads[] = {35, 140, 67, 1332};

        std::vector<PlannedObject> plan;
        float currentX = 300.f;
        float groundY = 15.f;
        int beatCounter = 0;

        queueObj(plan, speedPortals[m_speedIndex], currentX - 60.f, groundY + 60.f);
        queueObj(plan, modePortals[startGamemode], currentX - 30.f, groundY + 60.f);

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

            // Dynamic Speed Portal
            if ((m_portalChaos >= 1 || isDemon || isFlowSync) && section > 0) {
                queueObj(plan, speedPortals[1 + (rng() % 4)], currentX - 30.f, groundY + 95.f);
            }

            // Size Portal (Mini 101 / Normal 99)
            if (m_portalChaos >= 1 && section > 0 && section % 2 == 0 && !isAuto) {
                inMini = !inMini;
                queueObj(plan, inMini ? 101 : 99, currentX - 15.f, groundY + 95.f);
            }

            // Dual Portal (286 / 287)
            if ((m_portalChaos == 2 || m_difficulty >= 5) && section > 1 && section % 3 == 0) {
                inDual = !inDual;
                queueObj(plan, inDual ? 286 : 287, currentX, groundY + 120.f);
            }

            queueObj(plan, modePortals[mode], currentX, groundY + 60.f);

            for (int beat = 0; beat < 4; ++beat) {
                float beatStartX = currentX;
                float beatEndX = currentX + unitsPerBeat;

                // Optional Beat-Synced Triggers
                if (m_includeTriggers) {
                    int r = 50 + (rng() % 205), g = 50 + (rng() % 205), b = 50 + (rng() % 205);
                    queueRaw(plan, fmt::format("1,899,2,{},3,330,7,{},8,{},9,{},10,0.2,23,1000;", beatStartX, r, g, b), beatStartX, 330.f);
                    if (beatCounter % 4 == 0) {
                        queueRaw(plan, fmt::format("1,1006,2,{},3,360,7,255,8,255,9,255,46,0.1,47,0.2,51,1001;", beatStartX), beatStartX, 360.f);
                        queueRaw(plan, fmt::format("1,1520,2,{},3,390,75,1.2,84,0.15,10,0.15;", beatStartX), beatStartX, 390.f);
                    }
                    beatCounter++;
                }

                // Floor & Ceiling Blocks
                for (float bx = beatStartX; bx < beatEndX; bx += 30.f) {
                    float yShift = (mode == 4 && (beat % 2 == 1)) ? 30.f : 0.f;
                    queueObj(plan, 1, bx, groundY + yShift);

                    if (mode == 1 || mode == 2 || mode == 3 || mode == 4 || mode == 6 || mode == 7 || inDual) {
                        float topY = (mode == 2) ? 150.f : (mode == 6 ? 180.f : ceilingOffset);
                        queueObj(plan, 1, bx, groundY + topY + yShift);
                    }
                }

                // Portal Chaos Mode: Mid-beat gravity, mirror, and teleport portals!
                if (m_portalChaos == 2 && beat == 2 && !isAuto) {
                    int chaosType = rng() % 3;
                    if (chaosType == 0) {
                        queueObj(plan, (rng() % 2 == 0) ? 11 : 10, beatStartX + 15.f, groundY + 75.f); // Gravity Portal
                    } else if (chaosType == 1) {
                        queueObj(plan, (section % 2 == 0) ? 45 : 46, beatStartX + 15.f, groundY + 75.f); // Mirror Portal
                    } else {
                        // Blue Teleport Entry (747) -> Orange Teleport Exit (749)
                        queueObj(plan, 747, beatStartX + 15.f, groundY + 45.f);
                        queueObj(plan, 749, beatStartX + 45.f, groundY + 105.f);
                    }
                }

                // Gameplay Obstacles & Mechanics
                if (isAuto) {
                    queueObj(plan, allPads[beat % 4], beatStartX, groundY + 20.f);
                } else if (mode == 0 || mode == 5) {
                    if (beat % 2 == 0) {
                        queueObj(plan, 8, beatStartX, groundY + 30.f);
                        int orbID = isMemory ? 84 : allOrbs[rng() % 8];
                        queueObj(plan, orbID, beatStartX, groundY + 80.f);
                        queueObj(plan, 1811, beatStartX, groundY + 115.f); // 'J' Jump Block
                    } else {
                        queueObj(plan, 349, beatStartX, groundY + 30.f); // Slope
                        queueObj(plan, 143, beatStartX + 30.f, groundY + 60.f); // Breakable Block
                        queueObj(plan, 1814, beatStartX + 30.f, groundY + 95.f); // 'S' Stop Block
                    }
                } else if (mode == 1 || mode == 3 || mode == 7) {
                    queueObj(plan, 8, beatStartX, groundY + 30.f);
                    if (mode == 7 || isFlowSync) {
                        queueObj(plan, 1022, beatStartX + 30.f, groundY + (ceilingOffset / 2.f));
                    }
                } else if (mode == 2 || mode == 6) {
                    bool bottom = (beat % 2 == 0);
                    float roofY = (mode == 2) ? 120.f : 150.f;
                    queueObj(plan, 8, beatStartX, bottom ? groundY + 30.f : groundY + roofY, bottom ? 0.f : 180.f);
                    if (isDemon || isMemory || isFlowSync) {
                        queueObj(plan, 3004, beatStartX + 30.f, groundY + 75.f); // Spider Orb
                    }
                } else if (mode == 4 && (isDemon || isImpossible)) {
                    queueObj(plan, 8, beatStartX, groundY + 30.f);
                }

                currentX = beatEndX;
            }
            currentX += 30.f;
        }

        if (inDual) queueObj(plan, 287, currentX, groundY + 60.f);
        queueObj(plan, 46, currentX + 30.f, groundY + 60.f);

        this->onClose(nullptr);

        if (m_watchLive) {
            // Launch Live Watch Mode so you can watch the virtual AI cursor build everything!
            auto liveBuilder = LiveBuilderNode::create(std::move(plan), newName, rawDesc);
            ui->addChild(liveBuilder, 999);
        } else {
            // Instant Build Mode
            std::string allStr = "";
            for (const auto& item : plan) allStr += item.objString;
            editor->createObjectsFromString(allStr.c_str(), true, true);
            ui->updateButtons();

            FLAlertLayer::create(
                "Instant Build Complete!",
                fmt::format("Name: <cy>{}</c>\nDesc: <cg>{}</c>", newName, rawDesc),
                "Let's Play!"
            )->show();
        }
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

