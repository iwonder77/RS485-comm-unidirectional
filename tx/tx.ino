/**
* Interactive: NA
* File: tx.ino
* Description: Transmitter sketch of the unidirectional RS-485 communication
*              between two microcontrollers. Polls an MFRC522-family RFID
*              reader over I2C; whenever a tag is detected and successfully
*              read, the raw bytes from page 4 are framed into a
*              TagDataPacket and shipped over RS-485.
*
* Author: Isai Sanchez
* Date: 8-29-25
* Hardware: Sparkfun ESP32-C3 Pro Micro, Sparkfun SP3485 RS485 transceiver
*           breakout, WS1850S / MFRC522-compatible I2C RFID reader
*/

#include <Wire.h>

#include "src/CommPacket.h"
#include "src/Config.h"
#include "src/Reader.h"

#define RS485 Serial1
#define RS485_RX 20   // ESP32C3 RX <-- SP3485 TX-O
#define RS485_TX 21   // ESP32C3 TX --> SP3485 RX-I
#define RS485_RTS 10  // ESP32C3 GPIO10 --> SP3485 RTS (transmit enable pin)
#define RS485_TRANSMIT HIGH
#define RS485_RECEIVE LOW
#define BAUD_RATE 9600

#define LED_PIN 7

Reader reader("RFID", 0);

uint32_t last_poll_ms = 0;

void sendTagPacket(const uint8_t *data) {
  TagDataPacket pkt;
  pkt.START1 = 0xAA;
  pkt.START2 = 0x55;
  memcpy(pkt.data, data, TAG_DATA_LEN);
  pkt.CHK = xorChecksum(pkt);

  digitalWrite(LED_PIN, HIGH);
  RS485.write((uint8_t *)&pkt, sizeof(pkt));
  RS485.flush();
  digitalWrite(LED_PIN, LOW);

  Serial.print("Sent packet, data: ");
  for (uint8_t i = 0; i < TAG_DATA_LEN; i++) {
    if (pkt.data[i] < 0x10) Serial.print('0');
    Serial.print(pkt.data[i], HEX);
    Serial.print(' ');
  }
  Serial.println();
}

// ========== SETUP ===========
void setup() {
  Serial.begin(9600);
  Wire.begin();

  pinMode(RS485_RTS, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  // start with LED off; it pulses high while a packet is being transmitted
  digitalWrite(LED_PIN, LOW);

  // set RS485 device to TRANSMIT mode at startup (unidirectional link)
  digitalWrite(RS485_RTS, RS485_TRANSMIT);

  // set the baud rate
  // the longer the wire the slower you should set the transmission rate
  // anything here (300, 1200, 2400, 14400, 19200, etc) MUST BE THE SAME
  // AS THE RECEIVER UNIT
  RS485.begin(BAUD_RATE, SERIAL_8N1, RS485_RX, RS485_TX);

  reader.init();

  Serial.println("TX ready");
}

// ========== LOOP ==========
void loop() {
  uint32_t now = millis();
  if (now - last_poll_ms >= config::POLL_INTERVAL_MS) {
    last_poll_ms = now;
    reader.update();

    if (reader.hasNewData()) {
      sendTagPacket(reader.getData());
      reader.clearNewData();
    }
  }
}
