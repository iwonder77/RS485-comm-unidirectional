/**
* Interactive: NA
* File: rx.ino
* Description: Receiver sketch of the unidirectional RS-485 communication between two microcontrollers
*
* Author: Isai Sanchez
* Date: 8-29-25
* Hardware: Sparkfun's SP3485 based RS485 transceiver breakout
*
* Notes:
* - packets being received describe the data used in the Jumper Cable Toy Car interactive at the Auto Shop at MONC
*/

#define RS485 Serial1
#define RS485_RX 20   // ESP32C3 RX <-- SP3485 TX-O
#define RS485_TX 21   // ESP32C3 TX --> SP3485 RX-I
#define RS485_RTS 10  // ESP32C3 GPIO10 --> SP3485 RTS (transmit enable pin)
#define RS485_TRANSMIT HIGH
#define RS485_RECEIVE LOW
#define BAUD_RATE 9600

#define LED_PIN 7

// force packing to avoid struct padding
struct __attribute__((packed)) WallStatusPacket {
  uint8_t START1;
  uint8_t START2;
  uint8_t BAT_ID;
  uint8_t NEG_STATE;
  uint8_t POS_STATE;
  uint8_t CHK;
};

enum RxState { WAIT_START1,
               WAIT_START2,
               READ_DATA };

RxState packetState = WAIT_START1;
uint8_t buffer[sizeof(WallStatusPacket)];
uint8_t packetIndex = 0;

uint8_t calculateChecksum(const WallStatusPacket &pkt) {
  uint8_t sum = 0;
  sum ^= pkt.BAT_ID;
  sum ^= pkt.NEG_STATE;
  sum ^= pkt.POS_STATE;
  return sum;
}

bool validateChecksum(const uint8_t *buf) {
  WallStatusPacket pkt;
  memcpy(&pkt, buf, sizeof(WallStatusPacket));

  uint8_t sum = calculateChecksum(pkt);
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
  WallStatusPacket pkt;
  memcpy(&pkt, buf, sizeof(WallStatusPacket));

  Serial.print("Valid Packet Received -> BAT_ID: ");
  Serial.print(pkt.BAT_ID);
  Serial.print(", NEG_STATE: ");
  Serial.print(pkt.NEG_STATE);
  Serial.print(", POS_STATE: ");
  Serial.println(pkt.POS_STATE);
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
        if (packetIndex >= sizeof(WallStatusPacket)) {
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
