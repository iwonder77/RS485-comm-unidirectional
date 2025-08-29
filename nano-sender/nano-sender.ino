#include <SoftwareSerial.h>

#define RS485_IO 5  // RS485 transmit/receive status (RE/DE) Pin (RE/DE: receive/data enable - these two are common together)
#define RS485_RX 6  // RS485 receive (RO) Pin (RO: Receive Out)
#define RS485_TX 7  // RS456 transmit (DI) Pin (DI: Data In)

#define RS485_TRANSMIT HIGH
#define RS485_RECEIVE LOW
#define LED_PIN 13
#define BAUD_RATE 9600

const int buttonPin = 2;
const unsigned long debounceDelay = 60;

volatile bool buttonPressed = false;
volatile unsigned long lastInterruptTime = 0;

uint8_t packetCounter = 0;

// RS485 object instance
SoftwareSerial RS485(RS485_RX, RS485_TX);

// force packing to avoid struct padding
struct __attribute__((packed)) WallStatusPacket {
  uint8_t START1;
  uint8_t START2;
  uint8_t BAT_ID;
  uint8_t NEG_STATE;
  uint8_t POS_STATE;
  uint8_t CHK;
};

// Define your 4 test packets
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

  pinMode(RS485_IO, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  pinMode(buttonPin, INPUT);
  attachInterrupt(digitalPinToInterrupt(buttonPin), handleButtonPress, RISING);

  // ensure onboard led is on
  digitalWrite(LED_PIN, HIGH);

  // set RS485 device to TRANSMIT mode at startup
  digitalWrite(RS485_IO, RS485_TRANSMIT);

  // set the baud rate
  // the longer the wire the slower you should set the transmission rate
  // anything here (300, 1200, 2400, 14400, 19200, etc) MUST BE THE SAME
  // AS THE SENDER UNIT
  RS485.begin(BAUD_RATE);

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
