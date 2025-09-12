#include <AL_threading.h>

int ledPin = 13;  // Fixed typo: was "ledPind"

ALProtocolThreaded alProtocol;

void handleSlaveMessage(String istruzione) {
  Serial.println("Received instruction: " + istruzione);
  
  if (istruzione == "LEDON") {
    digitalWrite(ledPin, HIGH);
    Serial.println("LED turned ON");
  } else if (istruzione == "LEDOFF") {
    digitalWrite(ledPin, LOW);
    Serial.println("LED turned OFF");
  } else {
    Serial.println("Unknown instruction: " + istruzione);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);
  
  Serial.println("Initializing slave...");
  alProtocol.inizializzazione("slave", "Slave1", 1); // Slave ID = 1
  // Slave receives from master via BT: tipo=0 (ESPMaster), ID=0
  alProtocol.mappaturaPorte(-1, -1, -1, -1, 0, 0);
  
  alProtocol.setMessageHandler(handleSlaveMessage);
  
  if (alProtocol.initThreading()) {
    Serial.println("Threading initialized successfully");
  } else {
    Serial.println("Error initializing threading");
    return;
  }
}

void loop() {
  alProtocol.handleMessages();
  // NON chiamare processMessages() se usi il threading!
  // Il sistema di threading gestisce automaticamente i messaggi
  delay(100);
  
  // Status ogni 10 secondi
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 10000) {
    Serial.println("Slave running, waiting for commands...");
    Serial.println("Free heap: " + String(ESP.getFreeHeap()));
    lastStatus = millis();
  }
}