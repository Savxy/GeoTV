#include <Geode/Geode.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/EndLevelLayer.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <algorithm>
#include <chrono>
#include <climits>

using namespace geode::prelude;

namespace {
    using Clock = std::chrono::steady_clock;

    enum class Btn { None, Ok, Up, Down, Left, Right, Start, Eight };
    enum class Phase { Begin, Move, End };

    constexpr int NO_CODE = INT_MIN;

    CCPoint g_pos = {-1.f, -1.f}; // posición del puntero
    bool g_held[4] = {};          // 1 = salto, 2 = izquierda, 3 = derecha
    bool g_scroll = false;        // modo desplazar
    bool g_okDown = false;        // OK mantenido en un menú
    bool g_okUsed = false;        // esta pulsación ya no debe hacer clic
    bool g_touching = false;      // arrastre con OK + flechas
    Clock::time_point g_okSince;
    bool g_platform = false;      // modo plataforma (8 salta)
    bool g_eightDown = false;     // botón 8 mantenido
    bool g_eightUsed = false;     // esta pulsación ya no cambia de modo
    bool g_eightJump = false;     // el 8 está saltando
    Clock::time_point g_eightSince;

    // Toque automático: clic (delta cero) o deslizamiento
    struct Gesture {
        bool active = false;
        int frame = 0;
        CCPoint from;
        CCPoint delta;
        double time = 0.0;
    } g_gesture;

