// Buffer de lectura sobre un Stream.
//
// Por que existe: el lector de ArduinoJson para Stream hace readBytes(&c, 1)
// por CADA byte mientras escanea la estructura del documento
// (ArduinoJson/Deserialization/Readers/ArduinoStreamReader.hpp:19). Sobre un
// WiFiClient eso son ~8.000 llamadas por sondeo, cada una con su comprobacion
// de timeout contra millis(). Con 512 B de buffer pasan a ser ~16 lecturas del
// socket.
#pragma once

#include <Arduino.h>

class BufferedStream : public Stream {
 public:
  explicit BufferedStream(Stream& source) : _src(source) {}

  int available() override { return int(_len - _pos) + _src.available(); }

  int read() override {
    if (_pos >= _len && !_fill()) return -1;
    ++_consumed;
    return _buf[_pos++];
  }

  int peek() override {
    if (_pos >= _len && !_fill()) return -1;
    return _buf[_pos];
  }

  void flush() override {}
  size_t write(uint8_t) override { return 0; }  // solo lectura

  // Bytes servidos al consumidor. Hace falta para saber cuanto queda del cuerpo
  // y drenarlo antes de reutilizar la conexion.
  size_t consumed() const { return _consumed; }

  // Stream::readBytes hace un read() por byte con comprobacion de timeout; esta
  // version copia bloques del buffer y solo baja al origen cuando se vacia.
  size_t readBytes(char* dest, size_t length) override {
    size_t done = 0;
    while (done < length) {
      if (_pos >= _len && !_fill()) break;
      const size_t chunk = min(length - done, size_t(_len - _pos));
      memcpy(dest + done, _buf + _pos, chunk);
      _pos += chunk;
      done += chunk;
    }
    _consumed += done;
    return done;
  }

 private:
  static constexpr size_t kSize = 512;
  // Plazo para que llegue el siguiente segmento. Generoso comparado con los
  // ~15 ms que tarda el sondeo entero en una LAN: solo entra en juego si la red
  // se atasca de verdad, y aun asi acota lo que puede bloquear la tarea.
  static constexpr uint32_t kTimeoutMs = 300;

  // Se lee SOLO lo que ya hay en el socket, y se espera activamente a que
  // llegue mas hasta agotar el plazo.
  //
  // La version anterior hacia readBytes(buf, 512) a secas. Eso bloquea hasta
  // reunir los 512 bytes o agotar el timeout del Stream, y el cuerpo real llega
  // en varios segmentos TCP: en cuanto quedaba un trozo menor de 512, la
  // llamada devolvia 0 y esta funcion lo tomaba por fin de datos. ArduinoJson
  // veia el documento cortado y devolvia IncompleteInput en uno de cada dos
  // sondeos. No se veia con el juego cerrado porque ese JSON es pequeno y
  // entraba de una sola vez.
  bool _fill() {
    _pos = 0;
    _len = 0;
    const uint32_t deadline = millis() + kTimeoutMs;
    while (int32_t(millis() - deadline) < 0) {
      const int avail = _src.available();
      if (avail > 0) {
        const size_t want = min(size_t(avail), kSize);
        const int got = _src.readBytes(reinterpret_cast<char*>(_buf), want);
        if (got > 0) {
          _len = size_t(got);
          return true;
        }
      }
      if (!_src.available()) delay(1);  // cede el core mientras llega el resto
    }
    return false;
  }

  Stream& _src;
  uint8_t _buf[kSize];
  size_t _pos = 0;
  size_t _len = 0;
  size_t _consumed = 0;
};
