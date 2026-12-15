// Cuentas atras de las escenas que llegan con "timer".
//
// Quien las mueve es el bucle de INTERFAZ (core 1), no la tarea de red. Una
// cuenta atras armada tiene que seguir corriendo aunque el broker se caiga: si
// al vencer no hay a quien publicar, eso se ve en el boton, pero la espera no se
// queda colgada de un socket. Es la misma razon por la que el sensor de gas del
// KitchenDisplay se lee en el core 1.
//
// El destino es un instante ABSOLUTO de millis(), no un contador que se va
// restando en cada vuelta: restar acumula el error de cada tick y en cuentas
// largas se nota. Con un destino fijo la deriva es la del cristal y nada mas.
//
// Lo que NO hace: sobrevivir a un reinicio. Una cuenta atras armada se pierde al
// arrancar de nuevo, a proposito -- resucitar en el arranque una orden de apagar
// las luces que alguien dio antes del corte de luz es peor que olvidarla.
#pragma once

#include <Arduino.h>

#include "model/SceneStore.h"

namespace scenetimers {

// Arranca la cuenta atras de una escena. Devuelve false si la escena no trae
// "timer": ese caso se publica al momento y no pasa por aqui.
bool start(uint8_t index, uint32_t now);

// Aborta sin publicar nada. true si de verdad habia una cuenta corriendo.
bool cancel(uint8_t index);

// Se llama al cambiar el juego de escenas. Los indices se renumeran con cada
// payload, asi que una cuenta en marcha dispararia el valor que hubiera caido
// ahora en su hueco.
void cancelAll();

bool active(uint8_t index);

// Segundos que faltan, REDONDEADOS HACIA ARRIBA: con 200 ms por delante se sigue
// mostrando 1, no 0. Un cero en pantalla con la escena todavia sin disparar se
// lee como una averia.
uint16_t remaining(uint8_t index, uint32_t now);

// Fraccion que queda, en milesimas (0..1000). La barra se dibuja con esto y no
// con los segundos: en una cuenta de 30 s cada segundo son 3 px, y a saltos de
// 3 px la barra parece rota.
uint16_t remainingPerMille(uint8_t index, uint32_t now);

// Una vuelta del bucle de interfaz. Devuelve la mascara de bits de las escenas
// cuya cuenta acaba de llegar a cero; esas quedan paradas y es el llamante quien
// publica.
uint8_t tick(uint32_t now);

}  // namespace scenetimers
