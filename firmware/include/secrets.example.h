// Copiar a include/secrets.h (que esta en .gitignore) y rellenar.
//
// Hoy el WiFi se configura desde el portal cautivo de WiFiManager, asi que este
// archivo es opcional: solo hace falta si quieres una red de respaldo cableada
// en el binario. NUNCA persistir credenciales en NVS: un binario compilado sin
// secrets.h dejaria guardado un usuario vacio que despues gana a la version
// correcta, y el sintoma (rechazo de conexion) no apunta al codigo.
//
// OJO con la cache de PlatformIO: si compilas, luego creas secrets.h y vuelves
// a compilar, el .o no se regenera porque cuando se compilo el archivo no
// existia y no entro en la lista de dependencias. Hace falta `pio run -t clean`.
#pragma once

// #define ETS2_WIFI_SSID "mi-red"
// #define ETS2_WIFI_PASS "mi-clave"
