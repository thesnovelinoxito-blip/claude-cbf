#pragma once
#include <cstdint>

namespace cbf {
    // Evento táctil con timestamp real (ns, CLOCK_MONOTONIC).
    struct TouchEvent {
        int64_t timeNs;
        bool down; // true = primer dedo baja, false = último dedo sube
    };

    // Carga el dex, registra el nativo e instala el Window.Callback. Llamar en el hilo principal.
    bool installTouchBridge();

    // Reloj común con el de Java (uptimeMillis / getEventTime).
    int64_t monotonicNs();

    // Los eventos se entregan a este callback (desde el hilo de UI de Android).
    void setTouchSink(void (*sink)(const TouchEvent&));
}
