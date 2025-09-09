// AL_Threading_Complete.cpp - Implementation file per ALProtocol con threading - VERSIONE CORRETTA

#include "AL_Threading.h"

// ==================== CONSTRUCTOR & DESTRUCTOR ====================

ALProtocolThreaded::ALProtocolThreaded() {
    SerialEV3 = nullptr;
    isInitialized = false;
    isConnectedBT = false;
    messageTaskHandle = nullptr;          // CORRETTO: era forwardingTaskHandle e processingTaskHandle
    messageTaskActive = false;            // CORRETTO: era forwardingActive e processingActive
    userMessageHandler = nullptr;
    
    // Inizializza queue e mutex
    messageQueue = xQueueCreate(10, sizeof(DeviceMessage));  // CORRETTO: era ExtenderMessage
    serialMutex = xSemaphoreCreateMutex();
}

ALProtocolThreaded::~ALProtocolThreaded() {
    stopThreading();
    if (SerialEV3 != nullptr) {
        delete SerialEV3;
    }
    if (messageQueue) {
        vQueueDelete(messageQueue);
    }
    if (serialMutex) {
        vSemaphoreDelete(serialMutex);
    }
}

// ==================== CORE PROTOCOL FUNCTIONS ====================

void ALProtocolThreaded::inizializzazione(String ruolo, String espName, int IDproprio) {
    #ifdef ARDUINO_ARCH_ESP32
    // Solo il master mostra debug dettagliati
    if (ruolo == "master" || ruolo == "Master") {
        Serial.println("Inizializzazione del protocollo AL...");
    }
    
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    if (ruolo == "master" || ruolo == "Master" || ruolo == "extender" || ruolo == "Extender") {
        // Master ed Extender devono essere in modalità MASTER per connettersi
        SerialBT.begin(espName, true); // true = modalità Master
        if (ruolo == "master" || ruolo == "Master") {
            Serial.println(" Bluetooth ON (Master mode), in attesa di connessione...");
        }
    } else {
        // Solo gli slave rimangono in modalità Slave
        SerialBT.begin(espName);
        if (ruolo == "master" || ruolo == "Master") {
            Serial.println(" Bluetooth ON (Slave mode), in attesa di connessione...");
        }
    }
    
    Serial.begin(115200);
    if (ruolo == "master" || ruolo == "Master") {
        Serial.print(espName);
    }
    
    selfID = IDproprio;

    if (ruolo == "master" || ruolo == "Master") {
        if (ruolo == "master" || ruolo == "Master") {
            Serial.println("Ruolo: Master");
        }
        deviceRole = "master";
        rxPin = 16;
        txPin = 17;
    }
    else if (ruolo == "slave" || ruolo == "Slave") {
        if (ruolo == "master" || ruolo == "Master") {
            Serial.println("Ruolo: Slave");
        }
        deviceRole = "slave";
        isInitialized = true;
    }
    else if (ruolo == "extender" || ruolo == "Extender") {
        if (ruolo == "master" || ruolo == "Master") {
            Serial.println("Ruolo: Extender");
        }
        deviceRole = "extender";
        SerialEV3 = new HardwareSerial(2);
        SerialEV3->begin(115200, SERIAL_8N1, 16, 17);
        isInitialized = true;
    }
    else {
        if (ruolo == "master" || ruolo == "Master") {
            Serial.println("Ruolo non riconosciuto, impostazione predefinita: Master");
        }
        deviceRole = "master";
        SerialBT.begin(espName, true); // Modalità Master
    }
    #else
    if (ruolo == "master" || ruolo == "Master") {
        Serial.println("BluetoothSerial non supportato su questa piattaforma.");
    }
    #endif
}

