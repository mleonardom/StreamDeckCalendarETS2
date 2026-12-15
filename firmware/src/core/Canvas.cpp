#include "core/Canvas.h"

#include <esp_heap_caps.h>
#include <soc/soc_memory_layout.h>

#include "core/Display.h"

Canvas canvas;

namespace {

// Tamanos de respaldo, por si el heap no diera el bloque contiguo preferido.
// bandHeight() refleja el que se consiguio, y los widgets banderean con ese
// valor, asi que degradar solo cuesta algun blit extra.
struct Size {
  int16_t w, h;
};
constexpr Size kCandidates[] = {
    {Canvas::kPreferredW, Canvas::kPreferredH},
    {Canvas::kPreferredW, 72},
    {Canvas::kPreferredW, 48},
    {288, 48},
    {288, 24},
};

}  // namespace

bool Canvas::begin() {
  if (_ready) return true;

  _spr = new TFT_eSprite(&display::tft);
  _spr->setColorDepth(16);
  // Con PSRAM presente, TFT_eSprite reserva ALLI por defecto. Este sprite se
  // escribe pixel a pixel al dibujar glifos con antialias y la PSRAM octal es
  // varias veces mas lenta para eso: se fuerza la SRAM interna.
  _spr->setAttribute(PSRAM_ENABLE, false);

  // Con eso solo no basta: TFT_eSprite cae entonces a calloc(), y el core
  // trae CONFIG_SPIRAM_USE_MALLOC con umbral de 4 KB, asi que cualquier
  // malloc mayor acaba igual en PSRAM (medido: la PSRAM libre bajaba 67 KB).
  // Se sube el umbral solo mientras se crea el sprite.
  heap_caps_malloc_extmem_enable(256 * 1024);
  for (const Size& c : kCandidates) {
    if (_spr->createSprite(c.w, c.h) != nullptr) {
      _w = c.w;
      _h = c.h;
      _ready = true;
      break;
    }
  }
  heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);

  if (!_ready) {
    Serial.println("[Canvas] FATAL: no se pudo reservar el sprite compartido");
    Serial.printf("[Canvas] heap libre=%u  mayor bloque=%u\n", ESP.getFreeHeap(),
                  heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return false;
  }

  if (_w != kPreferredW || _h != kPreferredH) {
    Serial.printf("[Canvas] AVISO: degradado a %dx%d (se pedia %dx%d)\n", _w, _h,
                  kPreferredW, kPreferredH);
  }
  Serial.printf("[Canvas] sprite %dx%d = %u B en %s | heap libre=%u | mayor bloque=%u\n",
                _w, _h, bufferBytes(),
                esp_ptr_external_ram(_spr->getPointer()) ? "PSRAM (!)" : "SRAM interna",
                ESP.getFreeHeap(),
                heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

  // El sprite hereda el swap de bytes para pushImage de iconos RGB565.
  _spr->setSwapBytes(true);
  return true;
}

TFT_eSprite& Canvas::open(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t bg) {
  if (_open) {
    Serial.println("[Canvas] open() sin commit() previo");
    commit();
  }

  if (w > _w || h > _h) {
    Serial.printf("[Canvas] region %dx%d excede el buffer %dx%d, se recorta\n", w, h, _w,
                  _h);
    if (w > _w) w = _w;
    if (h > _h) h = _h;
  }

  _rx = x;
  _ry = y;
  _rw = w;
  _rh = h;
  _open = true;

  // Solo se limpia el sub-rect en uso, no el buffer entero.
  _spr->fillRect(0, 0, w, h, bg);
  return *_spr;
}

void Canvas::commit() {
  if (!_open) return;
  _spr->pushSprite(_rx, _ry, 0, 0, _rw, _rh);
  _open = false;
}

void Canvas::setFont(const FontDef& font) {
  if (_font == &font) return;  // ya activa: no re-parsear metricas
  if (_font != nullptr) _spr->unloadFont();
  _spr->loadFont(font.data);
  _font = &font;
}
