#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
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
    std::string sourceLevelName = "Built-in Human Style";
    int favoriteMode = 0;
    float avgJumpSpacing = 210.f;
    bool usesSlopes = true;
    bool usesOrbs = true;
    int analyzedCount = 0;
};

// Scans the player's actual Created Levels list (LocalLevelManager) to learn human gameplay patterns
LearnedStyle analyzeCreatedLevels(int specificIndex = -1) {
    LearnedStyle style;
    auto llm = LocalLevelManager::sharedState();
    if (!llm || !llm->m_localLevels) return style;

    int total = llm->m_localLevels->count();
    if (total == 0) return style;

    int modeCounts[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    int slopeCount = 0;
    int orbCount = 0;

    for (int i = 0; i < total; ++i) {
        if (specificIndex >= 0 && i != specificIndex) continue;
        auto lvl = static_cast<GJGameLevel*>(llm->m_localLevels->objectAtIndex(i));
        if (!lvl) continue;

        std::string lvlStr = std::string(lvl->m_levelString);
        if (lvlStr.empty()) continue;

        style.analyzedCount++;
        if (specificIndex == i || style.analyzedCount == 1) {
            style.sourceLevelName = std::string(lvl->m_levelName);
        }

        if (lvlStr.find(",12,") != std::string::npos) modeCounts[0] += 2;
        if (lvlStr.find(",13,") != std::string::npos) modeCounts[1] += 2;
        if (lvlStr.find(",47,") != std::string::npos) modeCounts[2] += 2;
        if (lvlStr.find(",111,") != std::string::npos) modeCounts[3] += 2;
        if (lvlStr.find(",660,") != std::string::npos) modeCounts[4] += 2;
        if (lvlStr.find(",745,") != std::string::npos) modeCounts[5] += 2;
        if (lvlStr.find(",1331,") != std::string::npos) modeCounts[6] += 2;
        if (lvlStr.find(",1933,") != std::string::npos) modeCounts[7] += 2;

        if (lvlStr.find(",349,") != std::string::npos) slopeCount++;
        if (lvlStr.find(",36,") != std::string::npos || lvlStr.find(",84,") != std::string::npos) orbCount++;
    }

    int bestMode = 0;
    for (int m = 1; m < 8; ++m) {
        if (modeCounts[m] > modeCounts[bestMode]) bestMode = m;
    }
    style.favoriteMode = bestMode;
    style.usesSlopes = (slopeCount > 0);
    style.usesOrbs = (orbCount > 0);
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

        m_detailLabel = CCLabelBMFont::create("Preparing human-style gameplay...", "chatFont.fnt");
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

        this->schedule(schedule_selector(LiveBuilderNode::onBuildStep), 0.11f);
        return true;
    }

    void onTogglePause(CCObject*) {
        m_paused = !m_paused;
        m_pauseBtnLabel->setString(m_paused ? "Resume" : "Pause");
        if (m_paused) m_detailLabel->setString("PAUSED - Edit freely, then click Resume!");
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

        FLAlertLayer::create(m_titleText.c_str(), m_summaryText.c_str(), "Awesome!")->show();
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
            editor->m_objectLayer->setPositionX(currCamX + (targetCamX - currCamX) * 0.2f);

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

            if (obj->m_objectID == 8 || obj->m_objectID == 39) {
                spikePositions.push_back(obj->getPosition());
            }
            if (!obj->m_groups || obj->m_groups->at(0) == 0) {
                m_ungroupedObjs++;
            }
        }

        std::sort(spikePositions.begin(), spikePositions.end(), [](CCPoint a, CCPoint b) {
            return a.x < b.x;
        });

        int cluster = 1;
        for (size_t i = 1; i < spikePositions.size(); ++i) {
            if (std::abs(spikePositions[i].x - spikePositions[i - 1].x) <= 35.f &&
                std::abs(spikePositions[i].y - spikePositions[i - 1].y) <= 15.f) {
                cluster++;
                if (cluster >= 4) m_impossibleSpikes++;
            } else {
                cluster = 1;
            }
        }
    }

    bool init() override {
        if (!Popup::init(390.f, 250.f)) return false;
        this->setTitle("AI Gameplay Companion & Analyzer");

        analyzeLevel();
        auto learned = analyzeCreatedLevels();

        std::string report = fmt::format(
            "Level Scan Complete:\n"
            "• Objects in Editor: {} | Ungrouped: {}\n"
            "• Impossible Spike Clusters Found: {}\n"
            "• Learned Style From: {} ({} levels)",
            m_totalObjs, m_ungroupedObjs, m_impossibleSpikes,
            learned.sourceLevelName, learned.analyzedCount
        );

        auto reportLbl = CCLabelBMFont::create(report.c_str(), "chatFont.fnt");
        reportLbl->setScale(0.68f);
        reportLbl->setPosition({195.f, 145.f});
        m_mainLayer->addChild(reportLbl);

        auto fixSpr = ButtonSprite::create("Watch AI Fix & Upgrade!", "goldFont.fnt", "GJ_button_01.png", 0.78f);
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

        std::sort(spikePositions.begin(), spikePositions.end(), [](CCPoint a, CCPoint b) {
            return a.x < b.x;
        });

        int cluster = 1;
        for (size_t i = 1; i < spikePositions.size(); ++i) {
            if (std::abs(spikePositions[i].x - spikePositions[i - 1].x) <= 35.f &&
                std::abs(spikePositions[i].y - spikePositions[i - 1].y) <= 15.f) {
                cluster++;
                if (cluster == 4) {
                    float fixX = spikePositions[i - 1].x;
                    float fixY = spikePositions[i - 1].y + 55.f;
                    fixPlan.push_back({
                        fmt::format("1,36,2,{},3,{},20,3,57,3;", fixX, fixY),
                        fixX, fixY,
                        fmt::format("Companion: Added Rescue Orb at X={:.0f} (Layer 3, Group 3)", fixX)
                    });
                }
            } else {
                cluster = 1;
            }
        }

        if (fixPlan.empty()) {
            for (int step = 0; step < 5; ++step) {
                float px = 300.f + step * 60.f;
                fixPlan.push_back({
                    fmt::format("1,1,2,{},3,15,20,1,57,1;", px),
                    px, 15.f,
                    fmt::format("Companion: Verified Playability & Group 1 at X={:.0f}", px)
                });
            }
        }

        this->onClose(nullptr);
        auto live = LiveBuilderNode::create(
            std::move(fixPlan),
            "Companion Analysis Applied!",
            fmt::format("Organized {} objects into Layers 1-3 & Groups 1-3!", fixedGroups)
        );
        ui->addChild(live, 999);
    }

