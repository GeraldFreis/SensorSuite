#include <cstdint>
#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/binary_info.h"
#include "pico/sync.h"
#include "pico/time.h"

#include "hardware/gpio.h"
#include "hardware/spi.h"


// defining multicore
mutex_t mtx;

// defining pins

// nrf pins
constexpr uint8_t NRF_CE = 17;
constexpr uint8_t NRF_CSN = 15;
constexpr uint8_t NRF_MISO = 16; 
constexpr uint8_t NRF_MOSI = 19;
constexpr uint8_t NRF_SCK = 18;

// Ultrasonic sensor pins
constexpr uint8_t US_TRIG = 6;
constexpr uint8_t US_ECHO = 7;

static uint16_t counter = 0;
// ADXL sensor pins

// defining NRF extraneous vars
constexpr int RF24_SPI_SPEED = 10000000;
constexpr uint8_t RF_DR_LOW = 5;
constexpr uint8_t RF_DR_HIGH = 3;

constexpr uint8_t R_REGISTER = 0x00;
constexpr uint8_t W_REGISTER = 0x20;

constexpr uint8_t address[5] = {'0', '0', '0', '0', '1'}; // pipe address

constexpr uint8_t rf24Max(uint8_t a, uint8_t b) { return a > b ?  a: b; }
constexpr uint8_t rf24Min(uint8_t a, uint8_t b) { return a < b ?  a: b; }


typedef struct __attribute__((packed)) {
  uint8_t channel;  // in case we want to switch channel
  uint8_t x_val; // x movement
  uint8_t y_val; // y movement
  uint8_t z_val; // z movement
  uint16_t uSDist;
} NRFCommandStruct;

void startSPI();
void startNRF();
void startUS();
void startADXL();

void flushNRFTX();
void flushNRFRX();

void writeRegister(uint8_t reg, uint8_t val);
void writeRegister(uint8_t reg, const uint8_t *buff, uint8_t size);
uint8_t readRegister(uint8_t reg);
void readRegister(uint8_t reg, uint8_t *buf, uint8_t len);
uint8_t write(const void *buf, uint8_t len);

static NRFCommandStruct nrfcStructPL;

// reading the ultrasonic sensor's values 
bool readUltraSensor(uint16_t *return_val_ptr) {
    gpio_put(US_TRIG, 0);
    sleep_us(2);

    // triggering
    gpio_put(US_TRIG, 1);
    sleep_us(10);
    gpio_put(US_TRIG, 0);
    
    // reading first echo
    absolute_time_t timeout = make_timeout_time_us(10000);

    while(! gpio_get(US_ECHO)) {
        if(time_reached(timeout)) return false;
    }

    absolute_time_t start_time = get_absolute_time();
    
    while(gpio_get(US_ECHO)) {
        if(time_reached(timeout)) return false;
    }

    int64_t diff = absolute_time_diff_us(start_time, get_absolute_time());

    *return_val_ptr = static_cast<uint16_t>(diff / 58);

    return true;
}

void readADXLSensor(uint8_t *return_val_ptr) {
    return;
}

void core0_entry_Rx_Sensors() {
    while (1) {
        sleep_ms(10000);

        uint16_t US_dist;
        uint8_t ADXL[3] = {0, 0, 0};    // Ultrasonic distance and  x,y,z outputs
        
        if(!readUltraSensor(&US_dist)) { printf("Error when reading US sensor\n"); }
        readADXLSensor(ADXL);

        mutex_enter_blocking(&mtx);
        nrfcStructPL.uSDist = static_cast<uint16_t>(US_dist);
        nrfcStructPL.x_val = static_cast<uint8_t>(ADXL[0]);
        nrfcStructPL.y_val = static_cast<uint8_t>(ADXL[1]);
        nrfcStructPL.z_val = static_cast<uint8_t>(ADXL[2]);
        nrfcStructPL.channel = 76;

        mutex_exit(&mtx);

        multicore_fifo_push_blocking(0x01);

        counter++;
        
    }
}   

