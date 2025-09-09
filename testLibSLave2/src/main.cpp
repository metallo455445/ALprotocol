#include <AL_threading.h>

int ledPind = 15;

ALProtocolThreaded alProtocol;

void handleExtenderMessage(String istruzione) {

  if (istruzione == "LEDON") {
    digitalWrite(ledPind, HIGH);   // turn the LED on (HIGH is the voltage level)
  } else if (istruzione == "LEDOFF") {
    digitalWrite(ledPind, LOW);    // turn the LED off by making the voltage LOW
  }
}

void setup() {
  pinMode(ledPind, OUTPUT);
  digitalWrite(ledPind, LOW);    // turn the LED off by making the voltage LOW

  alProtocol.inizializzazione("slave", "Slave2", 2);
  alProtocol.mappaturaPorte(-1, -1, -1, -1, 2, 1);
  alProtocol.setMessageHandler(handleExtenderMessage);
  if (alProtocol.initThreading()) {
    Serial.println("Threading inizializzato con successo");
  } else {
    Serial.println("Errore nell'inizializzazione del threading");
  }
}

void loop() {

}