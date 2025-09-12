#include <AL_threading.h>
#include "esp_task_wdt.h"

ALProtocolThreaded alProtocol;
void sendToExtender(int tipo, int ID, String comando) {
  Serial.println("Invio a extender: Tipo " + String(tipo) + ", ID " + String(ID) + ", Comando: " + comando);
  
  // Try using the UART0 method if the extender is connected via UART0
  if (tipo == 2 && ID == 1) {
    alProtocol.invioESPUART0(comando);
    Serial.println("Comando inviato via UART0");
  } else {
    // Fallback to Bluetooth
    alProtocol.invioESPBT(comando);
    Serial.println("Comando inviato via BT");
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("Disabling watchdog completely...");
  esp_task_wdt_deinit();
  
  alProtocol.inizializzazione("master", "ESP32_Master", 1);
  alProtocol.mappaturaPorte(2, 1, -1, -1, 3, 1);
  alProtocol.connectBT("Slave1");
  
  Serial.println("Setup completed, starting main loop...");
}

void loop() {
  Serial.println("Invio comandi (modalità non-bloccante)...");
  
  // Use non-blocking sends instead of invioSicuro
  alProtocol.invioESPBT("LEDON");
  Serial.println("Comando LEDON inviato (non-bloccante)");
  
  delay(3000);
  
  alProtocol.invioESPBT("LEDOFF");
  Serial.println("Comando LEDOFF inviato (non-bloccante)");
  
  delay(3000);
  
  // For extender commands, if you have a direct method
  // Otherwise try invioSicuro with shorter timeout by modifying the library
  Serial.println("Tentativo comando extender...");
  
  // Manual construction of message for extender
  sendToExtender(2, 1, "LEDON");
  delay(3000);
  
  sendToExtender(2, 1, "LEDOFF");
  delay(3000);
  
  Serial.println("=== Fine ciclo ===");
  delay(5000);
}

