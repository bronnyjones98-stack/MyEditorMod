#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <random>
#include <string>

using namespace geode::prelude;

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

    // Helper to append a GD object to a level string: "1,id,2,x,3,y;"
    void addObj(std::string& levelStr, int id, float x, float y, float rot = 0.f) {
        levelStr += fmt::format("1,{},2,{},3,{},6,{};", id, x, y, rot);
    }

    void onMyToolButton(CCObject*) {
        auto editor = LevelEditorLayer::get();
        if (!editor) return;

        // Grab the current song file name for beat/seed variation
        std::string songFile = editor->m_level->getAudioFileName();
        std::size_t songSeed = std::hash<std::string>{}(songFile);
        std::mt19937 rng(static_cast<unsigned int>(songSeed + std::rand()));

        std::string generatedObjects = "";
        float currentX = 300.f; // Start slightly past spawn
        float groundY = 15.f;   // Standard ground block center Y (each block is 30x30 units)

        // Build 6 procedural sections mixing gamemodes, portals, pads, and spikes
        for (int section = 0; section < 6; ++section) {
            int mode = rng() % 3; // 0 = Cube, 1 = Ship, 2 = Wave

            if (mode == 0) {
                // CUBE SECTION: Ground platforms, spikes, and yellow jump orbs (ID 36)
                addObj(generatedObjects, 12, currentX, groundY + 60.f); // Cube Portal (ID 12)
                for (int step = 0; step < 8; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY); // Standard Block (ID 1)
                    if (step == 3 || step == 6) {
                        addObj(generatedObjects, 8, currentX, groundY + 30.f); // Spike (ID 8)
                    } else if (step == 4) {
                        addObj(generatedObjects, 36, currentX, groundY + 75.f); // Yellow Orb (ID 36)
                    }
                    currentX += 30.f;
                }
            } else if (mode == 1) {
                // SHIP SECTION: Speed portal + floor and ceiling corridor
                addObj(generatedObjects, 13, currentX, groundY + 60.f);  // Ship Portal (ID 13)
                addObj(generatedObjects, 201, currentX, groundY + 120.f); // 1x Speed Portal (ID 201)
                for (int step = 0; step < 10; ++step) {
                    addObj(generatedObjects, 1, currentX, groundY);         // Floor
                    addObj(generatedObjects, 1, currentX, groundY + 210.f); // Ceiling
                    if (step % 4 == 2) {
                        addObj(generatedObjects, 8, currentX, groundY + 30.f); // Floor spike
                    }
                    currentX += 30.f;
                }
            } else {
                // WAVE SECTION: Fast speed portal + sloped corridor
                addObj(generatedObjects, 660, currentX, groundY + 60.f); // Wave Portal (ID 660)
                addObj(generatedObjects, 202, currentX, groundY + 120.f); // 2x Speed Portal (ID 202)
                for (int step = 0; step < 10; ++step) {
                    float waveOffset = (step % 4 < 2) ? 30.f : 0.f;
                    addObj(generatedObjects, 1, currentX, groundY + waveOffset);
                    addObj(generatedObjects, 1, currentX, groundY + 180.f + waveOffset);
                    currentX += 30.f;
                }
            }
            currentX += 60.f; // Breathing room between portals
        }

        // Spawn all generated objects into the editor at once and update UI
        editor->createObjectsFromString(generatedObjects.c_str(), true, true);
        this->updateButtons();

        FLAlertLayer::create(
            "Procedural Level Generated!",
            fmt::format("Built 6 mixed gamemode sections synced to:\n<cy>{}</c>", songFile),
            "Awesome"
        )->show();
    }
};
