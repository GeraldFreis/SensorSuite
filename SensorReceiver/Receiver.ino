#include <SPI.h>
#include <RF24.h>
#include <stdint.h>


typedef struct __attribute__((packed)){
    uint8_t control_chan; // control channel; default 0; if not then it requests switching
    uint8_t dHT_h_val;
    uint8_t dHT_t_val; 
    uint16_t sm_val; // soil moisture value
    uint16_t uSDist; // ultrasonic distance
    uint8_t s; // any signal or error chars
} NRFCommandStruct;




RF24 radio(9, 10);   // CE, CSN

const byte address[6] = "00001";

void setup()
{
    Serial.begin(115200);

    delay(2000);

    Serial.println("Starting radio...");
    
    SPI.begin();

    if (!radio.begin(&SPI)) {
        Serial.println("Radio failed!");
        while (1);
    }

    radio.setChannel(76);                 // Match Channel 76
    radio.setDataRate(RF24_1MBPS);        // Set Data Rate BEFORE opening pipes
    radio.setPALevel(RF24_PA_LOW);
    radio.setPayloadSize(32);             // Match static 32-byte payload size
    radio.setAutoAck(true);

    radio.openReadingPipe(1, address);
    radio.startListening();

    Serial.println("Listening...");
}

void loop()
{
       
    if (radio.available()) {
        NRFCommandStruct nfc;

        radio.read(&nfc, sizeof(NRFCommandStruct));

        Serial.print(nfc.sm_val);

        Serial.print(",");

        Serial.print(nfc.dHT_h_val);

        Serial.print(",");

        Serial.print(nfc.dHT_t_val);

        Serial.print(",");

        Serial.print(nfc.s);

        Serial.print(",");

        Serial.print(nfc.uSDist);

        Serial.println(",");

    }
}