void ALProtocolThreaded::mappaturaPorte(int tipoUART0, int IDUART0, int tipoUART2, int IDUART2, 
                                       int tipoBT, int IDBT, bool lastExtender) {
    // Controlli di validità
    if (deviceRole != "master" && tipoUART2 == 1) {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Non è possibile collegare un dispositivo EV3 ad un esp che non sia il master");
        }
        int *crash = nullptr; 
        *crash = 42; // Crash intenzionale
    }
    else if ((tipoUART0 == tipoUART2 && IDUART0 == IDUART2 && tipoUART0 != -1) || 
             (tipoUART2 == tipoBT && IDUART2 == IDBT && tipoUART2 != -1) || 
             (tipoBT == tipoUART0 && IDUART0 == IDBT && tipoBT != -1)) {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Non possono esistere due dispositivi dello stesso tipo con lo stesso ID");
        }
        int *crash = nullptr; 
        *crash = 42; // Crash intenzionale
    }
    else {
        // Configura le porte
        UART0.attivo = (tipoUART0 != -1 && IDUART0 != -1);
        UART2.attivo = (tipoUART2 != -1 && IDUART2 != -1);
        BT.attivo = (tipoBT != -1 && IDBT != -1);
        
        UART0.tipo = tipoUART0; 
        UART0.ID = IDUART0;
        UART2.tipo = tipoUART2; 
        UART2.ID = IDUART2;
        BT.tipo = tipoBT; 
        BT.ID = IDBT;
        
        isLastExtender = lastExtender;
        
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Mappatura porte completata:");
            if (UART0.attivo) Serial.println("UART0: Tipo " + String(UART0.tipo) + ", ID " + String(UART0.ID));
            if (UART2.attivo) Serial.println("UART2: Tipo " + String(UART2.tipo) + ", ID " + String(UART2.ID));
            if (BT.attivo) Serial.println("BT: Tipo " + String(BT.tipo) + ", ID " + String(BT.ID));
        }
    }
}

String ALProtocolThreaded::ricezioneEV3(String &default_istruzione, bool &default_checkInvio) {
    if (deviceRole == "master" && SerialEV3 != nullptr && isInitialized == true) {
        int index = 0;
        
        // Legge carattere per carattere dalla seriale EV3
        while (SerialEV3->available() > 0) {
            char ev3Data = SerialEV3->read();
            if (index < sizeof(Json) - 1) {
                Json[index++] = ev3Data;
            }
        }

        // Rimuove il terminatore '!' se presente
        if (index > 0 && Json[index - 1] == '!') {
            index--;
        }
        Json[index] = '\0';

        if (index > 0) {
            StaticJsonDocument<255> msg_json;
            DeserializationError error = deserializeJson(msg_json, Json);
            
            if (!error) {
                msg_protocol msg_recvd;
                msg_recvd.tipo = msg_json["tipo"];
                msg_recvd.ID = msg_json["ID"];
                msg_recvd.checkInvio = msg_json["checkInvio"];
                msg_recvd.istruzione = msg_json["istruzione"].as<String>();
                
                default_istruzione = msg_recvd.istruzione;
                default_checkInvio = msg_recvd.checkInvio;
            }
            memset(Json, 0, sizeof(Json)); // Pulisce il buffer
        }
    }
    else {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("ricezioneEV3 chiamata da dispositivo non master o non inizializzato");
        }
    }
    return "";
}

void ALProtocolThreaded::invioEV3(int tipo_dispositivo, int ID_dispositivo, String istruzione) {
    if (deviceRole == "master" && SerialEV3 != nullptr && isInitialized == true) {
        StaticJsonDocument<255> msg_json;
        msg_json["tipo"] = tipo_dispositivo;
        msg_json["ID"] = ID_dispositivo;
        msg_json["istruzione"] = istruzione;
        msg_json["checkInvio"] = false;

        memset(Json, 0, sizeof(Json));
        size_t len = serializeJson(msg_json, Json, sizeof(Json));
        
        // Aggiunge il terminatore '!'
        if (len < sizeof(Json)) {
            Json[len++] = '!';
        }
        
        SerialEV3->write((const uint8_t *)Json, len);
    }
    else {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("invioEV3 chiamata da dispositivo non master o non inizializzato");
        }
    }
}

void ALProtocolThreaded::connectBT(String slaveName) {
    if ((deviceRole == "master" || deviceRole == "extender") && isInitialized == true) {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("In attesa di connessione Bluetooth...");
        }
        
        while (!SerialBT.connect(slaveName)) {
            delay(1000);
            if (deviceRole == "master" || deviceRole == "Master") {
                Serial.print(".");
            }
        }
        
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("\nConnessione Bluetooth stabilita con " + slaveName);
        }
        digitalWrite(LED_BUILTIN, HIGH);
        isConnectedBT = true;
        connectedESP = slaveName;
    }
    else {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("connectBT chiamata da dispositivo non master/extender");
        }
    }
}

