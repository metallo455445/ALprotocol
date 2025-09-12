// AL_Threading_Complete.h - Header file per ALProtocol con threading

#ifndef AL_THREADING_COMPLETE_H
#define AL_THREADING_COMPLETE_H

#include "Arduino.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#ifdef ARDUINO_ARCH_ESP32
    #include <BluetoothSerial.h>
    #include <ArduinoJson.h>
#endif

/**
 * @brief Struttura per i messaggi da processare nel thread principale
 */
struct DeviceMessage {
    int tipo;
    int ID;
    String istruzione;
    bool checkInvio;
};

/**
 * @brief Protocollo di comunicazione per dispositivi ESP32 e Brick Mindstorm con supporto threading
 * 
 * Questa classe estende il protocollo AL originale aggiungendo supporto per threading,
 * permettendo forwarding continuo dei messaggi e processing asincrono delle funzioni specifiche.
 */
class ALProtocolThreaded {
private:
    #ifdef ARDUINO_ARCH_ESP32
        BluetoothSerial SerialBT; ///< Oggetto per comunicazione Bluetooth Classic
    #endif
    
    HardwareSerial* SerialEV3;  ///< Puntatore alla seriale per comunicazione EV3
    HardwareSerial* Serial0;   ///< Puntatore alla seriale UART0
    String deviceRole;          ///< Ruolo del dispositivo: "master", "slave", "extender"
    String connectedESP;        ///< Nome dell'ESP32 connesso via Bluetooth
    int rxPin, txPin;          ///< Pin RX e TX per comunicazione seriale
    bool isInitialized;        ///< Flag di inizializzazione
    bool isConnectedBT;        ///< Flag connessione Bluetooth
    int selfID;                ///< Identificativo proprio
    bool isLastExtender;       ///< Flag se true si tratta dell'ultimo extender della coda

    /**
     * @brief Struttura per definire una porta di comunicazione
     */
    struct porta {
        int tipo;    ///< Tipo di dispositivo: 0=ESPMaster, 1=EV3Master, 2=ESPSlave, 3=EV3Slave
        int ID;      ///< Identificativo univoco del dispositivo
        bool attivo; ///< Flag per indicare se la porta è attiva
    };
    
    porta UART2;  ///< Configurazione porta UART2
    porta UART0;  ///< Configurazione porta UART0
    porta BT;     ///< Configurazione porta Bluetooth

    /**
     * @brief Struttura del protocollo di comunicazione
     */
    struct msg_protocol {
        int tipo;           ///< Tipo dispositivo ricevente
        int ID;             ///< ID del dispositivo
        String istruzione;  ///< Comando da eseguire
        bool checkInvio;    ///< Flag di conferma ricezione
    };

    char Json[255]; ///< Buffer per messaggi JSON
    
    // Threading variables
    TaskHandle_t messageTaskHandle;    ///< Handle del task per gestione messaggi
    QueueHandle_t messageQueue;       ///< Queue per messaggi destinati al dispositivo
    SemaphoreHandle_t serialMutex;    ///< Mutex per accesso thread-safe alle comunicazioni
    
    bool messageTaskActive;  ///< Flag per controllare il thread di gestione messaggi
    
    /**
     * @brief Puntatore alla funzione callback definita dall'utente per processare messaggi
     */
    void (*userMessageHandler)(String istruzione);

public:
    /**
     * @brief Costruttore della classe ALProtocolThreaded
     */
    ALProtocolThreaded();

    /**
     * @brief Distruttore della classe ALProtocolThreaded
     */
    ~ALProtocolThreaded();

    /**
     * @brief Inizializza il protocollo di comunicazione
     * 
     * @param ruolo Ruolo del dispositivo ("master", "slave", "extender")
     * @param espName Nome identificativo dell'ESP32 per Bluetooth
     * @param IDproprio ID univoco di questo dispositivo
     */
    void inizializzazione(String ruolo, String espName, int IDproprio);

    /**
     * @brief Configura la mappatura delle porte di comunicazione
     * 
     * @param tipoUART0 Tipo dispositivo su UART0 (-1 per non usata)
     * @param IDUART0 ID dispositivo su UART0 (-1 per non usata)
     * @param tipoUART2 Tipo dispositivo su UART2 (-1 per non usata)
     * @param IDUART2 ID dispositivo su UART2 (-1 per non usata)
     * @param tipoBT Tipo dispositivo su Bluetooth (-1 per non usata)
     * @param IDBT ID dispositivo su Bluetooth (-1 per non usata)
     * @param lastExtender Flag se questo è l'ultimo extender della catena
     */
    void mappaturaPorte(int tipoUART0 = -1, int IDUART0 = -1, int tipoUART2 = -1, int IDUART2 = -1, 
                       int tipoBT = -1, int IDBT = -1, bool lastExtender = false);

