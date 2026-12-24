#include <Geode/Geode.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/EndLevelLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <algorithm>
#include <chrono>
#include <climits>

using namespace geode::prelude;

namespace {
    enum class Btn { None, Ok, Up, Down, Left, Right, Start };
    enum class Phase { Begin, Move, End };

    CCPoint g_pos = {-1.f, -1.f}; // posición del cursor
    bool g_touching = false;      // hay un toque simulado activo
    bool g_held[4] = {};          // 1 = salto, 2 = izquierda, 3 = derecha

    constexpr int NO_CODE = INT_MIN;

    Btn toButton(enumKeyCodes key) {
        // Botón que asignaste como OK manteniéndolo pulsado
        if (static_cast<int>(key) == Mod::get()->getSavedValue<int>("codigo-ok", NO_CODE)) {
            return Btn::Ok;
        }
        switch (key) {
            case KEY_Enter: case KEY_Space: case CONTROLLER_A: return Btn::Ok;
            case KEY_Up: case CONTROLLER_Up: return Btn::Up;
            case KEY_Down: case CONTROLLER_Down: return Btn::Down;
            case KEY_Left: case CONTROLLER_Left: return Btn::Left;
            case KEY_Right: case CONTROLLER_Right: return Btn::Right;
            case CONTROLLER_Start: return Btn::Start;
            default: return Btn::None;
        }
    }

    // Jugando: sin pausa y sin pantalla de nivel completado
    bool inGameplay() {
        auto pl = PlayLayer::get();
        if (!pl || pl->m_isPaused) return false;
        auto scene = CCDirector::get()->getRunningScene();
        return !pl->getChildByType<EndLevelLayer>(0)
            && !(scene && scene->getChildByType<EndLevelLayer>(0));
    }

    CCNode* findCursor() {
        auto scene = CCDirector::get()->getRunningScene();
        return scene ? scene->getChildByID("cursor"_spr) : nullptr;
    }

    void removeCursor() {
        if (auto cursor = findCursor()) cursor->removeFromParent();
    }

    // Se recrea en cada pulsación para quedar encima de las ventanas
    void drawCursor() {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;
        removeCursor();
        auto dot = CCDrawNode::create();
        dot->drawDot(CCPointZero, 8.f, ccc4f(0.f, 0.f, 0.f, 1.f));
        dot->drawDot(CCPointZero, 6.f, ccc4f(1.f, 0.9f, 0.f, 1.f));
        dot->setPosition(g_pos);
        dot->setID("cursor"_spr);
        scene->addChild(dot, 10000);
    }

    // Simula un dedo en la posición del cursor
    void touch(Phase phase, double time) {
        auto director = CCDirector::get();
        auto view = director->getOpenGLView();
        auto ui = director->convertToUI(g_pos);
        auto rect = view->getViewPortRect();
        int id = 1337;
        float x = ui.x * view->getScaleX() + rect.origin.x;
        float y = ui.y * view->getScaleY() + rect.origin.y;
        switch (phase) {
            case Phase::Begin: view->handleTouchesBegin(1, &id, &x, &y, time); break;
            case Phase::Move: view->handleTouchesMove(1, &id, &x, &y, time); break;
            case Phase::End: view->handleTouchesEnd(1, &id, &x, &y, time); break;
        }
    }

    // Si no se reconoce tu botón OK: mantenlo 1 segundo y suéltalo
    void learnOk(KeyboardInputData const& data) {
        static int pending = NO_CODE;
        static std::chrono::steady_clock::time_point since;
        int code = static_cast<int>(data.key);

        if (data.action == KeyboardInputData::Action::Release) {
            auto held = std::chrono::steady_clock::now() - since;
            if (code == pending && held > std::chrono::milliseconds(800)) {
                Mod::get()->setSavedValue("codigo-ok", code);
                Notification::create("Boton asignado como OK", NotificationIcon::Success)->show();
            }
            pending = NO_CODE;
        } else if (code != pending) {
            pending = code;
            since = std::chrono::steady_clock::now();
            Notification::create(fmt::format(
                "Boton {}: mantenlo 1 s para usarlo como OK", code
            ))->show();
        }
    }

    // Devuelve true si el mod se queda con la tecla
    bool handleKey(KeyboardInputData const& data) {
        auto btn = toButton(data.key);
        bool press = data.action == KeyboardInputData::Action::Press;
        bool release = data.action == KeyboardInputData::Action::Release;

        if (btn == Btn::None) {
            if (data.key != KEY_Escape) learnOk(data);
            return false; // Atrás y demás siguen funcionando normal
        }

        int game = (btn == Btn::Ok || btn == Btn::Up) ? 1
                 : btn == Btn::Left ? 2
                 : btn == Btn::Right ? 3 : 0;

        if (release) {
            if (btn == Btn::Ok && g_touching) {
                g_touching = false;
                touch(Phase::End, data.timestamp);
                if (inGameplay()) removeCursor();
            } else if (g_held[game]) {
                g_held[game] = false;
                if (auto pl = PlayLayer::get()) pl->handleButton(false, game, true);
            }
            return true;
        }

        if (inGameplay()) {
            removeCursor();
            if (press && game) {
                g_held[game] = true;
                PlayLayer::get()->handleButton(true, game, true);
            } else if (press) {
                PlayLayer::get()->pauseGame(false); // abajo o Start
            }
            return true;
        }

        // Menús: mover el cursor
        bool visible = findCursor() != nullptr;
        auto win = CCDirector::get()->getWinSize();
        if (g_pos.x < 0.f) g_pos = ccp(win.width / 2, win.height / 2);

        float step = Mod::get()->getSettingValue<int64_t>("velocidad-cursor")
                   * (press ? 1.f : 2.f); // más rápido si se mantiene
        if (btn == Btn::Up) g_pos.y += step;
        if (btn == Btn::Down) g_pos.y -= step;
        if (btn == Btn::Left) g_pos.x -= step;
        if (btn == Btn::Right) g_pos.x += step;
        g_pos.x = std::clamp(g_pos.x, 1.f, win.width - 1.f);
        g_pos.y = std::clamp(g_pos.y, 1.f, win.height - 1.f);
        drawCursor();

        if (g_touching) {
            touch(Phase::Move, data.timestamp); // arrastrar
        } else if (btn == Btn::Ok && press && visible) {
            g_touching = true;
            touch(Phase::Begin, data.timestamp);
        }
        return true;
    }
}

class $modify(PauseLayer) {
    void onResume(CCObject* sender) {
        removeCursor();
        PauseLayer::onResume(sender);
    }
};

$execute {
    KeyboardInputEvent().listen([](KeyboardInputData const& data) {
        return handleKey(data) ? ListenerResult::Stop : ListenerResult::Propagate;
    }).leak();
}