void ALProtocolThreaded::invioSicuroEsp(int id, String istruzione) {
    if (isInitialized == true) {
        const String slaveName = connectedESP;
        
        if (SerialBT.connect(slaveName)) {
            StaticJsonDocument<255> msg_json;
            msg_json["tipo"] = 2;
            msg_json["ID"] = id;
            msg_json["istruzione"] = istruzione;
            msg_json["checkInvio"] = false;

            memset(Json, 0, sizeof(Json));
            size_t len = serializeJson(msg_json, Json, sizeof(Json));
            if (len < sizeof(Json)) {
                Json[len++] = '!';
            }
            
            SerialBT.write((const uint8_t *)Json, len);

            // Attende conferma con timeout
            unsigned long startTime = millis();
            bool ricvd = false;
            while (millis() - startTime < 15000 && !ricvd) {
                if (SerialBT.available()) {
                    String messaggioJson = SerialBT.readStringUntil('!');
                    StaticJsonDocument<255> response_json;
                    DeserializationError error = deserializeJson(response_json, messaggioJson);
                    
                    if (!error) {
                        msg_protocol msg_recvd;
                        msg_recvd.tipo = response_json["tipo"];
                        msg_recvd.ID = response_json["ID"];
                        msg_recvd.checkInvio = response_json["checkInvio"];
                        msg_recvd.istruzione = response_json["istruzione"].as<String>();
                        ricvd = true;
                        
                        if (msg_recvd.istruzione == istruzione && msg_recvd.checkInvio == true) {
                            if (deviceRole == "master" || deviceRole == "Master") {
                                Serial.println("Messaggio confermato dal destinatario");
                            }
                        }
                    }
                }
            }
            
            if (!ricvd) {
                if (deviceRole == "master" || deviceRole == "Master") {
                    Serial.println("TIMEOUT - Nessuna conferma ricevuta");
                }
            }
        }
        else {
            if (deviceRole == "master" || deviceRole == "Master") {
                Serial.println("Errore: dispositivo slave non connesso");
            }
        }
    }
}

void ALProtocolThreaded::invioSicuro(int tipo, int ID, String istruzione) {
    if (isInitialized == true) {
        if (tipo == 2) {
            if (ID == 1) {
                invioSicuroEsp(ID, istruzione);
            }
        }
        else {
            unsigned long inizio = millis();
            invioEV3(tipo, ID, istruzione);
            
            String ist = "";
            bool checkInvio = false;
            while (checkInvio == false && ist != istruzione) {
                if (tipo == 1 || tipo == 3) {
                    ricezioneEV3(ist, checkInvio);
                }
                
                if (millis() - inizio > 15000) {
                    if (deviceRole == "master" || deviceRole == "Master") {
                        Serial.println("TIMEOUT - Invio sicuro fallito");
                    }
                    break;
                }
            }
            
            if (checkInvio == true && ist == istruzione) {
                if (deviceRole == "master" || deviceRole == "Master") {
                    Serial.println("Invio sicuro completato con successo");
                }
            }
        }
    }
}

void ALProtocolThreaded::invioESPBT(int ID, String istruzione) {
    if (isInitialized == true) {
        const String slaveName = connectedESP;
        
        if (SerialBT.connect(slaveName)) {
            StaticJsonDocument<255> msg_json;
            msg_json["tipo"] = 3;
            msg_json["ID"] = ID;
            msg_json["istruzione"] = istruzione;
            msg_json["checkInvio"] = false;

            memset(Json, 0, sizeof(Json));
            size_t len = serializeJson(msg_json, Json, sizeof(Json));
            if (len < sizeof(Json)) {
                Json[len++] = '!';
            }
            
            SerialBT.write((const uint8_t *)Json, len);
        }
    }
}

void ALProtocolThreaded::invioESPUART0(int ID, String istruzione) {
    if (isInitialized == true) {
        StaticJsonDocument<255> msg_json;
        msg_json["tipo"] = 3;
        msg_json["ID"] = ID;
        msg_json["istruzione"] = istruzione;
        msg_json["checkInvio"] = false;

        memset(Json, 0, sizeof(Json));
        size_t len = serializeJson(msg_json, Json, sizeof(Json));
        if (len < sizeof(Json)) {
            Json[len++] = '!';
        }
        
        Serial.write((const uint8_t *)Json, len);
    }
}

String ALProtocolThreaded::ricezioneESPBT(int &tipo, int &ID, bool &checkInvio) {
    if (isInitialized == true && SerialBT.available()) {
        String messaggioJson = SerialBT.readStringUntil('!');
        StaticJsonDocument<255> msg_json;
        DeserializationError error = deserializeJson(msg_json, messaggioJson);
        
        if (!error) {
            tipo = msg_json["tipo"];
            ID = msg_json["ID"];
            checkInvio = msg_json["checkInvio"];
            String istruzione = msg_json["istruzione"].as<String>();
            
            return istruzione; // Ritorna sempre l'istruzione
        }
    }
    return "";
}