void core1_entry_Tx_Payload() {
    NRFCommandStruct localPacket;
    // reading sensor values from fifo
    while(1) {
        uint32_t res = multicore_fifo_pop_blocking();

        if(res == 0x01) {

            mutex_enter_blocking(&mtx);
            localPacket = nrfcStructPL;
            mutex_exit(&mtx);

            bool ok = write(&localPacket, sizeof(localPacket));
            
            
            
            

            if(ok) { 
                printf("Sent successfully\n"); // ack
                gpio_put(25, 1);
                sleep_ms(100);
                gpio_put(25, 0);
            }
            else printf("Tx Failed\n");

        } else {
            printf("Error in core0");
        }
    
    }

}


int main(void) {
    mutex_init(&mtx);
    stdio_init_all();

    startSPI();
    startNRF();

    multicore_launch_core1(core1_entry_Tx_Payload);

    core0_entry_Rx_Sensors();

}


void startSPI() {
    spi_init(spi0, RF24_SPI_SPEED);
    spi_set_slave(spi0, false);     // I want the pico chip to act as master

    gpio_set_function(NRF_MISO, GPIO_FUNC_SPI);
    gpio_set_function(NRF_SCK, GPIO_FUNC_SPI);
    gpio_set_function(NRF_MOSI, GPIO_FUNC_SPI);

    bi_decl(bi_3pins_with_func(NRF_MISO, NRF_MOSI, NRF_SCK, GPIO_FUNC_SPI));
}
void startNRF() {
    // setting up pins
    gpio_init(NRF_CE);
    gpio_init(NRF_CSN);
    gpio_init(25);


    gpio_set_dir(NRF_CE, GPIO_OUT);
    gpio_set_dir(NRF_CSN, GPIO_OUT);
    gpio_set_dir(25, GPIO_OUT);


    gpio_put(NRF_CE, 0);
    gpio_put(NRF_CSN, 1);
    gpio_put(25, 1);


    sleep_ms(100);

    writeRegister(0x04, 0x5F);

    // Set RF_SETUP: 1Mbps, PA_LOW (2dBm)
    // Bit 3 = RF_DR_HIGH, Bit 5 = RF_DR_LOW, Bits 1-2 = RF_PWR
    // 1Mbps -> RF_DR_HIGH=0, RF_DR_LOW=0
    uint8_t setup = (2 << 1); // PA LOW
    writeRegister(0x06, setup);

    writeRegister(0x1C, 0);     // Disable dynamic payloads
    writeRegister(0x01, 0x3F);  // Enable Auto-ACK on all pipes
    writeRegister(0x02, 0x03);  // Enable RX pipes 0 and 1
    
    for (uint8_t i = 0; i < 6; ++i) {
        writeRegister(static_cast<uint8_t>(0x11 + i), 32); // Static 32-byte payload
    } 
    
    writeRegister(0x03, 0x03);  // 5-byte address width
    writeRegister(0x05, 76);    // Channel 76

    flushNRFRX();
    flushNRFTX();

    // PWR_UP = 1, PRIM_RX = 0 (PTX), EN_CRC = 1, CRCO = 1 (2 bytes CRC)
    writeRegister(0x00, 0x0E);
    sleep_ms(5);

    // opening pipe
    writeRegister(0x0A, address, 5);
    writeRegister(0x10, address, 5);

    // pa level
    setup = readRegister(0x06);
    setup &= ~0x06;  // Clear existing PA bits (bits 1 and 2)
    setup |= (2 << 1); // Set PA to RF24_PA_LOW (bits = '10')
    writeRegister(0x06, setup);

    // stop listening
    gpio_put(NRF_CE, 0);
    sleep_ms(100);
    flushNRFTX();

    uint8_t config_reg = readRegister(0x00);
    config_reg = static_cast<uint8_t>(config_reg & ~ (1 << 0));
    writeRegister(0x00, config_reg);

    gpio_put(25, 0);

}
void startUS() {
    gpio_init(US_ECHO);
    gpio_init(US_TRIG);

    gpio_set_dir(US_TRIG, GPIO_OUT);
    gpio_set_dir(US_ECHO, GPIO_IN);

    gpio_put(US_TRIG, 0);
}
void startADXL() {
    return;
}

