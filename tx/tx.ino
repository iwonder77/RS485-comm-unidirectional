/**
* Interactive: NA
* File: tx.ino
* Description: Transmitter sketch of the unidirectional RS-485 communication between two microcontrollers
*
* Author: Isai Sanchez
* Date: 8-29-25
* Hardware: Sparkfun's SP3485 based RS485 transceiver breakout
*
* Notes:
* - packets being sent describe the data used in the Jumper Cable Toy Car interactive at the Auto Shop at MONC
*/
#define RS485 Serial1
#define RS485_RX 20   // ESP32C3 RX <-- SP3485 TX-O
#define RS485_TX 21   // ESP32C3 TX --> SP3485 RX-I
#define RS485_RTS 10  // ESP32C3 GPIO10 --> SP3485 RTS (transmit enable pin)
#define RS485_TRANSMIT HIGH
#define RS485_RECEIVE LOW
#define BAUD_RATE 9600

#define BUTTON_PIN 8
#define LED_PIN 7

const unsigned long debounceDelay = 60;

volatile bool buttonPressed = false;
volatile unsigned long lastInterruptTime = 0;

uint8_t packetCounter = 0;

// force packing to avoid struct padding
struct __attribute__((packed)) WallStatusPacket {
  uint8_t START1;
  uint8_t START2;
  uint8_t BAT_ID;
  uint8_t NEG_STATE;
  uint8_t POS_STATE;
  uint8_t CHK;
};

// define your 4 test packets
WallStatusPacket dummyPackets[4] = {
  { 0xAA, 0x55, 0, 0, 0, 0 },  // No connection
  { 0xAA, 0x55, 1, 1, 1, 0 },  // 6V battery
  { 0xAA, 0x55, 2, 1, 1, 0 },  // 12V battery (correct)
  { 0xAA, 0x55, 3, 1, 1, 0 }   // 16V battery
};

void handleButtonPress() {
  unsigned long currentTime = millis();
  if (currentTime - lastInterruptTime > debounceDelay) {
    buttonPressed = true;
    lastInterruptTime = currentTime;
  }
}

uint8_t calculateChecksum(const WallStatusPacket &pkt) {
  uint8_t sum = 0;
  sum ^= pkt.BAT_ID;
  sum ^= pkt.NEG_STATE;
  sum ^= pkt.POS_STATE;
  return sum;
}

void sendPacketByCounter(uint8_t packetIndex) {
  // calc checksum
  dummyPackets[packetIndex].CHK = calculateChecksum(dummyPackets[packetIndex]);
  digitalWrite(LED_PIN, HIGH);
  RS485.write((uint8_t *)&dummyPackets[packetIndex], sizeof(WallStatusPacket));
  RS485.flush();
  digitalWrite(LED_PIN, LOW);
}

// ========== SETUP ===========
void setup() {
  Serial.begin(9600);

  pinMode(RS485_RTS, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), handleButtonPress, FALLING);

  // start with LED off; it pulses high while a packet is being transmitted
  digitalWrite(LED_PIN, LOW);

  // set RS485 device to TRANSMIT mode at startup
  digitalWrite(RS485_RTS, RS485_TRANSMIT);

  // set the baud rate
  // the longer the wire the slower you should set the transmission rate
  // anything here (300, 1200, 2400, 14400, 19200, etc) MUST BE THE SAME
  // AS THE SENDER UNIT
  RS485.begin(BAUD_RATE, SERIAL_8N1, RS485_RX, RS485_TX);

  Serial.println("Sender ready");
}

// ========== LOOP ==========
void loop() {
  if (buttonPressed) {
    buttonPressed = false;
    sendPacketByCounter(packetCounter);
    packetCounter = (packetCounter + 1) % 4;
  }
  // inter-packet delay
  delay(10);
}
