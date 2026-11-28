// VersionEditor - Geode mod for Geometry Dash 2.2091
// Android-first, GitHub Actions ready
// Language: C++20 | Runtime: Geode v6 / GD 2.2091

#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/utils/cocos.hpp>
#include <map>
#include <string>

using namespace geode::prelude;

// Historical major-update object limits (patches ignored)
static const std::map<std::string, int> VERSION_LIMITS = {
    {"1.0", 4000},
    {"1.3", 6000},
    {"1.6", 8000},
    {"1.7", 10000},
    {"1.8", 12000},
    {"1.9", 15000},   // 1.92 was 20000 – we use the classic 1.9 number
    {"2.0", 30000},
    {"2.1", 80000},   // hard limit of 2.1 era
    {"2.2", 0}        // 0 = unlimited
};

static std::string g_currentVersion = "2.2";
static int g_currentLimit = 0; // 0 = unlimited

class VersionPickerPopup : public Popup<> {
protected:
    bool setup() override {
        m_closeBtn->setVisible(true);
        this->setTitle("Select Editor Version");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        float y = 180.f;
        float xLeft = winSize.width / 2 - 110.f;
        float xRight = winSize.width / 2 + 10.f;
        int col = 0;

        for (auto const& [ver, limit] : VERSION_LIMITS) {
            std::string label = ver;
            if (limit == 0) label += " (∞)";
            else label += " (" + std::to_string(limit) + ")";

            auto btn = CCMenuItemSpriteExtra::create(
                ButtonSprite::create(label.c_str(), "bigFont.fnt", "GJ_button_01.png", 0.55f),
                this,
                menu_selector(VersionPickerPopup::onSelect)
            );
            btn->setUserObject(CCString::create(ver));
            btn->setPosition({col == 0 ? xLeft : xRight, y});
            menu->addChild(btn);

            col = 1 - col;
            if (col == 0) y -= 38.f;
        }

        auto currentLabel = CCLabelBMFont::create(
            ("Current: " + g_currentVersion).c_str(), "chatFont.fnt"
        );
        currentLabel->setPosition({winSize.width / 2, 40.f});
        currentLabel->setScale(0.7f);
        m_mainLayer->addChild(currentLabel);

        return true;
    }

    void onSelect(CCObject* sender) {
        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        auto str = static_cast<CCString*>(btn->getUserObject());
        if (!str) return;

        std::string ver = str->getCString();
        g_currentVersion = ver;
        g_currentLimit = VERSION_LIMITS.at(ver);

        Mod::get()->setSavedValue("selected-version", ver);

        std::string msg = "Editor locked to " + ver;
        if (g_currentLimit == 0) msg += "\n(Object limit: unlimited)";
        else msg += "\n(Object limit: " + std::to_string(g_currentLimit) + ")";

        FLAlertLayer::create("Version Editor", msg.c_str(), "OK")->show();
        this->onClose(nullptr);
    }

public:
    static VersionPickerPopup* create() {
        auto ret = new VersionPickerPopup();
        if (ret->initAnchored(280.f, 280.f)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// Button injection into EditorUI
class $modify(MyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // restore last choice
        auto saved = Mod::get()->getSavedValue<std::string>("selected-version", "2.2");
        if (VERSION_LIMITS.contains(saved)) {
            g_currentVersion = saved;
            g_currentLimit = VERSION_LIMITS.at(saved);
        }

        auto spr = EditorButtonSprite::createWithSpriteFrameName(
            "GJ_timeIcon_001.png",
            0.9f,
            EditorBaseColor::Cyan
        );
        if (!spr) {
            spr = ButtonSprite::create("VER", "bigFont.fnt", "GJ_button_02.png", 0.6f);
        }

        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyEditorUI::onVersionButton)
        );
        btn->setID("version-editor-btn"_spr);
        btn->setScale(0.85f);

        // Prefer the playback / top-right menu if NodeIDs is present
        if (auto menu = this->getChildByID("playback-menu")) {
            menu->addChild(btn);
            if (auto layout = typeinfo_cast<AxisLayout*>(menu->getLayout())) {
                menu->updateLayout();
            }
        } else {
            // fallback: create our own small menu
            auto fallback = CCMenu::create();
            fallback->setID("version-editor-menu"_spr);
            fallback->setPosition({CCDirector::sharedDirector()->getWinSize().width - 40.f, 40.f});
            fallback->addChild(btn);
            this->addChild(fallback);
        }

        return true;
    }

    void onVersionButton(CCObject*) {
        VersionPickerPopup::create()->show();
    }
};

// Enforce the limit when placing objects
class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        // apply saved default on editor open
        auto def = Mod::get()->getSettingValue<std::string>("default-version");
        if (VERSION_LIMITS.contains(def)) {
            g_currentVersion = def;
            g_currentLimit = VERSION_LIMITS.at(def);
        }
        return true;
    }

    // Called whenever the object count changes / objects are added
    void updateObjectInfoLabel() {
        LevelEditorLayer::updateObjectInfoLabel();

        if (g_currentLimit > 0 && m_objectCount > g_currentLimit) {
            // Soft enforce: warn + block further placement via a simple flag
            // (full hard-block would require deeper CreateObject hooks)
            static bool warned = false;
            if (!warned) {
                warned = true;
                FLAlertLayer::create(
                    "Version Limit",
                    ("You hit the " + g_currentVersion + " object limit (" +
                     std::to_string(g_currentLimit) + ").\nDelete some objects or switch version.").c_str(),
                    "OK"
                )->show();
            }
        }
    }
};

// Extra safety: intercept the common “create object” path when possible
// (EditorUI has many create paths; this covers the main one)
class $modify(MyEditorUICreate, EditorUI) {
    void onCreateObject(CCObject* sender) {
        if (g_currentLimit > 0) {
            auto lel = LevelEditorLayer::get();
            if (lel && lel->m_objectCount >= g_currentLimit) {
                FLAlertLayer::create(
                    "Limit Reached",
                    ("Cannot place more objects.\n" + g_currentVersion +
                     " limit is " + std::to_string(g_currentLimit) + ".").c_str(),
                    "OK"
                )->show();
                return;
            }
        }
        EditorUI::onCreateObject(sender);
    }
};
