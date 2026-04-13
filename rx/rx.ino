/**
* Interactive: NA
* File: rx.ino
* Description: Receiver sketch of the unidirectional RS-485 communication
*              between two microcontrollers. Parses incoming TagDataPacket
*              frames and prints the raw RFID tag bytes to the serial monitor.
*
* Author: Isai Sanchez
* Date: 8-29-25
* Hardware: Sparkfun ESP32-C3 Pro Micro, Sparkfun SP3485 RS485 transceiver
*           breakout
*/

#include "src/CommPacket.h"

#define RS485 Serial1
#define RS485_RX 20    // ESP32C3 RX <-- SP3485 TX-O
#define RS485_TX 21    // ESP32C3 TX --> SP3485 RX-I
#define RS485_RTS 10   // ESP32C3 GPIO10 --> SP3485 RTS (transmit enable pin)
#define RS485_TRANSMIT HIGH
#define RS485_RECEIVE LOW
#define BAUD_RATE 9600

#define LED_PIN 7

enum RxState { WAIT_START1,
               WAIT_START2,
               READ_DATA };

RxState packetState = WAIT_START1;
uint8_t buffer[sizeof(TagDataPacket)];
uint8_t packetIndex = 0;

bool validateChecksum(const uint8_t *buf) {
  TagDataPacket pkt;
  memcpy(&pkt, buf, sizeof(TagDataPacket));

  uint8_t sum = xorChecksum(pkt);
  if (sum != pkt.CHK) {
    Serial.print("Checksum mismatch. Expected: 0x");
    Serial.print(sum, HEX);
    Serial.print(", Got: 0x");
    Serial.println(pkt.CHK, HEX);
    return false;
  }
  return true;
}

void processPacket(const uint8_t *buf) {
  TagDataPacket pkt;
  memcpy(&pkt, buf, sizeof(TagDataPacket));

  Serial.print("Valid Packet Received -> data: ");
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

  pinMode(RS485_RTS, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  // start with LED off; it pulses high when a valid packet is received
  digitalWrite(LED_PIN, LOW);

  // set RS485 device to RECEIVE mode at startup (this sketch never transmits)
  digitalWrite(RS485_RTS, RS485_RECEIVE);

  // set the baud rate
  // the longer the wire the slower you should set the transmission rate
  // anything here (300, 1200, 2400, 14400, 19200, etc) MUST BE THE SAME
  // AS THE SENDER UNIT
  RS485.begin(BAUD_RATE, SERIAL_8N1, RS485_RX, RS485_TX);

  Serial.println("RS485 Receiver Ready");
}

// ========== LOOP ==========
void loop() {
  // look for something on the serial pin
  while (RS485.available()) {
    // read the incoming byte
    uint8_t byteIn = RS485.read();

    switch (packetState) {
      case WAIT_START1:
        if (byteIn == 0xAA) {
          // first header byte valid, store and wait for second header byte
          buffer[0] = byteIn;
          packetIndex = 1;
          packetState = WAIT_START2;
        } else {
          packetIndex = 0;
        }
        break;

      case WAIT_START2:
        if (byteIn == 0x55) {
          // both header bytes valid, store and proceed to read packet data
          buffer[1] = byteIn;
          packetIndex = 2;
          packetState = READ_DATA;
        } else {
          // not a valid frame; restart sync
          packetState = WAIT_START1;
          packetIndex = 0;
        }
        break;

      case READ_DATA:
        buffer[packetIndex++] = byteIn;
        if (packetIndex >= sizeof(TagDataPacket)) {
          // complete packet received, now validate and process data
          if (validateChecksum(buffer)) {
            processPacket(buffer);
            digitalWrite(LED_PIN, HIGH);
            delay(50);
            digitalWrite(LED_PIN, LOW);
          } else {
            Serial.println("Checksum failed");
          }
          // reset state for next packet
          packetState = WAIT_START1;
          packetIndex = 0;
        }
        break;
    }
  }
}
