#include <Geode/Geode.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/EndLevelLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <algorithm>
#include <chrono>
#include <climits>

using namespace geode::prelude;

namespace {
    using Clock = std::chrono::steady_clock;

    enum class Btn { None, Ok, Up, Down, Left, Right, Start };
    enum class Phase { Begin, Move, End };

    constexpr int NO_CODE = INT_MIN;

    CCPoint g_pos = {-1.f, -1.f}; // posición del puntero
    bool g_held[4] = {};          // 1 = salto, 2 = izquierda, 3 = derecha
    bool g_scroll = false;        // modo desplazar
    bool g_okDown = false;        // OK mantenido en un menú
    bool g_okUsed = false;        // esta pulsación ya no debe hacer clic
    bool g_touching = false;      // arrastre con OK + flechas
    Clock::time_point g_okSince;

    // Toque automático: clic (dy = 0) o deslizamiento vertical
    struct Gesture {
        bool active = false;
        int frame = 0;
        CCPoint from;
        float dy = 0.f;
        double time = 0.0;
    } g_gesture;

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

    // Deja el puntero por encima de ventanas, popups y menús
    void raiseCursor() {
        auto cursor = findCursor();
        if (!cursor) return;
        auto scene = cursor->getParent();
        auto children = scene->getChildren();
        int top = 0;
        for (unsigned int i = 0; i < children->count(); i++) {
            auto child = static_cast<CCNode*>(children->objectAtIndex(i));
            if (child != cursor) top = std::max(top, child->getZOrder());
        }
        if (cursor->getZOrder() <= top && top < INT_MAX) {
            scene->reorderChild(cursor, top + 1);
        }
    }

    void drawCursor() {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;
        removeCursor();
        auto dot = CCDrawNode::create();
        dot->drawDot(CCPointZero, 8.f, ccc4f(0.f, 0.f, 0.f, 1.f));
        dot->drawDot(CCPointZero, 6.f, g_scroll
            ? ccc4f(0.f, 0.9f, 1.f, 1.f)    // celeste: desplazar
            : ccc4f(1.f, 0.9f, 0.f, 1.f));  // amarillo: puntero
        dot->setPosition(g_pos);
        dot->setID("cursor"_spr);
        scene->addChild(dot);
        raiseCursor();
    }

    // Simula un dedo en la pantalla
    void sendTouch(Phase phase, CCPoint pos, double time) {
        auto director = CCDirector::get();
        auto view = director->getOpenGLView();
        auto ui = director->convertToUI(pos);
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

    void startGesture(float dy, double time) {
        if (g_gesture.active || g_touching) return;
        g_gesture = Gesture{true, 0, g_pos, dy, time};
        sendTouch(Phase::Begin, g_pos, time);
    }

    // Avanza el toque un paso en cada cuadro
    void stepGesture(float dt) {
        if (!g_gesture.active) return;
        g_gesture.time += dt;
        int frame = ++g_gesture.frame;
        bool swipe = g_gesture.dy != 0.f;
        float part = std::min(frame / 6.f, 1.f);
        CCPoint pos = ccp(g_gesture.from.x, g_gesture.from.y + g_gesture.dy * part);
        // Al deslizar espera quieto antes de soltar, para no salir disparado
        if (frame >= (swipe ? 10 : 2)) {
            g_gesture.active = false;
            sendTouch(Phase::End, pos, g_gesture.time);
        } else if (swipe) {
            sendTouch(Phase::Move, pos, g_gesture.time);
        }
    }

    void setScrollMode(bool on) {
        g_scroll = on;
        drawCursor();
        Notification::create(on ? "Desplazar: usa arriba y abajo" : "Modo puntero")->show();
    }

    void onFrame(float dt) {
        stepGesture(dt);
        // OK mantenido: cambiar entre puntero y desplazar
        if (g_okDown && !g_okUsed && Clock::now() - g_okSince > std::chrono::milliseconds(600)) {
            g_okUsed = true;
            setScrollMode(!g_scroll);
        }
        if (!findCursor()) return;
        if (inGameplay()) removeCursor();
        else raiseCursor();
    }

    // Si no se reconoce tu botón OK: mantenlo 1 segundo y suéltalo
    void learnOk(KeyboardInputData const& data) {
        static int pending = NO_CODE;
        static Clock::time_point since;
        int code = static_cast<int>(data.key);

        if (data.action == KeyboardInputData::Action::Release) {
            if (code == pending && Clock::now() - since > std::chrono::milliseconds(800)) {
                Mod::get()->setSavedValue("codigo-ok", code);
                Notification::create("Boton asignado como OK", NotificationIcon::Success)->show();
            }
            pending = NO_CODE;
        } else if (code != pending) {
            pending = code;
            since = Clock::now();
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
            if (g_held[game]) {
                g_held[game] = false;
                if (auto pl = PlayLayer::get()) pl->handleButton(false, game, true);
            } else if (btn == Btn::Ok && g_okDown) {
                g_okDown = false;
                if (g_touching) {
                    g_touching = false; // fin del arrastre
                    sendTouch(Phase::End, g_pos, data.timestamp);
                } else if (!g_okUsed) {
                    if (g_scroll) setScrollMode(false);
                    else startGesture(0.f, data.timestamp); // clic
                }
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

        // Menús
        bool visible = findCursor() != nullptr;
        auto win = CCDirector::get()->getWinSize();
        if (g_pos.x < 0.f) g_pos = ccp(win.width / 2, win.height / 2);

        if (btn == Btn::Ok) {
            if (press && !g_okDown) {
                g_okDown = true;
                g_okUsed = !visible; // la primera pulsación solo muestra el puntero
                g_okSince = Clock::now();
                drawCursor();
            }
            return true;
        }

        if (g_scroll && (btn == Btn::Up || btn == Btn::Down)) {
            // Como la rueda del mouse: abajo muestra lo que está más abajo
            if (!visible) drawCursor();
            float distance = win.height * 0.28f;
            startGesture(btn == Btn::Down ? distance : -distance, data.timestamp);
            return true;
        }

        // OK mantenido + flechas: arrastrar (si el control lo permite)
        if (g_okDown && !g_touching && !g_scroll && !g_gesture.active) {
            g_touching = true;
            g_okUsed = true;
            sendTouch(Phase::Begin, g_pos, data.timestamp);
        }

        float step = Mod::get()->getSettingValue<int64_t>("velocidad-cursor")
                   * (press ? 1.f : 2.f); // más rápido si se mantiene
        if (btn == Btn::Up) g_pos.y += step;
        if (btn == Btn::Down) g_pos.y -= step;
        if (btn == Btn::Left) g_pos.x -= step;
        if (btn == Btn::Right) g_pos.x += step;
        g_pos.x = std::clamp(g_pos.x, 1.f, win.width - 1.f);
        g_pos.y = std::clamp(g_pos.y, 1.f, win.height - 1.f);
        drawCursor();

        if (g_touching) sendTouch(Phase::Move, g_pos, data.timestamp);
        return true;
    }
}

class $modify(CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);
        onFrame(dt);
    }
};

$execute {
    KeyboardInputEvent().listen([](KeyboardInputData const& data) {
        return handleKey(data) ? ListenerResult::Stop : ListenerResult::Propagate;
    }).leak();
}
