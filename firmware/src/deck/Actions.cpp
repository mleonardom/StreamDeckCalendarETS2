#include "deck/Actions.h"

#include "core/Events.h"
#include "net/NetTask.h"
#include "usb/UsbHid.h"

namespace deck {

void run(const Action& action) {
  switch (action.type) {
    case ActionType::Hotkey:
      Serial.printf("[deck] tecla mods=0x%02X uso=0x%02X\n", action.mods, action.code);
      usbhid::tapKey(action.mods, uint8_t(action.code));
      break;
    case ActionType::Media:
      Serial.printf("[deck] multimedia 0x%03X\n", action.code);
      usbhid::tapMedia(action.code);
      break;
    case ActionType::Mqtt: {
      UiCommand cmd{};
      cmd.type = UiCommandType::PublishDeck;
      strlcpy(cmd.payload, action.payload ? action.payload : "", sizeof(cmd.payload));
      const bool queued = net::sendCommand(cmd);
      Serial.printf("[deck] mqtt '%s'%s\n", cmd.payload, queued ? "" : " (cola llena)");
      break;
    }
    case ActionType::Page:  // la resuelve DeckScreen
    case ActionType::None:
      break;
  }
}

}  // namespace deck
