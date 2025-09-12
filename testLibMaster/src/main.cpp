#include <AL_threading.h>

ALProtocolThreaded alProtocol;

void setup() {
  alProtocol.inizializzazione("master", "ESP32_Master", 1);
  alProtocol.mappaturaPorte(-1, -1, -1, -1, 3, 1);
  alProtocol.connectBT("Slave1");
}

void loop() {
  Serial.println("Invio comandi...");
  alProtocol.invioSicuro(3, 1, "LEDON");
  delay(5000);  
  alProtocol.invioSicuro(3, 1, "LEDOFF");
  delay(5000);
  alProtocol.invioESPUART0("LEDON");
  delay(5000);  
  alProtocol.invioESPUART0("LEDOFF");
  delay(5000);
  alProtocol.invioSicuro(3, 2, "LEDON");
  delay(5000);  
  alProtocol.invioSicuro(3, 2, "LEDOFF");
  delay(5000);
}