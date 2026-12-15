// Estado de camion sembrado para trabajar la interfaz sin WiFi y sin el juego.
// Solo se compila en el entorno ets2-offline (-DSEED_FIXTURES).
//
// Los valores imitan una situacion densa a proposito: casi todos los testigos
// encendidos y todos los numeros con varias cifras, para que la maquetacion se
// verifique en su peor caso y no con ceros.
//
// PENDIENTE: sustituir por una captura real del servidor, con el juego
// corriendo:  curl http://<ip>:25555/api/ets2/telemetry > test/fixtures/driving.json
#pragma once

#include <Arduino.h>

#include "model/Ets2State.h"

namespace fixtures {

inline void seed(Ets2State& s) {
  snprintf(s.truck, sizeof(s.truck), "Scania R 730");
  s.electricOn = true;
  s.isEV = false;

  s.speed = 96;   // por encima del limite: dispara el nivel 2 de la alerta
  s.cruise = 90;
  s.limit = 90;
  s.rpm = 1450;
  s.rpmMax = 2500;
  s.gear = 12;

  s.fuelPct = 62;
  s.fuelRange = 412;
  s.fuelWarn = false;

  s.etaDist = 346;
  s.etaMin = 292;  // 4:52
  s.gameTimeMin = 765;

  s.blinkLeft = true;
  s.blinkRight = false;
  s.airWarn = true;
  s.airEmerg = false;
  s.lowBeam = true;
  s.highBeam = false;
  s.parkingLight = true;
  s.brakeLights = false;
  s.beacon = true;
  s.parkBrake = false;

  // Nace fresco. Sin esto el primer pintado sale degradado a "--" (stamp 0 se
  // interpreta como "nunca llegaron datos"), y como abrir el puerto serie
  // resetea la placa, screenshot.py capturaba justo esa ventana.
  s.stamp = millis();
}

}  // namespace fixtures
