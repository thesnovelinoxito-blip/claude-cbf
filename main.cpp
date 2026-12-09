// My Click Between Frames - Android (armeabi-v7a + arm64-v8a)
//
// Problema: en Android el toque llega al hilo de UI, se encola, y el hilo GL
// lo procesa al INICIO del siguiente frame. Para el juego, todos los toques
// del frame anterior "ocurren" a la vez, al final.
//
// Solución:
//  1. CBFTouch (Java) mide la hora real de cada toque en el hilo de UI.
//  2. Cuando el juego recibe ese toque (pushButton/releaseButton) lo emparejamos
//     con su hora real y lo CAPTURAMOS (no lo deja pasar). Así los toques que el
//     juego no usaría (botón de pausa, menús) nunca se convierten en saltos,
//     y el teclado/otros orígenes pasan sin tocar.
//  3. En PlayLayer::update(dt) partimos el frame en segmentos y aplicamos cada
//     toque justo en su instante con handleButton.

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include <algorithm>
#include <deque>
#include <mutex>
#include <vector>

#include "jni_bridge.hpp"

using namespace geode::prelude;

namespace {
    constexpr int64_t MATCH_WINDOW_NS = 120'000'000; // ventana para emparejar toque <-> pushButton
    constexpr int64_t STALE_NS       = 250'000'000;

    std::mutex g_mutex;
    std::deque<cbf::TouchEvent> g_candidates; // llenado por el hilo de UI

    struct Ready { int64_t timeNs; bool down; bool isPlayer1; };
    std::vector<Ready> g_ready; // solo hilo GL

    bool g_inSubstep = false;

    void onTouch(const cbf::TouchEvent& ev) {
        std::lock_guard lock(g_mutex);
        g_candidates.push_back(ev);
        if (g_candidates.size() > 64) g_candidates.pop_front();
    }

    bool enabled() { return Mod::get()->getSettingValue<bool>("enabled"); }
    bool debug()   { return Mod::get()->getSettingValue<bool>("debug"); }

    // Busca el candidato más antiguo del tipo pedido dentro de la ventana.
    bool takeCandidate(bool down, int64_t& outTime) {
        int64_t now = cbf::monotonicNs();
        std::lock_guard lock(g_mutex);
        while (!g_candidates.empty() && now - g_candidates.front().timeNs > MATCH_WINDOW_NS)
            g_candidates.pop_front(); // toques que el juego nunca usó (pausa, menús...)
        for (auto it = g_candidates.begin(); it != g_candidates.end(); ++it) {
            if (it->down == down) {
                outTime = it->timeNs;
                g_candidates.erase(it);
                return true;
            }
        }
        return false;
    }
}

$on_mod(Loaded) {
    cbf::setTouchSink(&onTouch);
    if (!cbf::installTouchBridge()) {
        log::error("CBF: no se pudo instalar el puente; el mod queda inactivo");
    }
}

class $modify(CBFBaseLayer, GJBaseGameLayer) {
    bool pushButton(int button, bool isPlayer1) {
        int64_t t;
        if (!g_inSubstep && enabled() && button == 1 && takeCandidate(true, t)) {
            g_ready.push_back({t, true, isPlayer1});
            return true; // lo aplicamos nosotros en update()
        }
        return GJBaseGameLayer::pushButton(button, isPlayer1);
    }

    bool releaseButton(int button, bool isPlayer1) {
        int64_t t;
        if (!g_inSubstep && enabled() && button == 1 && takeCandidate(false, t)) {
            g_ready.push_back({t, false, isPlayer1});
            return true;
        }
        return GJBaseGameLayer::releaseButton(button, isPlayer1);
    }
};

class $modify(CBFPlayLayer, PlayLayer) {
    void update(float dt) {
        if (g_inSubstep || g_ready.empty() || dt <= 0.f) {
            PlayLayer::update(dt);
            return;
        }

        const int64_t frameEnd = cbf::monotonicNs();
        const int64_t dtNs = int64_t(double(dt) * 1e9);
        const int64_t frameStart = frameEnd - dtNs;

        auto ready = std::move(g_ready);
        g_ready.clear();
        std::stable_sort(ready.begin(), ready.end(),
            [](const Ready& a, const Ready& b) { return a.timeNs < b.timeNs; });

        float done = 0.f;
        g_inSubstep = true;
        for (auto& ev : ready) {
            // Toques viejos (pausa, lag) se aplican al inicio; nunca se pierden.
            int64_t t = std::clamp(ev.timeNs, frameStart, frameEnd);
            float target = float(double(t - frameStart) / double(dtNs)) * dt;
            float step = target - done;
            if (step > 0.f) {
                PlayLayer::update(step);
                done += step;
            }
            this->handleButton(ev.down, 1, ev.isPlayer1);
            if (debug()) {
                log::debug("CBF: {} @ {:.3f} ms dentro del frame",
                    ev.down ? "press" : "release", (t - frameStart) / 1e6);
            }
        }
        if (dt - done > 0.f) PlayLayer::update(dt - done);
        g_inSubstep = false;
    }
};
