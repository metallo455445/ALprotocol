// AL_Threading_Complete.cpp - Implementation file per ALProtocol con threading - VERSIONE CORRETTA

#include "AL_Threading.h"

// ==================== CONSTRUCTOR & DESTRUCTOR ====================

ALProtocolThreaded::ALProtocolThreaded()
{
    SerialEV3 = nullptr;
    Serial0 = nullptr;
    isInitialized = false;
    isConnectedBT = false;
    messageTaskHandle = nullptr;
    messageTaskActive = false;
    userMessageHandler = nullptr;

    messageQueue = xQueueCreate(10, sizeof(DeviceMessage));
    serialMutex = xSemaphoreCreateMutex();
}

ALProtocolThreaded::~ALProtocolThreaded()
{
    stopThreading();
    if (SerialEV3 != nullptr)
    {
        delete SerialEV3;
    }
    if (Serial0 != nullptr)
    {
        delete Serial0;
    }
    if (messageQueue)
    {
        vQueueDelete(messageQueue);
    }
    if (serialMutex)
    {
        vSemaphoreDelete(serialMutex);
    }
}

// ==================== CORE PROTOCOL FUNCTIONS ====================

void ALProtocolThreaded::inizializzazione(String ruolo, String espName, int IDproprio)
{
#ifdef ARDUINO_ARCH_ESP32
    Serial.println("Inizializzazione del protocollo AL...");
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    // Avoid double Serial.begin() calls from sketch + library. Only start if not begun.
    // Calling Serial.begin() multiple times isn't ideal but usually harmless; keep for safety.
    if (!Serial)
    {
        Serial.begin(115200);
    }
    else
    {
        Serial.println("Serial already initialized");
    }

    Serial.print(espName);
    selfID = IDproprio;

    if (ruolo == "master" || ruolo == "Master")
    {
        SerialBT.begin(espName, true);
        Serial.println(" Bluetooth ON, in attesa di connessione...");
        Serial.println("Ruolo: Master");
        deviceRole = "master";
        SerialEV3 = new HardwareSerial(2);
        SerialEV3->begin(115200, SERIAL_8N1, 16, 17);
        Serial0 = new HardwareSerial(0);
        Serial0->begin(115200, SERIAL_8N1, 3, 1);
        isInitialized = true;
    }
    else if (ruolo == "slave" || ruolo == "Slave")
    {
        Serial.println(" Bluetooth ON, in attesa di connessione...");
        Serial.println("Ruolo: Slave");
        SerialBT.begin(espName);
        deviceRole = "slave";
        isInitialized = true;
    }
    else if (ruolo == "extender" || ruolo == "Extender")
    {
        Serial.println(" Bluetooth ON, in attesa di connessione...");
        Serial.println("Ruolo: Extender");
        SerialBT.begin(espName, true);
        deviceRole = "extender";
        SerialEV3 = new HardwareSerial(2);
        SerialEV3->begin(115200, SERIAL_8N1, 16, 17);
        Serial0 = new HardwareSerial(0);
        Serial0->begin(115200, SERIAL_8N1, 3, 1);
        isInitialized = true;
    }
    else
    {
        Serial.println("Ruolo non riconosciuto, impostazione predefinita: Master");
        deviceRole = "master";
    }
#else
    Serial.println("BluetoothSerial non supportato su questa piattaforma.");
#endif
}

void ALProtocolThreaded::mappaturaPorte(int tipoUART0, int IDUART0, int tipoUART2, int IDUART2,
                                        int tipoBT, int IDBT, bool lastExtender)
{
    if (deviceRole != "master" && tipoUART2 == 1)
    {
        Serial.println("Non è possibile collegare un dispositivo EV3 ad un esp che non sia il master");
        int *crash = nullptr;
        *crash = 42;
    }
    else if ((tipoUART0 == tipoUART2 && IDUART0 == IDUART2 && tipoUART0 != -1) ||
             (tipoUART2 == tipoBT && IDUART2 == IDBT && tipoUART2 != -1) ||
             (tipoBT == tipoUART0 && IDUART0 == IDBT && tipoBT != -1))
    {
        Serial.println("Non possono esistere due dispositivi dello stesso tipo con lo stesso ID");
        int *crash = nullptr;
        *crash = 42;
    }
    else
    {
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

        Serial.println("Mappatura porte completata:");
        if (UART0.attivo)
            Serial.println("UART0: Tipo " + String(UART0.tipo) + ", ID " + String(UART0.ID));
        if (UART2.attivo)
            Serial.println("UART2: Tipo " + String(UART2.tipo) + ", ID " + String(UART2.ID));
        if (BT.attivo)
            Serial.println("BT: Tipo " + String(BT.tipo) + ", ID " + String(BT.ID));

        isInitialized = true;
    }
}

