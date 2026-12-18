#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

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

    void onMyToolButton(CCObject*) {
        FLAlertLayer::create(
            "My Editor Tool",
            "Your custom level editor button works!",
            "OK"
        )->show();
    }
};