String ALProtocolThreaded::ricezioneESPUART0(int &tipo, int &ID, bool &checkInvio) {
    if (isInitialized == true && Serial.available()) {
        String messaggioJson = Serial.readStringUntil('!');
        StaticJsonDocument<255> msg_json;
        DeserializationError error = deserializeJson(msg_json, messaggioJson);
        
        if (!error) {
            tipo = msg_json["tipo"];
            ID = msg_json["ID"];
            checkInvio = msg_json["checkInvio"];
            String istruzione = msg_json["istruzione"].as<String>();
            
            return istruzione;
        }
    }
    return "";
}

String ALProtocolThreaded::ricezioneESPUART2(int &tipo, int &ID, bool &checkInvio) {
    if (isInitialized == true && SerialEV3 != nullptr && SerialEV3->available()) {
        String messaggioJson = SerialEV3->readStringUntil('!');
        StaticJsonDocument<255> msg_json;
        DeserializationError error = deserializeJson(msg_json, messaggioJson);
        
        if (!error) {
            tipo = msg_json["tipo"];
            ID = msg_json["ID"];
            checkInvio = msg_json["checkInvio"];
            String istruzione = msg_json["istruzione"].as<String>();
            
            return istruzione;
        }
    }
    return "";
}

// ==================== THREADING FUNCTIONS ====================

bool ALProtocolThreaded::initThreading() {
    if (!messageQueue || !serialMutex) {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Errore: Impossibile creare queue o mutex");
        }
        return false;
    }
    
    // CORRETTO: Crea UN SOLO task come definito nell'header
    BaseType_t result = xTaskCreatePinnedToCore(
        messageTask,                    // CORRETTO: era forwardingTask
        "MessageTask",                  // CORRETTO: nome del task
        4096,                          // Stack size
        this,                          // Parameter
        2,                             // Priority
        &messageTaskHandle,            // CORRETTO: era forwardingTaskHandle
        1                              // Core 1
    );
    
    if (result == pdPASS) {
        messageTaskActive = true;       // CORRETTO: era forwardingActive
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Threading inizializzato con successo");
            Serial.println("- Message Task: Core 1, Priorità 2");
        }
        return true;
    } else {
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Errore nell'inizializzazione del task");
        }
        stopThreading();
        return false;
    }
}

void ALProtocolThreaded::stopThreading() {
    if (deviceRole == "master" || deviceRole == "Master") {
        Serial.println("Fermando il thread...");
    }
    
    messageTaskActive = false;      // CORRETTO: era forwardingActive e processingActive
    
    // Aspetta un po' per permettere al task di terminare naturalmente
    delay(100);
    
    if (messageTaskHandle) {        // CORRETTO: era forwardingTaskHandle e processingTaskHandle
        vTaskDelete(messageTaskHandle);
        messageTaskHandle = nullptr;
        if (deviceRole == "master" || deviceRole == "Master") {
            Serial.println("Message task terminato");
        }
    }
}

void ALProtocolThreaded::setMessageHandler(void (*handler)(String)) {
    userMessageHandler = handler;
    if (deviceRole == "master" || deviceRole == "Master") {
        Serial.println("Message handler impostato per " + deviceRole);
    }
}

// ==================== TASK FUNCTIONS ====================

void ALProtocolThreaded::messageTask(void* parameter) {
    ALProtocolThreaded* instance = static_cast<ALProtocolThreaded*>(parameter);
    if (instance->deviceRole == "master" || instance->deviceRole == "Master") {
        Serial.println("Message task avviato");
    }
    
    while (instance->messageTaskActive) {
        instance->handleMessages();
        vTaskDelay(pdMS_TO_TICKS(10)); // 10ms delay
    }
    
    if (instance->deviceRole == "master" || instance->deviceRole == "Master") {
        Serial.println("Message task terminato");
    }
    vTaskDelete(nullptr);
}

// ==================== MESSAGE HANDLING ====================