String ALProtocolThreaded::ricezioneEV3(String &default_istruzione, bool &default_checkInvio)
{
    if (deviceRole == "master" && SerialEV3 != nullptr && isInitialized == true)
    {
        int index = 0;

        // Legge carattere per carattere dalla seriale EV3
        while (SerialEV3->available() > 0)
        {
            char ev3Data = SerialEV3->read();
            if (index < sizeof(Json) - 1)
            {
                Json[index++] = ev3Data;
            }
        }

        // Rimuove il terminatore '!' se presente
        if (index > 0 && Json[index - 1] == '!')
        {
            index--;
        }
        Json[index] = '\0';

        if (index > 0)
        {
            StaticJsonDocument<255> msg_json;
            DeserializationError error = deserializeJson(msg_json, Json);

            if (!error)
            {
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
    else
    {
        Serial.println("ricezioneEV3 chiamata da dispositivo non master o non inizializzato");
    }
    return "";
}

void ALProtocolThreaded::invioEV3(int tipo_dispositivo, int ID_dispositivo, String istruzione)
{
    if (deviceRole == "master" && SerialEV3 != nullptr && isInitialized == true)
    {
        StaticJsonDocument<255> msg_json;
        msg_json["tipo"] = tipo_dispositivo;
        msg_json["ID"] = ID_dispositivo;
        msg_json["istruzione"] = istruzione;
        msg_json["checkInvio"] = false;

        memset(Json, 0, sizeof(Json));
        size_t len = serializeJson(msg_json, Json, sizeof(Json));

        // Aggiunge il terminatore '!'
        if (len < sizeof(Json))
        {
            Json[len++] = '!';
        }

        SerialEV3->write((const uint8_t *)Json, len);
    }
    else
    {
        Serial.println("invioEV3 chiamata da dispositivo non master o non inizializzato");
    }
}

void ALProtocolThreaded::connectBT(String slaveName)
{
    if ((deviceRole == "master" || deviceRole == "extender") && isInitialized == true)
    {
        Serial.println("In attesa di connessione Bluetooth...");

        while (!SerialBT.connect(slaveName))
        {
            delay(1000);
            Serial.print(".");
        }

        Serial.println("\nConnessione Bluetooth stabilita con " + slaveName);
        digitalWrite(LED_BUILTIN, HIGH);
        isConnectedBT = true;
        connectedESP = slaveName;
    }
    else
    {
        Serial.println("connectBT chiamata da dispositivo non master/extender");
    }
}

void ALProtocolThreaded::invioSicuroEsp(int id, String istruzione)
{
    if (isInitialized == true)
    {
        const String slaveName = connectedESP;

        if (SerialBT.connect(slaveName))
        {
            StaticJsonDocument<255> msg_json;
            msg_json["tipo"] = 3;
            msg_json["ID"] = id;
            msg_json["istruzione"] = istruzione;
            msg_json["checkInvio"] = false;

            memset(Json, 0, sizeof(Json));
            size_t len = serializeJson(msg_json, Json, sizeof(Json));
            if (len < sizeof(Json))
            {
                Json[len++] = '!';
            }

            SerialBT.write((const uint8_t *)Json, len);

            unsigned long startTime = millis();
            bool ricvd = false;
            while (millis() - startTime < 15000 && !ricvd)
            {
                if (SerialBT.available())
                {
                    String messaggioJson = SerialBT.readStringUntil('!');
                    StaticJsonDocument<255> response_json;
                    DeserializationError error = deserializeJson(response_json, messaggioJson);

                    if (!error)
                    {
                        msg_protocol msg_recvd;
                        msg_recvd.tipo = response_json["tipo"];
                        msg_recvd.ID = response_json["ID"];
                        msg_recvd.checkInvio = response_json["checkInvio"];
                        msg_recvd.istruzione = response_json["istruzione"].as<String>();
                        ricvd = true;

                        if (msg_recvd.istruzione == istruzione && msg_recvd.checkInvio == true)
                        {
                            Serial.println("Messaggio confermato dal destinatario");
                        }
                    }
                }
            }

            if (!ricvd)
            {
                Serial.println("TIMEOUT - Nessuna conferma ricevuta");
            }
        }
        else
        {
            Serial.println("Errore: dispositivo slave non connesso");
        }
    }
}

void ALProtocolThreaded::invioSicuro(int tipo, int ID, String istruzione)
{
    if (isInitialized == true)
    {
        if (tipo == 3)
        {
            if (ID == BT.ID)
            {
                invioSicuroEsp(ID, istruzione);
            }
            if (ID == UART0.ID)
            {
                invioESPUART0(istruzione);
            }
        }
        else if (tipo == 1 || tipo == 4)
        {
            unsigned long inizio = millis();
            invioEV3(tipo, ID, istruzione);

            String ist = "";
            bool checkInvio = false;
            while (checkInvio == false && ist != istruzione)
            {
                if (tipo == 1 || tipo == 3)
                {
                    ricezioneEV3(ist, checkInvio);
                }

                if (millis() - inizio > 15000)
                {
                    Serial.println("TIMEOUT - Invio sicuro fallito");
                    break;
                }
            }

            if (checkInvio == true && ist == istruzione)
            {
                Serial.println("Invio sicuro completato con successo");
            }
        }
    }
}

void ALProtocolThreaded::invioESPBT(String istruzione)
{
    if (isInitialized == true)
    {
        const String slaveName = connectedESP;

        if (SerialBT.connect(slaveName))
        {
            StaticJsonDocument<255> msg_json;
            msg_json["tipo"] = BT.tipo;
            msg_json["ID"] = BT.ID;
            msg_json["istruzione"] = istruzione;
            msg_json["checkInvio"] = false;

            memset(Json, 0, sizeof(Json));
            size_t len = serializeJson(msg_json, Json, sizeof(Json));
            if (len < sizeof(Json))
            {
                Json[len++] = '!';
            }

            SerialBT.write((const uint8_t *)Json, len);
        }
    }
}

void ALProtocolThreaded::invioESPUART0(String istruzione)
{
    if (isInitialized == true)
    {
        StaticJsonDocument<255> msg_json;
        msg_json["tipo"] = UART0.tipo;
        msg_json["ID"] = UART0.ID;
        msg_json["istruzione"] = istruzione;
        msg_json["checkInvio"] = false;

        memset(Json, 0, sizeof(Json));
        size_t len = serializeJson(msg_json, Json, sizeof(Json));
        if (len < sizeof(Json))
        {
            Json[len++] = '!';
        }

        Serial0->write((const uint8_t *)Json, len);
    }
}

String ALProtocolThreaded::ricezioneESPBT(int &tipo, int &ID, bool &checkInvio)
{
    if (isInitialized == true && SerialBT.available())
    {
        // Defensive: read raw until newline (some terminals send \r\n) and trim
        String messaggio = SerialBT.readStringUntil('\n');
        messaggio.trim();

        Serial.println("DEBUG: Raw BT received: '" + messaggio + "'");

        if (messaggio.length() == 0 && SerialBT.available())
        {
            // If nothing up to newline, try read all
            messaggio = SerialBT.readString();
            messaggio.trim();
            Serial.println("DEBUG: Fallback raw BT: '" + messaggio + "'");
        }

        if (messaggio.startsWith("{"))
        {
            StaticJsonDocument<255> msg_json;
            DeserializationError error = deserializeJson(msg_json, messaggio);

            if (!error)
            {
                tipo = msg_json["tipo"];
                ID = msg_json["ID"];
                checkInvio = msg_json["checkInvio"];
                String istr = msg_json["istruzione"].as<String>();
                return istr;
            }
            else
            {
                Serial.println("DEBUG: JSON parse error");
            }
        }
        else if (messaggio.length() > 0)
        {
            // Treat as plain text message
            tipo = BT.tipo != -1 ? BT.tipo : 3;
            ID = BT.ID != -1 ? BT.ID : selfID;
            checkInvio = false;
            return messaggio;
        }
    }
    return "";
}
String ALProtocolThreaded::ricezioneESPUART0(int &tipo, int &ID, bool &checkInvio)
{
    if (isInitialized == true && Serial0->available())
    {
        String messaggioJson = Serial0->readStringUntil('!');
        StaticJsonDocument<255> msg_json;
        DeserializationError error = deserializeJson(msg_json, messaggioJson);

        if (!error)
        {
            tipo = msg_json["tipo"];
            ID = msg_json["ID"];
            checkInvio = msg_json["checkInvio"];
            String istruzione = msg_json["istruzione"].as<String>();

            return istruzione;
        }
    }
    return "";
}

String ALProtocolThreaded::ricezioneESPUART2(int &tipo, int &ID, bool &checkInvio)
{
    if (isInitialized == true && SerialEV3 != nullptr && SerialEV3->available())
    {
        String messaggioJson = SerialEV3->readStringUntil('!');
        StaticJsonDocument<255> msg_json;
        DeserializationError error = deserializeJson(msg_json, messaggioJson);

        if (!error)
        {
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
        Serial.println("Errore: Impossibile creare queue o mutex");
        return false;
    }

    // ✅ flag prima della creazione del task
    messageTaskActive = true;

    BaseType_t result = xTaskCreatePinnedToCore(
        messageTask,
        "MessageTask",
        8192,   // più stack
        this,
        2,
        &messageTaskHandle,
        1
    );

    if (result == pdPASS) {
        Serial.println("Threading inizializzato con successo");
        return true;
    } else {
        Serial.println("Errore nell'inizializzazione del task");
        messageTaskActive = false;
        return false;
    }
}

void ALProtocolThreaded::stopThreading()
{
    Serial.println("Fermando il thread...");

    messageTaskActive = false;

    delay(100);

    if (messageTaskHandle)
    {
        vTaskDelete(messageTaskHandle);
        messageTaskHandle = nullptr;
        Serial.println("Message task terminato");
    }
}

void ALProtocolThreaded::setMessageHandler(void (*handler)(String))
{
    userMessageHandler = handler;
    Serial.println("Message handler impostato per " + deviceRole);
}

// ==================== TASK FUNCTIONS ====================

void ALProtocolThreaded::messageTask(void *parameter) {
    ALProtocolThreaded *instance = static_cast<ALProtocolThreaded *>(parameter);
    Serial.println("Message task avviato");

    for (;;) {   // loop infinito
        if (!instance->messageTaskActive) {
            break;   // esci solo se stopThreading() lo mette a false
        }
        instance->handleMessages();
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    Serial.println("Message task terminato");
    vTaskDelete(nullptr);
}

// ==================== MESSAGE HANDLING ====================

void ALProtocolThreaded::handleMessages()
{
    //Serial.println("handleMessages chiamato"); //-<##################################à
    if (!isInitialized)
    {
        Serial.println("non inizializzato, esco da handleMessages");
        return;
    }

//     if (xSemaphoreTake(serialMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
//     Serial.println("DEBUG: Entrato nella sezione critica");
//     xSemaphoreGive(serialMutex);
// } else {
//     Serial.println("DEBUG: NON sono riuscito a prendere il mutex");
// }


    // NON Prende il mutex per accesso thread-safe da problemi
    /*if (xSemaphoreTake(serialMutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
    */    
        //Serial.println("chiamato"); debug
        String msg_ricevuto = "";
        int tipo = 0, ID = 0;
        bool checkInvio = false;

        // ==================== SLAVE ====================
        if (deviceRole == "slave")
        {
            // Controlla Bluetooth per messaggi in arrivo
            msg_ricevuto = ricezioneESPBT(tipo, ID, checkInvio);
            if (msg_ricevuto != "")
            {
                Serial.println("SLAVE: Messaggio ricevuto - Tipo:" + String(tipo) + " ID:" + String(ID) + " -> " + msg_ricevuto);

                // Se il messaggio è destinato a questo dispositivo slave
                if (tipo == 3 && ID == selfID)
                {
                    Serial.println("SLAVE: Messaggio per me -> " + msg_ricevuto);

                    // Invia conferma
                    if (!checkInvio)
                    {
                        inviaConferma(0, 0, msg_ricevuto);
                    }

                    // Chiama la funzione callback definita dall'utente
                    if (userMessageHandler)
                    {
                        userMessageHandler(msg_ricevuto);
                    }
                    else
                    {
                        Serial.println("ATTENZIONE: Nessun message handler definito");
                    }
                }
                else
                {
                    // Messaggio non destinato a questo slave
                    Serial.println("SLAVE: Messaggio non per me (Tipo:" + String(tipo) + " ID:" + String(ID) + ")");
                }
            }
        }

        // ==================== EXTENDER ====================
        else if (deviceRole == "extender")
        {
            bool messageProcessed = false;

            // 1. Controlla Bluetooth per messaggi in arrivo
            msg_ricevuto = ricezioneESPBT(tipo, ID, checkInvio);
            if (msg_ricevuto != "")
            {
                Serial.println("EXTENDER: Messaggio da BT - Tipo:" + String(tipo) + " ID:" + String(ID) + " -> " + msg_ricevuto);

                // Se il messaggio è destinato a questo extender
                if (tipo == 2 && ID == selfID)
                {
                    Serial.println("EXTENDER: Messaggio per me -> " + msg_ricevuto);

                    // Invia conferma se non è già una conferma
                    if (!checkInvio)
                    {
                        inviaConferma(tipo, ID, msg_ricevuto);
                    }

                    // Chiama la funzione callback
                    if (userMessageHandler)
                    {
                        userMessageHandler(msg_ricevuto);
                    }
                    messageProcessed = true;
                }

                // Se NON è per questo extender, fa forwarding
                if (!messageProcessed)
                {
                    Serial.println("EXTENDER: Forwarding messaggio da BT (Tipo:" + String(tipo) + " ID:" + String(ID) + ")");

                    if (tipo == UART0.tipo && ID == UART0.ID && UART0.attivo)
                    {
                        invioESPUART0(msg_ricevuto);
                        Serial.println("EXTENDER: Inviato a UART0");
                    }
                    else if (tipo == UART2.tipo && ID == UART2.ID && UART2.attivo)
                    {
                        invioEV3(tipo, ID, msg_ricevuto);
                        Serial.println("EXTENDER: Inviato a UART2");
                    }
                    else
                    {
                        Serial.println("EXTENDER: Nessuna porta mappata per Tipo:" + String(tipo) + " ID:" + String(ID));
                    }
                }

                // 2. Controlla UART0 per messaggi in arrivo
                msg_ricevuto = ricezioneESPUART0(tipo, ID, checkInvio);
                if (msg_ricevuto != "")
                {
                    Serial.println("EXTENDER: Messaggio da UART0 - Tipo:" + String(tipo) + " ID:" + String(ID) + " -> " + msg_ricevuto);

                    // Se il messaggio è destinato a questo extender
                    if (tipo == 2 && ID == selfID)
                    {
                        Serial.println("EXTENDER: Messaggio per me da UART0 -> " + msg_ricevuto);

                        // Invia conferma via UART0
                        if (!checkInvio)
                        {
                            StaticJsonDocument<255> msg_json;
                            msg_json["tipo"] = tipo;
                            msg_json["ID"] = ID;
                            msg_json["istruzione"] = msg_ricevuto;
                            msg_json["checkInvio"] = true;

                            memset(Json, 0, sizeof(Json));
                            size_t len = serializeJson(msg_json, Json, sizeof(Json));
                            if (len < sizeof(Json))
                            {
                                Json[len++] = '!';
                            }
                            Serial.write((const uint8_t *)Json, len);
                            Serial.println("EXTENDER: Conferma inviata via UART0");
                        }

                        if (userMessageHandler)
                        {
                            userMessageHandler(msg_ricevuto);
                        }
                        messageProcessed = true;
                    }

                    // Se NON è per questo extender, fa forwarding
                    if (!messageProcessed)
                    {
                        Serial.println("EXTENDER: Forwarding da UART0 (Tipo:" + String(tipo) + " ID:" + String(ID) + ")");

                        if (tipo == BT.tipo && ID == BT.ID && BT.attivo)
                        {
                            invioESPBT(msg_ricevuto);
                            Serial.println("EXTENDER: Inviato a UART0");
                        }
                        else if (tipo == UART2.tipo && ID == UART2.ID && UART2.attivo)
                        {
                            invioEV3(tipo, ID, msg_ricevuto);
                            Serial.println("EXTENDER: Inviato a UART2");
                        }
                        else
                        {
                            Serial.println("EXTENDER: Nessuna porta mappata per Tipo:" + String(tipo) + " ID:" + String(ID));
                        }
                    }
                }

                // 3. Controlla UART2 (EV3) per messaggi in arrivo
                msg_ricevuto = ricezioneESPUART2(tipo, ID, checkInvio);
                if (msg_ricevuto != "" && SerialEV3 != nullptr)
                {
                    Serial.println("EXTENDER: Messaggio da UART2 - Tipo:" + String(tipo) + " ID:" + String(ID) + " -> " + msg_ricevuto);

                    if (tipo == UART0.tipo && ID == UART0.ID && UART0.attivo)
                    {
                        invioESPUART0(msg_ricevuto);
                        Serial.println("EXTENDER: Inviato a UART0");
                    }
                    else if (tipo == BT.tipo && ID == BT.ID && BT.attivo)
                    {
                        invioESPBT(msg_ricevuto);
                        Serial.println("EXTENDER: Inviato BT");
                    }
                    else
                    {
                        Serial.println("EXTENDER: Nessuna porta mappata per Tipo:" + String(tipo) + " ID:" + String(ID));
                    }
                }
            }

            // ==================== MASTER ====================
            else if (deviceRole == "master")
            {
                // Il master può gestire messaggi di conferma o risposte
                msg_ricevuto = ricezioneESPBT(tipo, ID, checkInvio);
                if (msg_ricevuto != "")
                {
                    Serial.println("MASTER: Messaggio ricevuto - Tipo:" + String(tipo) + " ID:" + String(ID) + " -> " + msg_ricevuto);

                    // Se è una conferma di un messaggio inviato precedentemente
                    if (checkInvio)
                    {
                        Serial.println("MASTER: Conferma ricevuta per: " + msg_ricevuto);
                    }

                    // Gestione di eventuali messaggi per il master
                    if (tipo == 0 && ID == selfID && userMessageHandler)
                    {
                        userMessageHandler(msg_ricevuto);
                    }
                }
            }

            xSemaphoreGive(serialMutex);
        }
    }
/*}*/

void ALProtocolThreaded::inviaConferma(int tipo, int ID, String istruzione)
{
    StaticJsonDocument<255> msg_json;
    msg_json["tipo"] = tipo;
    msg_json["ID"] = ID;
    msg_json["istruzione"] = istruzione;
    msg_json["checkInvio"] = true; // Questo è la conferma

    memset(Json, 0, sizeof(Json));
    size_t len = serializeJson(msg_json, Json, sizeof(Json));
    if (len < sizeof(Json))
    {
        Json[len++] = '!';
    }

    // Invia conferma attraverso lo stesso canale di ricezione
    if (deviceRole == "slave")
    {
        SerialBT.write((const uint8_t *)Json, len);
        Serial.println("Conferma inviata via BT per: " + istruzione);
    }
    else if (deviceRole == "extender")
    {
        // L'extender deve decidere dove inviare la conferma in base alla provenienza
        SerialEV3->write((const uint8_t *)Json, len);
        Serial.println("Conferma inviata per: " + istruzione);
    }
}
// ==================== MANUAL PROCESSING (NON-THREADED) ====================

bool ALProtocolThreaded::processMessages()
{
    if (!isInitialized)
    {
        return false;
    }

    String msg_ricevuto = "";
    int tipo = 0, ID = 0;
    bool checkInvio = false;

    // Controlla Bluetooth per messaggi in arrivo
    msg_ricevuto = ricezioneESPBT(tipo, ID, checkInvio);
    if (msg_ricevuto != "")
    {
        // Se il messaggio è destinato a questo dispositivo
        if (tipo == 2 && ID == selfID)
        {
            Serial.println("Messaggio ricevuto (modalità manuale): " + msg_ricevuto);

            // Invia conferma se richiesta
            if (!checkInvio)
            {
                inviaConferma(tipo, ID, msg_ricevuto);
            }

            // Chiama la funzione callback definita dall'utente
            if (userMessageHandler)
            {
                userMessageHandler(msg_ricevuto);
                return true;
            }
            else
            {
                Serial.println("ATTENZIONE: Nessun message handler definito");
            }
        }
    }

    return false;
}

// ==================== UTILITY FUNCTIONS ====================

// void ALProtocolThreaded::printStatus() {
//     Serial.println("\n=== STATUS DISPOSITIVO ===");
//     Serial.println("Ruolo: " + deviceRole);
//     Serial.println("ID: " + String(selfID));
//     Serial.println("Inizializzato: " + String(isInitialized ? "SI" : "NO"));
//     Serial.println("Bluetooth connesso: " + String(isConnectedBT ? "SI" : "NO"));
//     if (isConnectedBT) {
//         Serial.println("Connesso a: " + connectedESP);
//     }

//     Serial.println("\n--- Configurazione Porte ---");
//     if (UART0.attivo) {
//         Serial.println("UART0: Attiva - Tipo:" + String(UART0.tipo) + " ID:" + String(UART0.ID));
//     } else {
//         Serial.println("UART0: Non attiva");
//     }

//     if (UART2.attivo) {
//         Serial.println("UART2: Attiva - Tipo:" + String(UART2.tipo) + " ID:" + String(UART2.ID));
//     } else {
//         Serial.println("UART2: Non attiva");
//     }

//     if (BT.attivo) {
//         Serial.println("BT: Attiva - Tipo:" + String(BT.tipo) + " ID:" + String(BT.ID));
//     } else {
//         Serial.println("BT: Non attiva");
//     }

//     Serial.println("\n--- Threading Status ---");
//     if (deviceRole == "extender") {
//         Serial.println("Forwarding Task: " + String(forwardingActive ? "ATTIVO" : "INATTIVO"));
//         Serial.println("Processing Task: " + String(processingActive ? "ATTIVO" : "INATTIVO"));
//     } else if (deviceRole == "slave") {
//         Serial.println("Message Task: " + String(messageTaskActive ? "ATTIVO" : "INATTIVO"));
//     } else {
//         Serial.println("Nessun threading automatico (Master)");
//     }

//     Serial.println("Message Handler: " + String(userMessageHandler != nullptr ? "CONFIGURATO" : "NON CONFIGURATO"));

//     Serial.println("\n--- Memoria ---");
//     Serial.println("Heap libero: " + String(ESP.getFreeHeap()) + " bytes");
//     Serial.println("Uptime: " + String(millis() / 1000) + " secondi");
//     Serial.println("========================\n");
// }

// bool ALProtocolThreaded::isReady() {
//     return isInitialized && (userMessageHandler != nullptr || deviceRole == "master");
// }

// int ALProtocolThreaded::getDeviceID() {
//     return selfID;
// }

// String ALProtocolThreaded::getDeviceRole() {
//     return deviceRole;
// }

// bool ALProtocolThreaded::isBluetoothConnected() {
//     return isConnectedBT;
// }

// String ALProtocolThreaded::getConnectedDevice() {
//     return connectedESP;
// }

// // ==================== ADVANCED MESSAGING ====================

// void ALProtocolThreaded::sendBroadcast(String istruzione) {
//     if (!isInitialized) {
//         Serial.println("Errore: Dispositivo non inizializzato");
//         return;
//     }

//     Serial.println("Invio broadcast: " + istruzione);

//     if (deviceRole == "master") {
//         // Master invia a tutti i dispositivi connessi
//         if (BT.attivo) {
//             invioESPBT(BT.ID, "BROADCAST:" + istruzione);
//         }
//         if (UART2.attivo) {
//             invioEV3(UART2.tipo, UART2.ID, istruzione);
//         }
//     }
//     else if (deviceRole == "extender") {
//         // Extender inoltra a tutti i dispositivi connessi
//         if (BT.attivo) {
//             invioESPBT(BT.ID, "BROADCAST:" + istruzione);
//         }
//         if (UART0.attivo) {
//             invioESPUART0(UART0.ID, "BROADCAST:" + istruzione);
//         }
//         if (UART2.attivo) {
//             invioEV3(UART2.tipo, UART2.ID, istruzione);
//         }
//     }
//     else {
//         Serial.println("Slave non può inviare broadcast");
//     }
// }

// void ALProtocolThreaded::sendResponse(String originalMessage, String response) {
//     if (!isInitialized) {
//         return;
//     }

//     // Crea un messaggio di risposta
//     String responseMsg = "RESPONSE:" + originalMessage + ":" + response;

//     // Invia la risposta tramite Bluetooth (assumendo che il mittente sia connesso via BT)
//     StaticJsonDocument<255> msg_json;
//     msg_json["tipo"] = 2;
//     msg_json["ID"] = 0; // ID del master o mittente
//     msg_json["istruzione"] = responseMsg;
//     msg_json["checkInvio"] = false;

//     memset(Json, 0, sizeof(Json));
//     size_t len = serializeJson(msg_json, Json, sizeof(Json));
//     if (len < sizeof(Json)) {
//         Json[len++] = '!';
//     }

//     SerialBT.write((const uint8_t *)Json, len);
//     Serial.println("Risposta inviata: " + response);
// }

// // ==================== ERROR HANDLING & RECOVERY ====================

// void ALProtocolThreaded::resetConnection() {
//     Serial.println("Reset connessione Bluetooth...");

//     isConnectedBT = false;
//     digitalWrite(LED_BUILTIN, LOW);

//     #ifdef ARDUINO_ARCH_ESP32
//     SerialBT.end();
//     delay(1000);
//     SerialBT.begin(connectedESP);
//     #endif

//     Serial.println("Connessione resettata");
// }

// bool ALProtocolThreaded::testConnection() {
//     if (!isInitialized) {
//         return false;
//     }

//     Serial.println("Test connessione...");

//     if (deviceRole == "master" || deviceRole == "extender") {
//         // Invia un messaggio di test
//         invioESPBT(BT.ID, "TEST_CONNECTION");

//         // Attende risposta per 5 secondi
//         unsigned long startTime = millis();
//         while (millis() - startTime < 5000) {
//             if (SerialBT.available()) {
//                 String msg = SerialBT.readStringUntil('!');
//                 if (msg.indexOf("TEST_CONNECTION") != -1) {
//                     Serial.println("Test connessione: OK");
//                     return true;
//                 }
//             }
//             delay(100);
//         }
//         Serial.println("Test connessione: FALLITO");
//         return false;
//     } else {
//         // Per slave, verifica solo se BT è disponibile
//         return SerialBT.hasClient();
//     }
// }

// void ALProtocolThreaded::handleError(String errorMsg) {
//     Serial.println("ERRORE: " + errorMsg);

//     // Lampeggia LED per segnalare errore
//     for (int i = 0; i < 5; i++) {
//         digitalWrite(LED_BUILTIN, HIGH);
//         delay(200);
//         digitalWrite(LED_BUILTIN, LOW);
//         delay(200);
//     }

//     // Log dell'errore
//     Serial.println("Timestamp errore: " + String(millis()));

//     // Tentativo di recovery automatico
//     if (errorMsg.indexOf("BLUETOOTH") != -1 || errorMsg.indexOf("CONNECTION") != -1) {
//         resetConnection();
//     }
// }

// // ==================== DEBUG FUNCTIONS ====================

// void ALProtocolThreaded::enableDebugMode(bool enable) {
//     // Flag per abilitare debug verboso
//     static bool debugMode = false;
//     debugMode = enable;

//     if (debugMode) {
//         Serial.println("DEBUG MODE: ABILITATO");
//     } else {
//         Serial.println("DEBUG MODE: DISABILITATO");
//     }
// }

// void ALProtocolThreaded::printQueueStatus() {
//     if (messageQueue) {
//         UBaseType_t waiting = uxQueueMessagesWaiting(messageQueue);
//         UBaseType_t spaces = uxQueueSpacesAvailable(messageQueue);
//         Serial.println("Queue Status - Messaggi in attesa: " + String(waiting) + " Spazi liberi: " + String(spaces));
//     } else {
//         Serial.println("Queue non inizializzata");
//     }
// }

// void ALProtocolThreaded::printTaskStatus() {
//     Serial.println("\n=== STATUS TASK ===");

//     if (deviceRole == "extender") {
//         if (forwardingTaskHandle) {
//             Serial.println("Forwarding Task: Handle valido, Stato: " + String(forwardingActive ? "ATTIVO" : "INATTIVO"));
//         } else {
//             Serial.println("Forwarding Task: Handle non valido");
//         }

//         if (processingTaskHandle) {
//             Serial.println("Processing Task: Handle valido, Stato: " + String(processingActive ? "ATTIVO" : "INATTIVO"));
//         } else {
//             Serial.println("Processing Task: Handle non valido");
//         }
//     }
//     else if (deviceRole == "slave") {
//         if (messageTaskHandle) {
//             Serial.println("Message Task: Handle valido, Stato: " + String(messageTaskActive ? "ATTIVO" : "INATTIVO"));
//         } else {
//             Serial.println("Message Task: Handle non valido");
//         }
//     }

//     // Informazioni generali sui task FreeRTOS
//     Serial.println("Task totali sistema: " + String(uxTaskGetNumberOfTasks()));
//     Serial.println("===================\n");
// }

// // ==================== CONFIGURATION HELPERS ====================

// void ALProtocolThreaded::setQueueSize(int size) {
//     if (messageQueue) {
//         Serial.println("Attenzione: Queue già inizializzata, impossibile cambiare dimensione");
//         return;
//     }

//     messageQueue = xQueueCreate(size, sizeof(DeviceMessage));
//     Serial.println("Queue ricreata con dimensione: " + String(size));
// }

// void ALProtocolThreaded::setTimeout(unsigned long timeoutMs) {
//     // Timeout per operazioni di comunicazione
//     static unsigned long communicationTimeout = 15000; // Default 15 secondi
//     communicationTimeout = timeoutMs;
//     Serial.println("Timeout comunicazione impostato a: " + String(timeoutMs) + "ms");
// }