    /**
     * @brief Riceve messaggi dalla seriale EV3 (solo Master)
     * 
     * @param[out] default_istruzione Riferimento dove salvare l'istruzione ricevuta
     * @param[out] default_checkInvio Riferimento dove salvare il flag di conferma
     * @return String vuota (utilizza i parametri di riferimento)
     */
    String ricezioneEV3(String& default_istruzione, bool& default_checkInvio);

    /**
     * @brief Invia messaggi alla seriale EV3 (solo Master)
     * 
     * @param tipo_dispositivo Tipo del dispositivo destinatario
     * @param ID_dispositivo ID univoco del dispositivo destinatario
     * @param istruzione Comando da inviare al dispositivo
     */
    void invioEV3(int tipo_dispositivo, int ID_dispositivo, String istruzione);

    /**
     * @brief Stabilisce connessione Bluetooth con ESP Slave (solo Master)
     * 
     * @param slaveName Nome Bluetooth del dispositivo ESP32 Slave
     */
    void connectBT(String slaveName);

    /**
     * @brief Invia messaggio sicuro con conferma a ESP via Bluetooth
     * 
     * @param id ID del dispositivo ESP destinatario
     * @param istruzione Comando da inviare
     */
    void invioSicuroEsp(int id, String istruzione);

    /**
     * @brief Funzione generale per invio sicuro a qualsiasi dispositivo
     * 
     * @param tipo Tipo di dispositivo destinatario
     * @param ID ID univoco del dispositivo destinatario
     * @param istruzione Comando da eseguire
     */
    void invioSicuro(int tipo, int ID, String istruzione);

    /**
     * @brief Invia messaggio a ESP via Bluetooth senza attendere conferma
     * 
     * @param istruzione Comando da inviare
     */
    void invioESPBT(String istruzione);

    /**
     * @brief Invia messaggio a ESP via UART0
     * 
     * @param istruzione Comando da inviare
     */
    void invioESPUART0(String istruzione);

    /**
     * @brief Riceve messaggi da ESP via Bluetooth
     * 
     * @param[out] tipo Tipo di dispositivo mittente
     * @param[out] ID ID del dispositivo mittente
     * @param[out] checkInvio Flag di conferma del messaggio
     * @return String contenente l'istruzione ricevuta
     */
    String ricezioneESPBT(int &tipo, int &ID, bool &checkInvio);

    /**
     * @brief Riceve messaggi da UART0 (Serial)
     * 
     * @param[out] tipo Tipo di dispositivo mittente
     * @param[out] ID ID del dispositivo mittente
     * @param[out] checkInvio Flag di conferma del messaggio
     * @return String contenente l'istruzione ricevuta
     */
    String ricezioneESPUART0(int &tipo, int &ID, bool &checkInvio);

    /**
     * @brief Riceve messaggi da UART2 (SerialEV3)
     * 
     * @param[out] tipo Tipo di dispositivo mittente
     * @param[out] ID ID del dispositivo mittente
     * @param[out] checkInvio Flag di conferma del messaggio
     * @return String contenente l'istruzione ricevuta
     */
    String ricezioneESPUART2(int &tipo, int &ID, bool &checkInvio);

    // ==================== THREADING FUNCTIONS ====================

    /**
     * @brief Inizializza il sistema di threading per slave/extender
     * 
     * Crea il task per gestire la ricezione e il processing dei messaggi.
     * 
     * @return true se l'inizializzazione è riuscita, false altrimenti
     */
    bool initThreading();

    /**
     * @brief Ferma tutti i thread attivi
     */
    void stopThreading();

    /**
     * @brief Imposta la funzione callback per processare i messaggi del dispositivo
     * 
     * @param handler Puntatore alla funzione che gestirà i messaggi
     */
    void setMessageHandler(void (*handler)(String));

    /**
     * @brief Task statico per la gestione dei messaggi (FreeRTOS)
     * 
     * @param parameter Puntatore all'istanza della classe
     */
    static void messageTask(void* parameter);

    /**
     * @brief Gestisce la ricezione e il processing dei messaggi (chiamata dal thread)
     */
    void handleMessages();

    /**
     * @brief Invia conferma di ricezione del messaggio
     * 
     * @param tipo Tipo del dispositivo mittente
     * @param ID ID del dispositivo mittente
     * @param istruzione Istruzione ricevuta da confermare
     */
    void inviaConferma(int tipo, int ID, String istruzione);

    /**
     * @brief Versione semplificata senza threading per gestione manuale dei messaggi
     * 
     * @return true se un messaggio è stato processato
     */
    bool processMessages();

    void invioMasterToExtender(int extenderID, String istruzione);

    bool reconnectBluetooth();
};

#endif // AL_THREADING_COMPLETE_H