void writeRegister(uint8_t reg, uint8_t val) {

    uint8_t buf[2] = { static_cast<uint8_t> (W_REGISTER | reg ) , val};
    
    gpio_put(NRF_CSN, 0);
    spi_write_blocking(spi0, buf, sizeof(buf));

    gpio_put(NRF_CSN, 1);
}

void writeRegister(uint8_t reg, const uint8_t *buff, uint8_t size) {
    if(size <= 0) return;

    // transferring buffer into a different buffer
    uint8_t buf[size+1];
    buf[0] = W_REGISTER | reg;

    gpio_put(NRF_CSN, 0);

    for(int i = 0; i < size; i++) {
        buf[i+1] = buff[i];
    }

    spi_write_blocking(spi0, buf, sizeof(buf));

    gpio_put(NRF_CSN, 1);
}

void flushNRFTX() {
    uint8_t buf = 0xE1;

    gpio_put(NRF_CSN, 0);

    spi_write_blocking(spi0, &buf, sizeof(buf));
    
    gpio_put(NRF_CSN, 1);

}

void flushNRFRX() {
    uint8_t buf = 0xE2;

    gpio_put(NRF_CSN, 0);

    spi_write_blocking(spi0, &buf, sizeof(buf));
    
    gpio_put(NRF_CSN, 1);
}

uint8_t write(const void *buf, uint8_t len) {

    uint8_t PL[33] = {}, W_TX_PL = 0xA0, W_PAD = 0x00, STATUS = 0x07, bytes_sent = 0;

    const uint8_t* current = reinterpret_cast<const uint8_t *>(buf);

    // filling payload
    PL[0] = W_TX_PL;

    uint8_t payload_len = len > 32 ? 32 : len;

    for (uint8_t i = 0; i < payload_len; ++i) {
        PL[i + 1] = current[i];
    }

    flushNRFTX();
    writeRegister(STATUS, (1 << 4) | (1 << 5) | (1 << 6));

    gpio_put(NRF_CSN, 0);
    spi_write_blocking(spi0, PL, sizeof(PL));
    
    gpio_put(NRF_CSN, 1);
    

    // Pulse CE HIGH for >10us to transmit
    gpio_put(NRF_CE, 1);
    sleep_us(15);
    gpio_put(NRF_CE, 0);

    // Poll STATUS register (0x07) for TX_DS (success) or MAX_RT (failed)
    uint32_t timer = 0;
    while (timer < 100) { // 100ms timeout
        sleep_ms(1);
        uint8_t status = readRegister(STATUS);
        
        if (status & (1 << 5)) { // TX_DS: Ack received!
            writeRegister(STATUS, (1 << 5)); // Clear flag
            return 1; 
        }
        if (status & (1 << 4)) { // MAX_RT: Retries exceeded / No ACK
            writeRegister(0x07, (1 << 4)); 
            flushNRFTX();
            return 0; 
        }
        timer++;
    }
    return 0; // Timeout
}

uint8_t readRegister(uint8_t reg) {
    uint8_t tx[2] = {static_cast<uint8_t>(R_REGISTER | reg), 0xFF}, rx[2];

    gpio_put(NRF_CSN, 0);

    spi_write_read_blocking(spi0, tx, rx, 2);

    gpio_put(NRF_CSN, 1);

    return rx[1];
}

void readRegister(uint8_t reg, uint8_t *buf, uint8_t len) {
    if (buf == nullptr || len == 0 || len > 32) {
        return;
    }

    uint8_t tx[33] = {};
    uint8_t rx[33] = {};

    tx[0] = R_REGISTER | (reg & 0x1F);

    for (uint8_t i = 1; i <= len; ++i) {
        tx[i] = 0xFF;
    }

    gpio_put(NRF_CSN, 0);
    spi_write_read_blocking(spi0, tx, rx, len + 1);
    gpio_put(NRF_CSN, 1);

    for (uint8_t i = 0; i < len; ++i) {
        buf[i] = rx[i + 1];
    }
}