#include "dev/ScreenDump.h"

#include "Layout.h"
#include "core/Display.h"

namespace devdump {
namespace {

// Una fila cada vez: 480 px * 2 B = 960 B de buffer, nada de reservar 300 KB.
uint16_t g_row[layout::kScreenW];

}  // namespace

void dumpScreen() {
  Serial.printf("DUMP %d %d\n", layout::kScreenW, layout::kScreenH);
  Serial.flush();

  for (int16_t y = 0; y < layout::kScreenH; ++y) {
    display::tft.readRect(0, y, layout::kScreenW, 1, g_row);
    // Big-endian para que el lado del PC no tenga que adivinar el orden.
    for (int16_t x = 0; x < layout::kScreenW; ++x) {
      Serial.write(uint8_t(g_row[x] >> 8));
      Serial.write(uint8_t(g_row[x] & 0xFF));
    }
    Serial.flush();
  }

  Serial.println("\nENDDUMP");
  Serial.flush();
}

void testPattern() {
  // Colores conocidos, para averiguar si readRect() devuelve color fiable en
  // este panel o solo sirve para comprobar la geometria.
  static const uint16_t kPatches[] = {0x0000, 0xFFFF, 0xF800, 0x07E0, 0x001F,
                                      0x75B9, 0x2965, 0x6436, 0xE5A9, 0x8410};
  constexpr uint8_t kCount = sizeof(kPatches) / sizeof(kPatches[0]);
  constexpr int16_t kPatchW = layout::kScreenW / kCount;

  Serial.print("PATCHES");
  for (uint8_t i = 0; i < kCount; ++i) {
    display::tft.fillRect(i * kPatchW, 0, kPatchW, 40, kPatches[i]);
    Serial.printf(" %04X", kPatches[i]);
  }
  Serial.printf("\nPATCHW %d\n", kPatchW);
  Serial.flush();
  delay(50);
  dumpScreen();
}

namespace {
CommandHook g_hook = nullptr;
}  // namespace

void setCommandHook(CommandHook hook) { g_hook = hook; }

void poll() {
  while (Serial.available() > 0) {
    const int ch = Serial.read();
    if (ch == 'S' || ch == 's') {
      dumpScreen();
    } else if (ch == 'T' || ch == 't') {
      testPattern();
    } else if (g_hook != nullptr) {
      // Este poll() drena el puerto entero, asi que las ordenes propias de la
      // aplicacion tienen que pasar por aqui o se pierden.
      g_hook(ch);
    }
  }
}

}  // namespace devdump
