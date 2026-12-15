// Pines de la LCDWIKI ES3C40P (ESP32-S3) y de lo que se le cablea.
//
// Los pines del panel (TFT_MOSI/MISO/SCLK/CS/DC/BL) NO se declaran aqui: los
// define platformio.ini como flags -D para que TFT_eSPI los vea. Aqui solo van
// los perifericos de la aplicacion.
//
// La placa solo saca CUATRO GPIO libres en su conector de expansion: 2, 3, 14 y
// 21. Todo lo demas cuelga del bus I2C del conector IIC, que es el MISMO del
// tactil y del codec de audio (en el esquema: CTP_SCL / IIC_SCL / AU_SCL).
#pragma once

#include <Arduino.h>

namespace pins {

// ---- Conector de expansion -------------------------------------------------

// TEMT6000. Tiene que ser ADC1 (GPIO1-10): el ADC2 no se puede leer con el
// WiFi encendido. Alimentar el modulo a 3V3, no a 5 V: a 5 V su salida pasa de
// 3,3 V a plena luz.
constexpr uint8_t kLightSensor = 2;

// Boton fisico de cambio de pantalla. Pulsador entre el pin y GND, con el
// pull-up INTERNO (el S3 lo tiene en todos estos pines, a diferencia del
// GPIO35 de la Freenove).
//
// NUNCA cablearlo a 5 V. En MultyDeskETS2 eso dejo el pin reposando en 1,25 V,
// en la zona indeterminada del buffer de entrada, y genero ~1000 pulsaciones
// fantasma por segundo (historia completa en el Pins.h de MultyDeskETS2).
constexpr uint8_t kKey = 14;

// /INT del PCF8574 de la mochila LCD (pata 13 del chip; la mochila no la saca,
// hay que soldar un cable). Drenador abierto: va con el pull-up interno. Si no
// esta soldada, los encoders se leen por sondeo.
constexpr uint8_t kExpanderInt = 21;

// GPIO3 queda libre. Es pin de strapping de la fuente de JTAG, inocuo salvo que
// se queme el eFuse correspondiente.

// ---- Bus I2C compartido ----------------------------------------------------
// FT6336U (0x38), ES8311 (0x18), HTU21D (0x40), PCF8574 (0x27 o 0x3F).
constexpr uint8_t kI2cSda = 16;
constexpr uint8_t kI2cScl = 15;

// ---- Tactil FT6336U --------------------------------------------------------
constexpr uint8_t kTouchRst = 18;
constexpr uint8_t kTouchInt = 17;

// ---- Audio: ES8311 + amplificador -----------------------------------------
constexpr uint8_t kI2sMclk = 4;
constexpr uint8_t kI2sBclk = 5;
constexpr uint8_t kI2sLrck = 7;
// OJO: la tabla de LCDWIKI llama I2S_DO al GPIO6 e I2S_DI al GPIO8, pero desde
// el punto de vista del CODEC. VERIFICADO en la placa (15-dic-2026): el ESP32
// tiene que SACAR los datos por el GPIO8 (entra en DSDIN del ES8311); por el 6
// no suena nada. El 6 es la salida del microfono (ASDOUT).
constexpr uint8_t kI2sDout = 8;  // ESP32 -> codec (altavoz)
constexpr uint8_t kI2sDin = 6;   // codec -> ESP32 (microfono, sin usar)
constexpr uint8_t kAmpEnable = 1;  // ACTIVO BAJO

// ---- Otros de la placa -----------------------------------------------------
constexpr uint8_t kRgbLed = 42;      // WS2812 integrado
constexpr uint8_t kBatteryAdc = 9;   // divisor de la bateria

}  // namespace pins