    Btn toButton(enumKeyCodes key) {
        // Número 8 (fila de números o teclado numérico)
        int code = static_cast<int>(key);
        if (code == 0x38 || code == 0x68) return Btn::Eight;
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
        if (g_pos.x < 0.f) {
            auto win = CCDirector::get()->getWinSize();
            g_pos = ccp(win.width / 2, win.height / 2);
        }
        removeCursor();
        auto dot = CCDrawNode::create();
        bool green = g_platform && !g_scroll;
        auto edge = green ? ccc4f(1.f, 1.f, 1.f, 1.f) : ccc4f(0.f, 0.f, 0.f, 1.f);
        auto fill = g_scroll ? ccc4f(0.f, 0.9f, 1.f, 1.f)  // celeste: desplazar
                  : green ? ccc4f(0.f, 0.4f, 0.f, 1.f)     // verde oscuro: plataforma
                  : ccc4f(1.f, 0.9f, 0.f, 1.f);            // amarillo: puntero
        dot->drawDot(CCPointZero, 8.f, edge);
        dot->drawDot(CCPointZero, 6.f, fill);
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

    void startGesture(CCPoint delta, double time) {
        if (g_gesture.active || g_touching) return;
        g_gesture = Gesture{true, 0, g_pos, delta, time};
        sendTouch(Phase::Begin, g_pos, time);
    }

    // Avanza el toque un paso en cada cuadro
    void stepGesture(float dt) {
        if (!g_gesture.active) return;
        g_gesture.time += dt;
        int frame = ++g_gesture.frame;
        bool swipe = g_gesture.delta.x != 0.f || g_gesture.delta.y != 0.f;
        float part = std::min(frame / 6.f, 1.f);
        CCPoint pos = ccp(
            g_gesture.from.x + g_gesture.delta.x * part,
            g_gesture.from.y + g_gesture.delta.y * part
        );
        // Al deslizar espera quieto antes de soltar, para no salir disparado
        if (frame >= (swipe ? 10 : 2)) {
            g_gesture.active = false;
            sendTouch(Phase::End, pos, g_gesture.time);
        } else if (swipe) {
            sendTouch(Phase::Move, pos, g_gesture.time);
        }
    }

    bool english() {
        return Mod::get()->getSettingValue<std::string>("idioma") == "EN";
    }

    // Texto en el idioma elegido en los ajustes
    char const* txt(char const* es, char const* en) {
        return english() ? en : es;
    }

    void setScrollMode(bool on) {
        g_scroll = on;
        drawCursor();
        Notification::create(on
            ? txt("Desplazar: usa las flechas", "Scroll mode: use the arrows")
            : txt("Modo puntero", "Pointer mode"))->show();
    }

    void setPlatformMode(bool on) {
        g_platform = on;
        if (!inGameplay()) drawCursor();
        Notification::create(on
            ? txt("Plataforma: 8 salta, izquierda y derecha mueven", "Platform mode: 8 jumps, left and right move")
            : txt("Plataforma desactivada", "Platform mode off"))->show();
    }

    // Traduce los nombres de nuestros ajustes dentro de una ventana
    void translateSettings(CCNode* node) {
        if (auto row = typeinfo_cast<SettingNodeV3*>(node)) {
            auto setting = row->getSetting();
            if (std::string_view(setting->getModID()) != std::string_view(Mod::get()->getID())) return;
            char const* name = std::string_view(setting->getKey()) == "idioma"
                ? txt("Idioma", "Language")
                : txt("Velocidad del cursor", "Cursor speed");
            auto label = row->getNameLabel();
            if (std::string_view(label->getString()) != name) label->setString(name);
            return;
        }
        auto children = node->getChildren();
        if (!children) return;
        for (unsigned int i = 0; i < children->count(); i++) {
            translateSettings(static_cast<CCNode*>(children->objectAtIndex(i)));
        }
    }

    void translatePopups() {
        auto scene = CCDirector::get()->getRunningScene();
        auto children = scene ? scene->getChildren() : nullptr;
        if (!children) return;
        for (unsigned int i = 0; i < children->count(); i++) {
            auto child = static_cast<CCNode*>(children->objectAtIndex(i));
            if (typeinfo_cast<FLAlertLayer*>(child)) translateSettings(child);
        }
    }

    void onFrame(float dt) {
        stepGesture(dt);
        // OK mantenido: cambiar entre puntero y desplazar
        if (g_okDown && !g_okUsed && Clock::now() - g_okSince > std::chrono::milliseconds(600)) {
            g_okUsed = true;
            setScrollMode(!g_scroll);
        }
        // 8 mantenido: activar o quitar el modo plataforma
        if (g_eightDown && !g_eightUsed && Clock::now() - g_eightSince > std::chrono::milliseconds(600)) {
            g_eightUsed = true;
            setPlatformMode(!g_platform);
        }
        translatePopups();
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
                Notification::create(
                    txt("Boton asignado como OK", "Button set as OK"), NotificationIcon::Success
                )->show();
            }
            pending = NO_CODE;
        } else if (code != pending) {
            pending = code;
            since = Clock::now();
            Notification::create(english()
                ? fmt::format("Button {}: hold it for 1 s to use it as OK", code)
                : fmt::format("Boton {}: mantenlo 1 s para usarlo como OK", code)
            )->show();
        }
    }

    // Botón 8: mantenerlo cambia de modo; en modo plataforma, salta
    bool handleEight(KeyboardInputData const& data) {
        if (data.action == KeyboardInputData::Action::Release) {
            g_eightDown = false;
            if (!g_eightJump) return false;
            g_eightJump = false;
            if (auto pl = PlayLayer::get()) pl->handleButton(false, 1, true);
            return true;
        }
        if (data.action == KeyboardInputData::Action::Press && !g_eightDown) {
            g_eightDown = true;
            g_eightUsed = false;
            g_eightSince = Clock::now();
            if (g_platform && inGameplay()) {
                g_eightUsed = true; // saltando: mantenerlo no cambia de modo
                g_eightJump = true;
                removeCursor();
                PlayLayer::get()->handleButton(true, 1, true);
            }
        }
        return g_eightJump;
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
        if (btn == Btn::Eight) return handleEight(data);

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
                    else startGesture(CCPointZero, data.timestamp); // clic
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

        if (g_scroll && btn != Btn::Start) {
            // Como la rueda del mouse: cada flecha muestra lo que hay hacia ese lado
            float v = win.height * 0.28f;
            float h = win.width * 0.35f;
            CCPoint delta = btn == Btn::Down ? ccp(0.f, v)
                          : btn == Btn::Up ? ccp(0.f, -v)
                          : btn == Btn::Right ? ccp(-h, 0.f)
                          : ccp(h, 0.f);
            if (!visible) drawCursor();
            startGesture(delta, data.timestamp);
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
