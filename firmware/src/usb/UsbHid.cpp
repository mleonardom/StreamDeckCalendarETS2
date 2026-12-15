#include "usb/UsbHid.h"

#if !ARDUINO_USB_MODE

#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>

namespace {
// Globales: ver la nota de UsbHid.h.
USBHIDKeyboard g_keyboard;
USBHIDConsumerControl g_consumer;
}  // namespace

namespace usbhid {

void begin() {
  g_keyboard.begin();
  g_consumer.begin();
}

bool ready() { return static_cast<bool>(USB); }

void tapKey(uint8_t mods, uint8_t usage) {
  if (!ready()) {
    Serial.println("[hid] USB sin enumerar: tecla descartada");
    return;
  }
  // Cada pressRaw manda un informe: primero los modificadores, luego la
  // tecla, y al final todo arriba. Windows necesita ver la tecla con los
  // modificadores ya pulsados.
  for (uint8_t bit = 0; bit < 8; ++bit) {
    if (mods & (1u << bit)) g_keyboard.pressRaw(0xE0 + bit);
  }
  if (usage != 0) g_keyboard.pressRaw(usage);
  delay(15);
  g_keyboard.releaseAll();
}

void tapMedia(uint16_t usage) {
  if (!ready()) {
    Serial.println("[hid] USB sin enumerar: tecla multimedia descartada");
    return;
  }
  g_consumer.press(usage);
  delay(15);
  g_consumer.release();
}

}  // namespace usbhid

#else  // ARDUINO_USB_MODE=1 (sd-diag): USB-Serial-JTAG, sin HID posible.

namespace usbhid {
void begin() { Serial.println("[hid] entorno sin TinyUSB: la Deck no manda teclas"); }
bool ready() { return false; }
void tapKey(uint8_t mods, uint8_t usage) {
  Serial.printf("[hid] (sin HID) tecla mods=0x%02X uso=0x%02X\n", mods, usage);
}
void tapMedia(uint16_t usage) { Serial.printf("[hid] (sin HID) multimedia 0x%03X\n", usage); }
}  // namespace usbhid

#endif
