#include "deck/Actions.h"

#include "core/Events.h"
#include "net/NetTask.h"
#include "usb/UsbHid.h"

namespace deck {

bool runLocal(const Action& action) {
  switch (action.type) {
    case ActionType::Hotkey:
      Serial.printf("[deck] tecla %s (mods=0x%02X uso=0x%02X)\n", action.arg, action.mods,
                    action.code);
      usbhid::tapKey(action.mods, uint8_t(action.code));
      return true;
    case ActionType::Media:
      Serial.printf("[deck] multimedia 0x%03X\n", action.code);
      usbhid::tapMedia(action.code);
      return true;
    case ActionType::Mqtt: {
      UiCommand cmd{};
      cmd.type = UiCommandType::PublishDeck;
      strlcpy(cmd.payload, action.arg, sizeof(cmd.payload));
      const bool queued = net::sendCommand(cmd);
      Serial.printf("[deck] mqtt '%s'%s\n", cmd.payload, queued ? "" : " (cola llena)");
      return true;
    }
    case ActionType::Page:
    case ActionType::Launch:
    case ActionType::Text:
    case ActionType::None:
      return false;
  }
  return false;
}

}  // namespace deck