void ALProtocolThreaded::handleMessages() {
    if (!isInitialized) {
        return;
    }
    
    // Prende il mutex per accesso thread-safe
    if (xSemaphoreTake(serialMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        String msg_ricevuto = "";
        int tipo = 0, ID = 0;
        bool checkInvio = false;
        bool messageReceived = false;
        
        // Controlla Bluetooth per messaggi in arrivo
        msg_ricevuto = ricezioneESPBT(tipo, ID, checkInvio);
        if (msg_ricevuto != "") {
            messageReceived = true;
            
            // Se il messaggio è destinato a questo dispositivo
            if (tipo == 2 && ID == selfID) {
                if (deviceRole == "master" || deviceRole == "Master") {
                    Serial.println("Messaggio ricevuto per " + deviceRole + " ID:" + String(selfID) + " -> " + msg_ricevuto);
                }
                
                // Invia conferma se non è già una conferma
                if (!checkInvio) {
                    inviaConferma(tipo, ID, msg_ricevuto);
                }
                
                // Chiama la funzione callback definita dall'utente
                if (userMessageHandler) {
                    userMessageHandler(msg_ricevuto);
                } else {
                    if (deviceRole == "master" || deviceRole == "Master") {
                        Serial.println("ATTENZIONE: Nessun message handler definito");
                    }
                }
            }
            // AGGIUNTA: Se è un extender e il messaggio NON è per lui, fai forwarding
            else if (deviceRole == "extender") {
                if (deviceRole == "master" || deviceRole == "Master") {
                    Serial.println("Forwarding messaggio (Tipo:" + String(tipo) + " ID:" + String(ID) + ")");
                }
                
                // Invia il messaggio verso l'altra direzione
                // Se arriva da BT, invia a UART0 o UART2
                if (UART0.attivo) {
                    invioESPUART0(ID, msg_ricevuto);
                }
                if (UART2.attivo && tipo == 1) { // EV3
                    invioEV3(tipo, ID, msg_ricevuto);
                }
            }
            else {
                // Messaggio non destinato e dispositivo non è extender
                if (deviceRole == "master" || deviceRole == "Master") {
                    Serial.println("Messaggio ricevuto ma non destinato a questo dispositivo (Tipo:" + String(tipo) + " ID:" + String(ID) + ")");
                }
            }
        }
        
        // AGGIUNTA: Controlla anche UART0 se è un extender
        if (deviceRole == "extender" && UART0.attivo) {
            msg_ricevuto = ricezioneESPUART0(tipo, ID, checkInvio);
            if (msg_ricevuto != "") {
                if (tipo == 2 && ID == selfID) {
                    // Messaggio per questo extender
                    if (!checkInvio) {
                        inviaConferma(tipo, ID, msg_ricevuto);
                    }
                    if (userMessageHandler) {
                        userMessageHandler(msg_ricevuto);
                    }
                } else {
                    // Forwarding da UART0 a BT o UART2
                    if (deviceRole == "master" || deviceRole == "Master") {
                        Serial.println("Forwarding da UART0 (Tipo:" + String(tipo) + " ID:" + String(ID) + ")");
                    }
                    if (BT.attivo) {
                        invioESPBT(ID, msg_ricevuto);
                    }
                    if (UART2.attivo && tipo == 1) {
                        invioEV3(tipo, ID, msg_ricevuto);
                    }
                }
            }
        }
        
        xSemaphoreGive(serialMutex);
    }
}

void ALProtocolThreaded::inviaConferma(int tipo, int ID, String istruzione) {
    StaticJsonDocument<255> msg_json;
    msg_json["tipo"] = tipo;
    msg_json["ID"] = ID;
    msg_json["istruzione"] = istruzione;
    msg_json["checkInvio"] = true; // Questo è la conferma

    memset(Json, 0, sizeof(Json));
    size_t len = serializeJson(msg_json, Json, sizeof(Json));
    if (len < sizeof(Json)) {
        Json[len++] = '!';
    }
    
    SerialBT.write((const uint8_t *)Json, len);
    if (deviceRole == "master" || deviceRole == "Master") {
        Serial.println("Conferma inviata per: " + istruzione);
    }
}

// ==================== MANUAL PROCESSING (NON-THREADED) ====================

bool ALProtocolThreaded::processMessages() {
    if (!isInitialized) {
        return false;
    }
    
    String msg_ricevuto = "";
    int tipo = 0, ID = 0;
    bool checkInvio = false;
    
    // Controlla Bluetooth per messaggi in arrivo
    msg_ricevuto = ricezioneESPBT(tipo, ID, checkInvio);
    if (msg_ricevuto != "") {
        // Se il messaggio è destinato a questo dispositivo
        if (tipo == 2 && ID == selfID) {
            if (deviceRole == "master" || deviceRole == "Master") {
                Serial.println("Messaggio ricevuto (modalità manuale): " + msg_ricevuto);
            }
            
            // Invia conferma se richiesta
            if (!checkInvio) {
                inviaConferma(tipo, ID, msg_ricevuto);
            }
            
            // Chiama la funzione callback definita dall'utente
            if (userMessageHandler) {
                userMessageHandler(msg_ricevuto);
                return true;
            } else {
                if (deviceRole == "master" || deviceRole == "Master") {
                    Serial.println("ATTENZIONE: Nessun message handler definito");
                }
            }
        }
    }
    
    return false;
}