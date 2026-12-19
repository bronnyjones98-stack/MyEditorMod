#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/base64.hpp>
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

struct PlannedObject {
    std::string objString;
    float x;
    float y;
    std::string actionNote;
};

struct LearnedStyle {
    std::string sourceName = "Human Flow Engine";
    int favoriteMode = 0;
    int detectedBpm = 130;
    bool foundReference = false;
};

LearnedStyle learnFromLevelIDOrLocal(int targetLevelID) {
    LearnedStyle style;
    std::vector<GJGameLevel*> candidates;

    // 1. Check Downloaded / Online Cached Levels by ID
    auto glm = GameLevelManager::sharedState();
    if (glm && targetLevelID > 0) {
        if (auto onlineLvl = glm->getSavedLevel(targetLevelID)) {
            candidates.push_back(onlineLvl);
        }
    }

    // 2. Check Player's Created Levels List
    auto llm = LocalLevelManager::sharedState();
    if (llm && llm->m_localLevels) {
        for (int i = 0; i < llm->m_localLevels->count(); ++i) {
            auto lvl = static_cast<GJGameLevel*>(llm->m_localLevels->objectAtIndex(i));
            if (!lvl) continue;
            if (targetLevelID > 0 && lvl->m_levelID == targetLevelID) {
                candidates.clear();
                candidates.push_back(lvl);
                break;
            }
            candidates.push_back(lvl);
        }
    }

    int modeCounts[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    for (auto* lvl : candidates) {
        std::string s = std::string(lvl->m_levelString);
        if (s.empty()) continue;

        style.foundReference = true;
        style.sourceName = std::string(lvl->m_levelName);

        if (s.find(",12,") != std::string::npos) modeCounts[0] += 3;
        if (s.find(",13,") != std::string::npos) modeCounts[1] += 3;
        if (s.find(",47,") != std::string::npos) modeCounts[2] += 3;
        if (s.find(",111,") != std::string::npos) modeCounts[3] += 3;
        if (s.find(",660,") != std::string::npos) modeCounts[4] += 3;
        if (s.find(",745,") != std::string::npos) modeCounts[5] += 3;
        if (s.find(",1331,") != std::string::npos) modeCounts[6] += 3;
        if (s.find(",1933,") != std::string::npos) modeCounts[7] += 3;

        if (targetLevelID > 0) break;
    }

    int best = 0;
    for (int m = 1; m < 8; ++m) {
        if (modeCounts[m] > modeCounts[best]) best = m;
    }
    style.favoriteMode = best;
    return style;
}
class LiveBuilderNode : public CCNode {
public:
    std::vector<PlannedObject> m_queue;
    size_t m_index = 0;
    bool m_paused = false;
    CCSprite* m_cursor = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    CCLabelBMFont* m_detailLabel = nullptr;
    CCMenu* m_hudMenu = nullptr;
    CCLabelBMFont* m_pauseBtnLabel = nullptr;
    std::string m_titleText;
    std::string m_summaryText;

    static LiveBuilderNode* create(std::vector<PlannedObject>&& queue, std::string title, std::string summary) {
        auto ret = new LiveBuilderNode();
        if (ret && ret->init(std::move(queue), std::move(title), std::move(summary))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool init(std::vector<PlannedObject>&& queue, std::string title, std::string summary) {
        if (!CCNode::init()) return false;
        m_queue = std::move(queue);
        m_titleText = std::move(title);
        m_summaryText = std::move(summary);

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        m_cursor = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        if (!m_cursor) m_cursor = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        m_cursor->setRotation(135.f);
        m_cursor->setScale(0.8f);
        m_cursor->setColor({0, 255, 220});
        m_cursor->setPosition({winSize.width / 2.f, winSize.height / 2.f});
        this->addChild(m_cursor, 999);

        m_statusLabel = CCLabelBMFont::create("AI Studio: Starting...", "goldFont.fnt");
        m_statusLabel->setScale(0.52f);
        m_statusLabel->setPosition({winSize.width / 2.f, winSize.height - 22.f});
        this->addChild(m_statusLabel, 999);

        m_detailLabel = CCLabelBMFont::create("Building playable structures...", "chatFont.fnt");
        m_detailLabel->setScale(0.65f);
        m_detailLabel->setColor({140, 255, 200});
        m_detailLabel->setPosition({winSize.width / 2.f, winSize.height - 40.f});
        this->addChild(m_detailLabel, 999);

        m_hudMenu = CCMenu::create();
        m_hudMenu->setPosition({0.f, 0.f});
        this->addChild(m_hudMenu, 1000);

        m_pauseBtnLabel = CCLabelBMFont::create("Pause", "bigFont.fnt");
        m_pauseBtnLabel->setScale(0.42f);
        auto pauseBtn = CCMenuItemSpriteExtra::create(
            m_pauseBtnLabel, this, menu_selector(LiveBuilderNode::onTogglePause)
        );
        pauseBtn->setPosition({winSize.width / 2.f - 45.f, winSize.height - 58.f});
        m_hudMenu->addChild(pauseBtn);

        auto stopLbl = CCLabelBMFont::create("Finish Now", "bigFont.fnt");
        stopLbl->setScale(0.42f);
        stopLbl->setColor({255, 180, 100});
        auto finishBtn = CCMenuItemSpriteExtra::create(
            stopLbl, this, menu_selector(LiveBuilderNode::onFinishInstant)
        );
        finishBtn->setPosition({winSize.width / 2.f + 45.f, winSize.height - 58.f});
        m_hudMenu->addChild(finishBtn);

        this->schedule(schedule_selector(LiveBuilderNode::onBuildStep), 0.08f);
        return true;
    }

    void onTogglePause(CCObject*) {
        m_paused = !m_paused;
        m_pauseBtnLabel->setString(m_paused ? "Resume" : "Pause");
    }

    void onFinishInstant(CCObject*) {
        auto editor = LevelEditorLayer::get();
        if (editor && m_index < m_queue.size()) {
            std::string rest = "";
            for (; m_index < m_queue.size(); ++m_index) rest += m_queue[m_index].objString;
            editor->createObjectsFromString(rest.c_str(), false, false);
        }
        this->completeBuild();
    }

    void completeBuild() {
        this->unschedule(schedule_selector(LiveBuilderNode::onBuildStep));
        if (auto ui = EditorUI::get()) ui->updateButtons();
        if (m_cursor) m_cursor->removeFromParent();
        if (m_statusLabel) m_statusLabel->removeFromParent();
        if (m_detailLabel) m_detailLabel->removeFromParent();
        if (m_hudMenu) m_hudMenu->removeFromParent();

        FLAlertLayer::create(m_titleText.c_str(), m_summaryText.c_str(), "Play!")->show();
        this->removeFromParent();
    }

    void onBuildStep(float) {
        if (m_paused) return;
        auto editor = LevelEditorLayer::get();
        if (!editor || m_index >= m_queue.size()) {
            this->completeBuild();
            return;
        }

        const auto& item = m_queue[m_index];
        editor->createObjectsFromString(item.objString.c_str(), false, false);
        m_index++;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        if (editor->m_objectLayer) {
            float zoom = editor->m_objectLayer->getScale();
            float targetCamX = (winSize.width * 0.4f) - (item.x * zoom);
            float currCamX = editor->m_objectLayer->getPositionX();
            editor->m_objectLayer->setPositionX(currCamX + (targetCamX - currCamX) * 0.25f);

            CCPoint worldPos = editor->m_objectLayer->convertToWorldSpace({item.x, item.y});
            m_cursor->setPosition({
                std::clamp(worldPos.x + 14.f, 40.f, winSize.width - 40.f),
                std::clamp(worldPos.y - 14.f, 40.f, winSize.height - 40.f)
            });
        }

        int pct = static_cast<int>((static_cast<float>(m_index) / m_queue.size()) * 100.f);
        m_statusLabel->setString(fmt::format("AI Studio: {}% ({}/{})", pct, m_index, m_queue.size()).c_str());
        m_detailLabel->setString(item.actionNote.c_str());
    }
};
class CompanionPopup : public geode::Popup {
protected:
    int m_totalObjs = 0;
    int m_impossibleSpikes = 0;
    int m_ungroupedObjs = 0;

    void analyzeLevel() {
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_objects) return;

        m_totalObjs = editor->m_objects->count();
        std::vector<CCPoint> spikePositions;

        for (int i = 0; i < m_totalObjs; ++i) {
            auto obj = static_cast<GameObject*>(editor->m_objects->objectAtIndex(i));
            if (!obj) continue;
            if (obj->m_objectID == 8 || obj->m_objectID == 39) spikePositions.push_back(obj->getPosition());
            if (!obj->m_groups || obj->m_groups->at(0) == 0) m_ungroupedObjs++;
        }

        std::sort(spikePositions.begin(), spikePositions.end(), [](CCPoint a, CCPoint b) { return a.x < b.x; });
        int cluster = 1;
        for (size_t i = 1; i < spikePositions.size(); ++i) {
            if (std::abs(spikePositions[i].x - spikePositions[i - 1].x) <= 35.f &&
                std::abs(spikePositions[i].y - spikePositions[i - 1].y) <= 15.f) {
                cluster++;
                if (cluster >= 4) m_impossibleSpikes++;
            } else cluster = 1;
        }
    }

    bool init() override {
        if (!Popup::init(390.f, 240.f)) return false;
        this->setTitle("AI Gameplay Companion & Fixer");
        analyzeLevel();

        std::string report = fmt::format(
            "Level Scan Results:\n"
            "• Total Objects: {} | Ungrouped: {}\n"
            "• Impossible Spike Walls: {}\n"
            "• Ready to assign Layers 1-4 & Groups 1-4",
            m_totalObjs, m_ungroupedObjs, m_impossibleSpikes
        );

        auto reportLbl = CCLabelBMFont::create(report.c_str(), "chatFont.fnt");
        reportLbl->setScale(0.7f);
        reportLbl->setPosition({195.f, 140.f});
        m_mainLayer->addChild(reportLbl);

        auto fixSpr = ButtonSprite::create("Watch AI Fix Gameplay!", "goldFont.fnt", "GJ_button_01.png", 0.78f);
        auto fixBtn = CCMenuItemSpriteExtra::create(
            fixSpr, this, menu_selector(CompanionPopup::onRunCompanionFix)
        );
        fixBtn->setPosition({195.f, 35.f});
        m_buttonMenu->addChild(fixBtn);
        return true;
    }

    void onRunCompanionFix(CCObject*) {
        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui || !editor->m_objects) return;

        std::vector<PlannedObject> fixPlan;
        std::vector<CCPoint> spikePositions;
        int fixedGroups = 0;

        for (int i = 0; i < editor->m_objects->count(); ++i) {
            auto obj = static_cast<GameObject*>(editor->m_objects->objectAtIndex(i));
            if (!obj) continue;
            if (obj->m_objectID == 8 || obj->m_objectID == 39) {
                obj->m_editorLayer = 2;
                spikePositions.push_back(obj->getPosition());
            } else if (obj->m_objectID == 36 || obj->m_objectID == 35 || obj->m_objectID == 12 || obj->m_objectID == 13) {
                obj->m_editorLayer = 3;
            } else {
                obj->m_editorLayer = 1;
            }
            if (!obj->m_groups || obj->m_groups->at(0) == 0) {
                obj->addToGroup((obj->m_objectID == 8) ? 2 : 1);
                fixedGroups++;
            }
        }

        std::sort(spikePositions.begin(), spikePositions.end(), [](CCPoint a, CCPoint b) { return a.x < b.x; });
        int cluster = 1;
        for (size_t i = 1; i < spikePositions.size(); ++i) {
            if (std::abs(spikePositions[i].x - spikePositions[i - 1].x) <= 35.f &&
                std::abs(spikePositions[i].y - spikePositions[i - 1].y) <= 15.f) {
                cluster++;
                if (cluster == 4) {
                    float fx = spikePositions[i - 1].x;
                    float fy = spikePositions[i - 1].y + 55.f;
                    fixPlan.push_back({fmt::format("1,36,2,{},3,{},20,3,57,3;", fx, fy), fx, fy, "Companion: Added Rescue Orb"});
                }
            } else cluster = 1;
        }

        if (fixPlan.empty()) {
            fixPlan.push_back({"1,1,2,300,3,15,20,1,57,1;", 300.f, 15.f, "Companion: Organized Layers & Groups"});
        }

        this->onClose(nullptr);
        auto live = LiveBuilderNode::create(
            std::move(fixPlan), "Companion Fixes Applied!",
            fmt::format("Organized {} objects into Layers 1-3 & Groups 1-3!", fixedGroups)
        );
        ui->addChild(live, 999);
    }

public:
    static CompanionPopup* create() {
        auto ret = new CompanionPopup();
        if (ret && ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};
class GeneratorPopup : public geode::Popup {
protected:
    int m_targetSeconds = 150; // Default 2:30 (150s)
    int m_difficulty = 3;
    int m_speedIndex = 1;
    int m_bpm = 135;
    bool m_watchLive = true;

    CCLabelBMFont* m_lenLabel = nullptr;
    CCLabelBMFont* m_diffLabel = nullptr;
    CCLabelBMFont* m_bpmLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLabelBMFont* m_watchLabel = nullptr;

    geode::TextInput* m_levelIdInput = nullptr;
    geode::TextInput* m_songIdInput = nullptr;

    const std::vector<std::string> m_difficulties = {
        "Auto (1*)", "Easy (2*)", "Normal (3*)", "Hard (4-5*)",
        "Harder (6-7*)", "Insane (8-9*)", "Easy Demon", "Medium Demon",
        "Hard Demon", "Insane Demon", "Extreme Demon",
        "Custom: Flow Sync", "Custom: Memory Maze",
        "Custom: Wave Spam", "Custom: Impossible"
    };

    std::string formatTime(int sec) {
        return fmt::format("{}:{:02d} ({}s)", sec / 60, sec % 60, sec);
    }

    void addRow(const char* title, CCLabelBMFont*& valLbl, const char* initVal, float y, SEL_MenuHandler prevSel, SEL_MenuHandler nextSel, float scale = 0.48f) {
        auto lbl = CCLabelBMFont::create(title, "bigFont.fnt");
        lbl->setScale(0.42f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({25.f, y});
        m_mainLayer->addChild(lbl);

        valLbl = CCLabelBMFont::create(initVal, "goldFont.fnt");
        valLbl->setScale(scale);
        valLbl->setPosition({270.f, y});
        m_mainLayer->addChild(valLbl);

        auto prevBtn = CCMenuItemSpriteExtra::create(CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"), this, prevSel);
        prevBtn->setScale(0.78f);
        prevBtn->setPosition({175.f, y});
        m_buttonMenu->addChild(prevBtn);

        auto nextBtn = CCMenuItemSpriteExtra::create(CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"), this, nextSel);
        nextBtn->setScale(0.78f);
        nextBtn->setPosition({365.f, y});
        m_buttonMenu->addChild(nextBtn);
    }

    bool init() override {
        if (!Popup::init(420.f, 305.f)) return false;
        this->setTitle("AI Human Level Studio (2.2081)");

        addRow("Exact Length:", m_lenLabel, formatTime(m_targetSeconds).c_str(), 252.f,
            menu_selector(GeneratorPopup::onLenMinus), menu_selector(GeneratorPopup::onLenPlus));
        addRow("Difficulty:", m_diffLabel, m_difficulties[m_difficulty].c_str(), 222.f,
            menu_selector(GeneratorPopup::onPrevDiff), menu_selector(GeneratorPopup::onNextDiff), 0.44f);
        addRow("Exact BPM:", m_bpmLabel, "135 BPM", 192.f,
            menu_selector(GeneratorPopup::onBpmMinus), menu_selector(GeneratorPopup::onBpmPlus));
        addRow("Start Speed:", m_speedLabel, "1x", 162.f,
            menu_selector(GeneratorPopup::onPrevSpeed), menu_selector(GeneratorPopup::onNextSpeed));
        addRow("Watch AI Build:", m_watchLabel, "ON (Live)", 132.f,
            menu_selector(GeneratorPopup::onToggleWatch), menu_selector(GeneratorPopup::onToggleWatch));

        // Text Inputs for Reference Level ID & Custom Song ID
        auto lvlLbl = CCLabelBMFont::create("Ref Level ID:", "bigFont.fnt");
        lvlLbl->setScale(0.4f);
        lvlLbl->setAnchorPoint({0.f, 0.5f});
        lvlLbl->setPosition({25.f, 96.f});
        m_mainLayer->addChild(lvlLbl);

        m_levelIdInput = geode::TextInput::create(160.f, "Optional Level ID");
        m_levelIdInput->setFilter("0123456789");
        m_levelIdInput->setPosition({265.f, 96.f});
        m_mainLayer->addChild(m_levelIdInput);

        auto songLbl = CCLabelBMFont::create("Song ID (NG):", "bigFont.fnt");
        songLbl->setScale(0.4f);
        songLbl->setAnchorPoint({0.f, 0.5f});
        songLbl->setPosition({25.f, 62.f});
        m_mainLayer->addChild(songLbl);

        m_songIdInput = geode::TextInput::create(160.f, "Optional Song ID");
        m_songIdInput->setFilter("0123456789");
        m_songIdInput->setPosition({265.f, 62.f});
        m_mainLayer->addChild(m_songIdInput);

        auto genSpr = ButtonSprite::create("Build Playable Level!", "goldFont.fnt", "GJ_button_01.png", 0.78f);
        auto genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(GeneratorPopup::onGenerate));
        genBtn->setPosition({210.f, 22.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    void onLenMinus(CCObject*) { if (m_targetSeconds > 15) m_targetSeconds -= 15; m_lenLabel->setString(formatTime(m_targetSeconds).c_str()); }
    void onLenPlus(CCObject*) { m_targetSeconds += 15; m_lenLabel->setString(formatTime(m_targetSeconds).c_str()); }
    void onPrevDiff(CCObject*) { int c = m_difficulties.size(); m_difficulty = (m_difficulty - 1 + c) % c; m_diffLabel->setString(m_difficulties[m_difficulty].c_str()); }
    void onNextDiff(CCObject*) { int c = m_difficulties.size(); m_difficulty = (m_difficulty + 1) % c; m_diffLabel->setString(m_difficulties[m_difficulty].c_str()); }
    void onBpmMinus(CCObject*) { if (m_bpm > 60) m_bpm -= 5; m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str()); }
    void onBpmPlus(CCObject*) { if (m_bpm < 260) m_bpm += 5; m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str()); }
    void onPrevSpeed(CCObject*) { m_speedIndex = (m_speedIndex + 4) % 5; const char* s[] = {"0.5x", "1x", "2x", "3x", "4x"}; m_speedLabel->setString(s[m_speedIndex]); }
    void onNextSpeed(CCObject*) { m_speedIndex = (m_speedIndex + 1) % 5; const char* s[] = {"0.5x", "1x", "2x", "3x", "4x"}; m_speedLabel->setString(s[m_speedIndex]); }
    void onToggleWatch(CCObject*) { m_watchLive = !m_watchLive; m_watchLabel->setString(m_watchLive ? "ON (Live)" : "OFF (Instant)"); }

    void queueObj(std::vector<PlannedObject>& plan, int id, float x, float y, int layer, int group, std::string note, float rot = 0.f) {
        plan.push_back({fmt::format("1,{},2,{},3,{},6,{},20,{},57,{};", id, x, y, rot, layer, group), x, y, std::move(note)});
    }
    void onGenerate(CCObject*) {
        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui) return;

        std::mt19937 rng(static_cast<unsigned int>(std::rand() + std::time(nullptr)));

        // Parse optional Level ID & Song ID inputs
        int refLevelId = 0;
        std::string lvlTxt = m_levelIdInput->getString();
        if (!lvlTxt.empty()) refLevelId = std::stoi(lvlTxt);

        std::string songTxt = m_songIdInput->getString();
        if (!songTxt.empty()) {
            editor->m_level->m_songID = std::stoi(songTxt);
        }

        LearnedStyle learned = learnFromLevelIDOrLocal(refLevelId);

        std::vector<std::string> prefixes = {"Solar", "Astral", "Velvet", "Crimson", "Lunar", "Phantom", "Cobalt", "Aether", "Golden", "Nova"};
        std::vector<std::string> suffixes = {"Horizon", "Overdrive", "Mirage", "Odyssey", "Echoes", "Catalyst", "Genesis", "Skyline", "Zenith", "Realm"};
        std::string newName = prefixes[rng() % prefixes.size()] + " " + suffixes[rng() % suffixes.size()];
        std::string rawDesc = fmt::format("{} | {} | {} BPM | Inspired by {}", newName, formatTime(m_targetSeconds), m_bpm, learned.sourceName);

        editor->m_level->m_levelName = newName;
        editor->m_level->m_levelDesc = geode::utils::base64::encode(rawDesc);

        int startGamemode = learned.foundReference ? learned.favoriteMode : (rng() % 8);
        if (m_difficulty == 13) startGamemode = 4;

        if (editor->m_levelSettings) {
            editor->m_levelSettings->m_startMode = startGamemode;
            editor->m_levelSettings->m_startSpeed = static_cast<Speed>(m_speedIndex);
        }

        // Exact GD units-per-second math so 2:30 (150s) plays for 2:30!
        float speedUnitsPerSec[] = {251.16f, 311.58f, 387.42f, 468.0f, 576.0f};
        float unitsPerSec = speedUnitsPerSec[m_speedIndex];
        float targetEndX = 330.f + (static_cast<float>(m_targetSeconds) * unitsPerSec);

        // Snap beat width to 30-unit grid without inflating total level time
        float rawBeat = (60.0f / static_cast<float>(m_bpm)) * unitsPerSec;
        float unitsPerBeat = std::max(120.f, std::round(rawBeat / 30.f) * 30.f);

        int speedPortals[] = {200, 201, 202, 203, 1334};
        int modePortals[] = {12, 13, 47, 111, 660, 745, 1331, 1933};
        // Rich variety of GD blocks: Standard (1), Grid (2), Brick (3), Striped (4), Tech (5), Outline (6), Metal (7)
        int blockStyles[] = {1, 2, 3, 4, 5, 6, 7};

        std::vector<PlannedObject> plan;
        float currentX = 330.f;
        float groundY = 15.f;

        queueObj(plan, speedPortals[m_speedIndex], currentX - 60.f, groundY + 60.f, 3, 3, "Start: Speed Portal");
        queueObj(plan, modePortals[startGamemode], currentX - 30.f, groundY + 60.f, 3, 3, "Start: Gamemode Portal");

        bool isAuto = (m_difficulty == 0);
        bool isDemon = (m_difficulty >= 6 && m_difficulty <= 10);
        bool isWaveSpam = (m_difficulty == 13);
        float ceilingOffset = isDemon ? 210.f : 240.f;

        int section = 0;
        while (currentX < targetEndX) {
            int mode = isWaveSpam ? 4 : (section == 0 ? startGamemode : (rng() % 8));
            int themeBlock = blockStyles[section % 7]; // Each section uses a different architectural block type!
            float platElevation = (section % 3 == 1 && (mode == 0 || mode == 5)) ? 30.f : 0.f;

            queueObj(plan, modePortals[mode], currentX, groundY + 60.f + platElevation, 3, 3,
                fmt::format("Section {}: Mode Switch ({:.0f}s / {}s)", section + 1, (currentX - 330.f) / unitsPerSec, m_targetSeconds));

            for (int beat = 0; beat < 4 && currentX < targetEndX; ++beat) {
                float beatStartX = currentX;
                float beatEndX = currentX + unitsPerBeat;

                int stepIdx = 0;
                for (float bx = beatStartX; bx < beatEndX && bx < targetEndX; bx += 30.f, ++stepIdx) {
                    bool isGap = (!isAuto && (mode == 0 || mode == 5) && beat == 2 && stepIdx == 2);

                    if (!isGap) {
                        queueObj(plan, themeBlock, bx, groundY + platElevation, 1, 1, "Floor Structure (Layer 1, Group 1)");
                        // Under-structure fill & diagonal slope transitions
                        if (platElevation > 0.f) {
                            queueObj(plan, 2, bx, groundY, 2, 1, "Support Block (Layer 2)");
                        }
                        if (stepIdx == 0 && platElevation > 0.f) {
                            queueObj(plan, 349, bx - 30.f, groundY + 30.f, 2, 1, "Entry Ramp Slope (Layer 2)");
                        }
                    }

                    // Multi-Block Enclosed Corridors (Themed Blocks + Slabs + Slopes + Rods)
                    if (mode == 1 || mode == 2 || mode == 3 || mode == 4 || mode == 6 || mode == 7) {
                        float topY = (mode == 2) ? 180.f : ceilingOffset;
                        queueObj(plan, themeBlock, bx, groundY + topY, 1, 1, "Ceiling Structure (Layer 1, Group 1)");

                        if (stepIdx % 2 == 0) {
                            queueObj(plan, 40, bx, groundY + topY - 15.f, 2, 1, "Ceiling Slab Trim (Layer 2)");
                        } else {
                            queueObj(plan, 351, bx, groundY + topY - 30.f, 2, 1, "Ceiling Accent (Layer 2)", 180.f);
                        }

                        if (mode == 4 && stepIdx % 2 == 0) {
                            queueObj(plan, 349, bx, groundY + 30.f, 2, 1, "Wave Floor Slope (Layer 2)");
                        }
                    }
                }

                // Playable Obstacles & Interactive Elements
                float midX = beatStartX + 60.f;
                if (midX < targetEndX) {
                    if (isAuto) {
                        queueObj(plan, 35, midX, groundY + platElevation + 20.f, 3, 3, "Auto Pad (Layer 3)");
                    } else if (mode == 0 || mode == 5) {
                        if (beat == 2) {
                            queueObj(plan, 36, beatStartX + 60.f, groundY + platElevation + 65.f, 3, 3, "Jump Orb over Gap (Layer 3)");
                        } else if (beat == 1 || (isDemon && beat == 3)) {
                            queueObj(plan, 8, midX, groundY + platElevation + 30.f, 2, 2, "Reachable Spike (Layer 2, Group 2)");
                        }
                    } else if (mode == 1 || mode == 3 || mode == 7) {
                        queueObj(plan, 40, midX, groundY + 25.f, 2, 1, "Corridor Step (Layer 2)");
                        if (mode == 7) queueObj(plan, 1022, midX, groundY + (ceilingOffset * 0.5f), 3, 3, "Swing Green Orb (Layer 3)");
                    } else if (mode == 2 || mode == 6) {
                        bool bottom = (beat % 2 == 0);
                        queueObj(plan, 8, midX, bottom ? groundY + 30.f : groundY + 150.f, 2, 2, "Flip Spike (Layer 2, Group 2)", bottom ? 0.f : 180.f);
                    }
                }

                currentX = beatEndX;
            }
            section++;
        }

        this->onClose(nullptr);

        std::string summary = fmt::format(
            "Level: <cy>{}</c>\nLength: <cg>{}</c> @ {} BPM\nReference: {}",
            newName, formatTime(m_targetSeconds), m_bpm, learned.sourceName
        );

        if (m_watchLive) {
            auto live = LiveBuilderNode::create(std::move(plan), "Human Level Built!", summary);
            ui->addChild(live, 999);
        } else {
            std::string allStr = "";
            for (const auto& item : plan) allStr += item.objString;
            editor->createObjectsFromString(allStr.c_str(), true, true);
            ui->updateButtons();
            FLAlertLayer::create("Human Level Built!", summary.c_str(), "Play!")->show();
        }
    }

public:
    static GeneratorPopup* create() {
        auto ret = new GeneratorPopup();
        if (ret && ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

class $modify(MyEditorTool, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto menu = CCMenu::create();
        menu->setPosition({45.f, 150.f});
        this->addChild(menu);

        auto builderBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png"),
            this, menu_selector(MyEditorTool::onOpenBuilder)
        );
        builderBtn->setScale(0.85f);
        builderBtn->setPosition({0.f, 25.f});
        menu->addChild(builderBtn);

        auto compSpr = CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
        if (!compSpr) compSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        compSpr->setScale(0.65f);
        auto companionBtn = CCMenuItemSpriteExtra::create(
            compSpr, this, menu_selector(MyEditorTool::onOpenCompanion)
        );
        companionBtn->setPosition({0.f, -25.f});
        menu->addChild(companionBtn);

        return true;
    }

    void onOpenBuilder(CCObject*) { GeneratorPopup::create()->show(); }
    void onOpenCompanion(CCObject*) { CompanionPopup::create()->show(); }
};
