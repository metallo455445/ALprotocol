#include <AL_threading.h>

int ledPin = 15;

ALProtocolThreaded alProtocol;

void handleExtenderMessage(String istruzione) {

  if (istruzione == "LEDON") {
    digitalWrite(ledPin, HIGH);   // turn the LED on (HIGH is the voltage level)
  } else if (istruzione == "LEDOFF") {
    digitalWrite(ledPin, LOW);    // turn the LED off by making the voltage LOW
  }
}


void setup() {
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);

  alProtocol.inizializzazione("extender", "Extender1", 1);
  alProtocol.mappaturaPorte(-1, -1, 0, 0, 3, 2, true);
  alProtocol.connectBT("Slave2");
  alProtocol.setMessageHandler(handleExtenderMessage);
  if (alProtocol.initThreading()) {
    Serial.println("Threading inizializzato con successo");
  } else {
    Serial.println("Errore nell'inizializzazione del threading");
  }
}

void loop() {
alProtocol.handleMessages();
  // Altre operazioni del loop principale
  delay(100);

  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 10000) {
    Serial.println("Extender running, waiting for commands...");
    Serial.println("Free heap: " + String(ESP.getFreeHeap()));
    lastStatus = millis();
  }
}