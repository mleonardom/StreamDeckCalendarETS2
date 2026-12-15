// Decide cual de las tres pantallas manda.
//
// Solo la DECISION vive aqui; el trasiego de widgets lo hace main.cpp. Asi la
// politica -- que es donde estan los criterios discutibles -- se lee de un
// vistazo y se puede cambiar sin tocar el cableado de la interfaz.
//
// Criterios acordados:
//
//   - El juego arranca -> TABLERO, sin retardo y desde CUALQUIER pantalla,
//     incluido el deck. Igual que en MultyDeskETS2.
//   - La PAUSA no cuenta como fin de partida: abrir el mapa o el menu no cambia
//     la pantalla.
//   - Tras kFallbackMs seguidos sin juego (60 s) se vuelve a la pantalla DE LA
//     QUE SE VINO (calendario o deck), no siempre al calendario. Si estabas en
//     el deck cuando arrancaste el juego, al cerrarlo vuelves al deck.
//   - El boton fisico recorre Calendario -> Tablero -> Deck y CONGELA la
//     decision automatica hasta la siguiente transicion real del enlace.
//     Asi se puede usar el deck a media partida sin que el tablero lo eche.
#pragma once

#include <Arduino.h>

#include "model/Ets2State.h"

enum class AppMode : uint8_t {
  Calendar,   // calendario, reloj, clima, escenas
  Dashboard,  // tablero de camion
  Deck,       // botonera configurable
};

const char* modeName(AppMode m);

class ModeManager {
 public:
  // `startInDashboard` permite arrancar directamente en el tablero si el
  // enlace ya estaba vivo (p.ej. tras un reinicio a media partida).
  void begin(bool startInDashboard);

  // Llamar en cada vuelta del bucle de interfaz. Devuelve true si el modo
  // acaba de cambiar, que es cuando hay que repintar la pantalla entera.
  bool tick(LinkState link, uint32_t now);

  // Boton fisico: pasa a la siguiente pantalla y desactiva el automatismo
  // hasta la siguiente transicion real del enlace.
  void cycle();

  AppMode mode() const { return _mode; }
  bool isManual() const { return _manual; }

  // Cuanto lleva el enlace sin dar juego, en ms. 0 si esta dando juego.
  uint32_t idleMs(uint32_t now) const {
    return _gameSince == 0 ? (now - _idleSince) : 0;
  }

 private:
  // El juego "esta vivo" tanto conduciendo como en pausa: la pausa es parte de
  // jugar, no el final de la partida.
  static bool gameAlive(LinkState l) {
    return l == LinkState::Driving || l == LinkState::Paused;
  }

  void _set(AppMode m);

  static constexpr uint32_t kFallbackMs = 60000;

  AppMode _mode = AppMode::Calendar;
  // Ultima pantalla que no era el tablero: a donde se vuelve al cerrar el juego.
  AppMode _home = AppMode::Calendar;
  bool _manual = false;
  LinkState _lastLink = LinkState::Boot;
  uint32_t _idleSince = 0;  // desde cuando no hay juego
  uint32_t _gameSince = 0;  // desde cuando lo hay (0 = no lo hay)
};