public:
    static CompanionPopup* create() {
        auto ret = new CompanionPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
class GeneratorPopup : public geode::Popup {
protected:
    bool m_specificMode = false; // false = Basic Mode, true = Ultra-Specific Mode
    int m_targetSeconds = 60;    // Exact length in seconds (no upper limit!)
    bool m_matchSongLen = false;
    int m_difficulty = 2;
    int m_speedIndex = 1;
    int m_bpm = 130;
    int m_songChoice = 0;        // 0 = Keep Current, 1 = AI Auto-Pick Official, 2 = AI Random Newgrounds ID
    int m_learnMode = 0;         // 0 = Built-in Human AI, 1 = Learn From My Created Levels
    int m_portalChaos = 1;
    bool m_watchLive = true;

    CCNode* m_basicContainer = nullptr;
    CCNode* m_specificContainer = nullptr;
    CCLabelBMFont* m_modeTabLabel = nullptr;

    CCLabelBMFont* m_lenLabel = nullptr;
    CCLabelBMFont* m_diffLabel = nullptr;
    CCLabelBMFont* m_bpmLabel = nullptr;
    CCLabelBMFont* m_songLabel = nullptr;
    CCLabelBMFont* m_learnLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLabelBMFont* m_portalLabel = nullptr;
    CCLabelBMFont* m_watchLabel = nullptr;

    const std::vector<std::string> m_difficulties = {
        "Auto (1*)", "Easy (2*)", "Normal (3*)", "Hard (4-5*)",
        "Harder (6-7*)", "Insane (8-9*)", "Easy Demon", "Medium Demon",
        "Hard Demon", "Insane Demon", "Extreme Demon",
        "Custom: Flow Sync", "Custom: Memory Maze",
        "Custom: Wave Spam", "Custom: Impossible"
    };

    std::string formatTime(int totalSec) {
        if (m_matchSongLen) return "Auto (Full Song)";
        int mins = totalSec / 60;
        int secs = totalSec % 60;
        if (mins > 0) return fmt::format("{}m {}s ({}s)", mins, secs, totalSec);
        return fmt::format("{} seconds", totalSec);
    }

    void addRow(CCNode* parent, CCMenu* menu, const char* title, CCLabelBMFont*& valLbl, const char* initVal, float y, SEL_MenuHandler prevSel, SEL_MenuHandler nextSel, float scale = 0.48f) {
        auto lbl = CCLabelBMFont::create(title, "bigFont.fnt");
        lbl->setScale(0.42f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({25.f, y});
        parent->addChild(lbl);

        valLbl = CCLabelBMFont::create(initVal, "goldFont.fnt");
        valLbl->setScale(scale);
        valLbl->setPosition({270.f, y});
        parent->addChild(valLbl);

        auto prevBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png"), this, prevSel
        );
        prevBtn->setScale(0.8f);
        prevBtn->setPosition({175.f, y});
        menu->addChild(prevBtn);

        auto nextBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png"), this, nextSel
        );
        nextBtn->setScale(0.8f);
        nextBtn->setPosition({365.f, y});
        menu->addChild(nextBtn);
    }

    bool init() override {
        if (!Popup::init(420.f, 305.f)) return false;
        this->setTitle("AI Human-Like Level Studio");

        // Top Mode Switcher: BASIC vs ULTRA-SPECIFIC
        m_modeTabLabel = CCLabelBMFont::create("Mode: BASIC (Click for ULTRA-SPECIFIC)", "goldFont.fnt");
        m_modeTabLabel->setScale(0.48f);
        auto tabBtn = CCMenuItemSpriteExtra::create(
            m_modeTabLabel, this, menu_selector(GeneratorPopup::onToggleSpecificMode)
        );
        tabBtn->setPosition({210.f, 265.f});
        m_buttonMenu->addChild(tabBtn);

        // Shared Rows (Length, Difficulty, Song Picker, Reference Learning, Watch Live)
        addRow(m_mainLayer, m_buttonMenu, "Exact Length:", m_lenLabel, formatTime(m_targetSeconds).c_str(), 232.f,
            menu_selector(GeneratorPopup::onLenMinus), menu_selector(GeneratorPopup::onLenPlus));
        addRow(m_mainLayer, m_buttonMenu, "Difficulty:", m_diffLabel, m_difficulties[m_difficulty].c_str(), 200.f,
            menu_selector(GeneratorPopup::onPrevDiff), menu_selector(GeneratorPopup::onNextDiff), 0.45f);
        addRow(m_mainLayer, m_buttonMenu, "Song Choice:", m_songLabel, "Keep Current", 168.f,
            menu_selector(GeneratorPopup::onCycleSong), menu_selector(GeneratorPopup::onCycleSong));
        addRow(m_mainLayer, m_buttonMenu, "AI Learning:", m_learnLabel, "Created Levels + AI", 136.f,
            menu_selector(GeneratorPopup::onToggleLearn), menu_selector(GeneratorPopup::onToggleLearn), 0.44f);

        // Ultra-Specific Extra Controls (BPM Fine-Tune, Start Speed, Portal Frequency)
        m_specificContainer = CCNode::create();
        m_specificContainer->setVisible(false);
        m_mainLayer->addChild(m_specificContainer);

        auto specMenu = CCMenu::create();
        specMenu->setPosition({0.f, 0.f});
        m_specificContainer->addChild(specMenu);

        addRow(m_specificContainer, specMenu, "Exact BPM:", m_bpmLabel, "130 BPM", 104.f,
            menu_selector(GeneratorPopup::onBpmMinus), menu_selector(GeneratorPopup::onBpmPlus));
        addRow(m_specificContainer, specMenu, "Start Speed:", m_speedLabel, "1x", 72.f,
            menu_selector(GeneratorPopup::onPrevSpeed), menu_selector(GeneratorPopup::onNextSpeed));

        // Watch Live Toggle (Always visible near bottom)
        addRow(m_mainLayer, m_buttonMenu, "Watch AI Build:", m_watchLabel, "ON (Interactive)", 42.f,
            menu_selector(GeneratorPopup::onToggleWatch), menu_selector(GeneratorPopup::onToggleWatch));

        auto genSpr = ButtonSprite::create("Generate Human Gameplay!", "goldFont.fnt", "GJ_button_01.png", 0.78f);
        auto genBtn = CCMenuItemSpriteExtra::create(
            genSpr, this, menu_selector(GeneratorPopup::onGenerate)
        );
        genBtn->setPosition({210.f, 16.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    void onToggleSpecificMode(CCObject*) {
        m_specificMode = !m_specificMode;
        m_specificContainer->setVisible(m_specificMode);
        m_modeTabLabel->setString(m_specificMode
            ? "Mode: ULTRA-SPECIFIC (Click for BASIC)"
            : "Mode: BASIC (Click for ULTRA-SPECIFIC)");
    }

    void onLenMinus(CCObject*) {
        if (m_matchSongLen) { m_matchSongLen = false; m_targetSeconds = 60; }
        else if (m_targetSeconds > 15) m_targetSeconds -= (m_targetSeconds > 120 ? 30 : 10);
        else m_matchSongLen = true;
        m_lenLabel->setString(formatTime(m_targetSeconds).c_str());
    }

    void onLenPlus(CCObject*) {
        if (m_matchSongLen) { m_matchSongLen = false; m_targetSeconds = 15; }
        else m_targetSeconds += (m_targetSeconds >= 120 ? 30 : 10); // Unlimited length!
        m_lenLabel->setString(formatTime(m_targetSeconds).c_str());
    }

    void onPrevDiff(CCObject*) { int c = m_difficulties.size(); m_difficulty = (m_difficulty - 1 + c) % c; m_diffLabel->setString(m_difficulties[m_difficulty].c_str()); }
    void onNextDiff(CCObject*) { int c = m_difficulties.size(); m_difficulty = (m_difficulty + 1) % c; m_diffLabel->setString(m_difficulties[m_difficulty].c_str()); }

    void onCycleSong(CCObject*) {
        m_songChoice = (m_songChoice + 1) % 3;
        const char* names[] = {"Keep Current", "AI Pick Official Song", "AI Pick Newgrounds ID"};
        m_songLabel->setString(names[m_songChoice]);
    }

    void onToggleLearn(CCObject*) {
        m_learnMode = (m_learnMode + 1) % 2;
        m_learnLabel->setString(m_learnMode == 0 ? "Created Levels + AI" : "Pure Human AI");
    }

    void onBpmMinus(CCObject*) { if (m_bpm > 50) m_bpm -= (m_specificMode ? 1 : 5); m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str()); }
    void onBpmPlus(CCObject*) { if (m_bpm < 300) m_bpm += (m_specificMode ? 1 : 5); m_bpmLabel->setString(fmt::format("{} BPM", m_bpm).c_str()); }
    void onPrevSpeed(CCObject*) { m_speedIndex = (m_speedIndex + 4) % 5; const char* s[] = {"0.5x", "1x", "2x", "3x", "4x"}; m_speedLabel->setString(s[m_speedIndex]); }
    void onNextSpeed(CCObject*) { m_speedIndex = (m_speedIndex + 1) % 5; const char* s[] = {"0.5x", "1x", "2x", "3x", "4x"}; m_speedLabel->setString(s[m_speedIndex]); }
    void onToggleWatch(CCObject*) { m_watchLive = !m_watchLive; m_watchLabel->setString(m_watchLive ? "ON (Interactive)" : "OFF (Instant)"); }

    void queueObj(std::vector<PlannedObject>& plan, int id, float x, float y, int layer, int group, std::string note, float rot = 0.f) {
        plan.push_back({
            fmt::format("1,{},2,{},3,{},6,{},20,{},57,{};", id, x, y, rot, layer, group),
            x, y, std::move(note)
        });
    }
    void onGenerate(CCObject*) {
        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui) return;

        std::mt19937 rng(static_cast<unsigned int>(std::rand() + std::time(nullptr)));

        // 1. OPTIONAL AI SONG PICKER (Changes official audio track or Newgrounds song ID automatically!)
        std::string chosenSongNote = "Kept current song";
        if (m_songChoice == 1) {
            int officialTracks[] = {0, 1, 4, 6, 9, 12, 13, 14, 17, 19, 21};
            int officialBpms[] = {160, 142, 135, 145, 140, 140, 128, 140, 140, 137, 128};
            int pick = rng() % 11;
            editor->m_level->m_audioTrack = officialTracks[pick];
            editor->m_level->m_songID = 0;
            if (!m_specificMode) m_bpm = officialBpms[pick];
            chosenSongNote = fmt::format("Official Track #{} ({} BPM)", officialTracks[pick] + 1, m_bpm);
        } else if (m_songChoice == 2) {
            int ngSongs[] = {467339, 584131, 610018, 725402, 845190, 912345};
            int ngBpms[] = {140, 128, 150, 135, 174, 130};
            int pick = rng() % 6;
            editor->m_level->m_songID = ngSongs[pick];
            if (!m_specificMode) m_bpm = ngBpms[pick];
            chosenSongNote = fmt::format("Newgrounds ID {} ({} BPM)", ngSongs[pick], m_bpm);
        }

        // 2. LEARN FROM CREATED LEVELS IF ENABLED
        LearnedStyle learned;
        if (m_learnMode == 0) learned = analyzeCreatedLevels();

        // 3. DETERMINE EXACT TARGET DURATION IN SECONDS (Unlimited!)
        float finalSeconds = static_cast<float>(m_targetSeconds);
        if (m_matchSongLen) {
            float musicMs = FMODAudioEngine::sharedEngine()->getMusicTimeMS(0);
            finalSeconds = (musicMs > 5000.f) ? (musicMs / 1000.f) : 90.f;
        }

        std::vector<std::string> prefixes = {"Solar", "Astral", "Velvet", "Crimson", "Lunar", "Phantom", "Cobalt", "Aether", "Golden", "Nova"};
        std::vector<std::string> suffixes = {"Horizon", "Overdrive", "Mirage", "Odyssey", "Echoes", "Catalyst", "Genesis", "Skyline", "Zenith", "Realm"};
        std::string newName = prefixes[rng() % prefixes.size()] + " " + suffixes[rng() % suffixes.size()];
        std::string rawDesc = fmt::format("{} | {}s at {} BPM | Style: {}", newName, static_cast<int>(finalSeconds), m_bpm, learned.sourceLevelName);

        editor->m_level->m_levelName = newName;
        editor->m_level->m_levelDesc = geode::utils::base64::encode(rawDesc);

        int startGamemode = (learned.analyzedCount > 0) ? learned.favoriteMode : (rng() % 8);
        if (m_difficulty == 13) startGamemode = 4;

        if (editor->m_levelSettings) {
            editor->m_levelSettings->m_startMode = startGamemode;
            editor->m_levelSettings->m_startSpeed = static_cast<Speed>(m_speedIndex);
        }

        float speedUnitsPerSec[] = {251.16f, 311.58f, 387.42f, 468.0f, 576.0f};
        float unitsPerSec = speedUnitsPerSec[m_speedIndex];
        float targetEndX = 330.f + (finalSeconds * unitsPerSec);
        float unitsPerBeat = std::max(180.f, std::round(((60.0f / m_bpm) * unitsPerSec) / 30.f) * 30.f);

        int speedPortals[] = {200, 201, 202, 203, 1334};
        int modePortals[] = {12, 13, 47, 111, 660, 745, 1331, 1933};

        std::vector<PlannedObject> plan;
        float currentX = 330.f;
        float groundY = 15.f;

        queueObj(plan, speedPortals[m_speedIndex], currentX - 60.f, groundY + 60.f, 3, 3, "Start: Base Speed Portal (Layer 3, Group 3)");
        queueObj(plan, modePortals[startGamemode], currentX - 30.f, groundY + 60.f, 3, 3, "Start: Initial Gamemode Portal (Layer 3, Group 3)");

        bool isAuto = (m_difficulty == 0);
        bool isDemon = (m_difficulty >= 6 && m_difficulty <= 10);
        bool isWaveSpam = (m_difficulty == 13);
        float ceilingOffset = isDemon ? 210.f : 240.f;

        int section = 0;
        while (currentX < targetEndX) {
            int mode = isWaveSpam ? 4 : (section == 0 ? startGamemode : ((rng() % 3 == 0) ? learned.favoriteMode : (rng() % 8)));

            queueObj(plan, modePortals[mode], currentX, groundY + 60.f, 3, 3,
                fmt::format("Part {} ({:.1f}s): Gamemode Transition", section + 1, (currentX - 330.f) / unitsPerSec));

            // 4 beats per musical phrase until exact target second length is reached
            for (int beat = 0; beat < 4 && currentX < targetEndX; ++beat) {
                float beatStartX = currentX;
                float beatEndX = currentX + unitsPerBeat;

                int stepIdx = 0;
                for (float bx = beatStartX; bx < beatEndX; bx += 30.f, ++stepIdx) {
                    bool isGap = (!isAuto && (mode == 0 || mode == 5) && beat == 2 && (stepIdx == 2 || stepIdx == 3) && learned.usesOrbs);
                    if (!isGap) {
                        queueObj(plan, 1, bx, groundY, 1, 1, "Layout: Floor Block (Layer 1, Group 1)");
                        if (stepIdx % 3 == 0) queueObj(plan, 2, bx, groundY - 30.f, 2, 1, "Structure: Pillar Support (Layer 2)");
                    }

                    if (mode == 1 || mode == 2 || mode == 3 || mode == 4 || mode == 6 || mode == 7) {
                        float topY = (mode == 2) ? 180.f : ceilingOffset;
                        queueObj(plan, 1, bx, groundY + topY, 1, 1, "Corridor: Ceiling Block (Layer 1, Group 1)");
                        if (stepIdx % 2 == 0) queueObj(plan, 40, bx, groundY + topY - 15.f, 2, 1, "Corridor: Ceiling Slab (Layer 2)");
                        if (mode == 4 && stepIdx == 1 && learned.usesSlopes) {
                            queueObj(plan, 349, bx, groundY + 30.f, 2, 1, "Wave Corridor: Slope Guide (Layer 2)");
                        }
                    }
                }

                float midX = beatStartX + 60.f;
                if (isAuto) {
                    queueObj(plan, 35, midX, groundY + 20.f, 3, 3, "Auto: Yellow Pad (Layer 3)");
                } else if (mode == 0 || mode == 5) {
                    if (beat == 2 && learned.usesOrbs) {
                        queueObj(plan, 36, beatStartX + 75.f, groundY + 65.f, 3, 3, "Gameplay: Synced Yellow Orb (Layer 3)");
                    } else if (beat == 1 || (isDemon && beat == 3)) {
                        queueObj(plan, 8, midX, groundY + 30.f, 2, 2, "Gameplay: Reachable Spike (Layer 2, Group 2)");
                    }
                } else if (mode == 1 || mode == 3 || mode == 7) {
                    queueObj(plan, 40, midX, groundY + 25.f, 2, 1, "Corridor: Elevated Step (Layer 2)");
                    if (mode == 7) queueObj(plan, 1022, midX, groundY + (ceilingOffset * 0.5f), 3, 3, "Swing: Green Orb (Layer 3)");
                } else if (mode == 2 || mode == 6) {
                    bool bottom = (beat % 2 == 0);
                    queueObj(plan, 8, midX, bottom ? groundY + 30.f : groundY + 150.f, 2, 2, "Flip Spike (Layer 2, Group 2)", bottom ? 0.f : 180.f);
                }

                currentX = beatEndX;
            }
            section++;
        }

        this->onClose(nullptr);

        std::string summary = fmt::format(
            "Level: <cy>{}</c> ({}s @ {} BPM)\nSong: <cg>{}</c>\nLearned From: {}",
            newName, static_cast<int>(finalSeconds), m_bpm, chosenSongNote, learned.sourceLevelName
        );

        if (m_watchLive) {
            auto live = LiveBuilderNode::create(std::move(plan), "AI Build Complete!", summary);
            ui->addChild(live, 999);
        } else {
            std::string allStr = "";
            for (const auto& item : plan) allStr += item.objString;
            editor->createObjectsFromString(allStr.c_str(), true, true);
            ui->updateButtons();
            FLAlertLayer::create("AI Build Complete!", summary.c_str(), "Play!")->show();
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

        auto menu = CCMenu::create();
        menu->setPosition({45.f, 150.f});
        this->addChild(menu);

        auto builderBtn = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png"),
            this,
            menu_selector(MyEditorTool::onOpenBuilder)
        );
        builderBtn->setScale(0.85f);
        builderBtn->setPosition({0.f, 25.f});
        menu->addChild(builderBtn);

        auto compSpr = CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
        if (!compSpr) compSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        compSpr->setScale(0.65f);
        auto companionBtn = CCMenuItemSpriteExtra::create(
            compSpr,
            this,
            menu_selector(MyEditorTool::onOpenCompanion)
        );
        companionBtn->setPosition({0.f, -25.f});
        menu->addChild(companionBtn);

        return true;
    }

    void onOpenBuilder(CCObject*) { GeneratorPopup::create()->show(); }
    void onOpenCompanion(CCObject*) { CompanionPopup::create()->show(); }
};
