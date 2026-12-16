#include "ui/ModeManager.h"

const char* modeName(AppMode m) {
  switch (m) {
    case AppMode::Calendar: return "CALENDARIO";
    case AppMode::Dashboard: return "TABLERO";
    case AppMode::Deck: return "DECK";
    case AppMode::Settings: return "AJUSTES";
  }
  return "?";
}

void ModeManager::begin(bool startInDashboard) {
  _mode = startInDashboard ? AppMode::Dashboard : AppMode::Calendar;
  _home = AppMode::Calendar;
  _manual = false;
  _lastLink = LinkState::Boot;
  _idleSince = millis();
  _gameSince = startInDashboard ? millis() : 0;
}

void ModeManager::_set(AppMode m) {
  _mode = m;
  if (m != AppMode::Dashboard) _home = m;
}

void ModeManager::toggleSettings() {
  if (_mode == AppMode::Settings) {
    closeSettings();
    return;
  }
  _beforeSettings = _mode;
  _mode = AppMode::Settings;  // sin _set(): Ajustes no es un "hogar" al que volver
  _manual = true;
  Serial.println("[modo] -> AJUSTES");
}

void ModeManager::closeSettings() {
  if (_mode != AppMode::Settings) return;
  _mode = _beforeSettings;
  Serial.printf("[modo] ajustes cerrados -> %s\n", modeName(_mode));
}

void ModeManager::cycle(LinkState link) {
  // Con Ajustes abierta, el boton la cierra en vez de avanzar: se vuelve a
  // donde se estaba, que es lo que se espera de un "atras".
  if (_mode == AppMode::Settings) {
    closeSettings();
    return;
  }
  switch (_mode) {
    case AppMode::Calendar:
      _set(dashboardAvailable(link) ? AppMode::Dashboard : AppMode::Deck);
      break;
    case AppMode::Dashboard: _set(AppMode::Deck); break;
    case AppMode::Deck: _set(AppMode::Calendar); break;
    case AppMode::Settings: break;  // atendido arriba
  }
  _manual = true;
  Serial.printf("[modo] boton -> %s (automatismo en pausa)\n", modeName(_mode));
}

bool ModeManager::tick(LinkState link, uint32_t now) {
  const bool alive = gameAlive(link);

  // Se llevan los dos relojes siempre, aunque mande el modo manual: asi al
  // devolver el mando al automatismo la cuenta ya esta hecha y no hay que
  // esperar otros 60 s de mas.
  if (alive) {
    if (_gameSince == 0) _gameSince = now;
  } else {
    if (_gameSince != 0) _idleSince = now;
    _gameSince = 0;
  }

  // Una transicion real del enlace devuelve el mando al automatismo: si el
  // usuario se fue al deck y luego arranca el juego, es que quiere el tablero.
  const bool linkChanged = (link != _lastLink);
  const bool aliveChanged = linkChanged && (gameAlive(_lastLink) != alive);
  _lastLink = link;
  if (_manual && aliveChanged) {
    _manual = false;
    Serial.println("[modo] el enlace cambio: vuelve el automatismo");
  }
  if (_manual) return false;

  AppMode want = _mode;
  if (alive) {
    want = AppMode::Dashboard;
  } else if (_mode == AppMode::Dashboard && now - _idleSince >= kFallbackMs) {
    want = _home;
  }

  if (want == _mode) return false;

  _set(want);
  Serial.printf("[modo] -> %s\n", modeName(_mode));
  return true;
}
