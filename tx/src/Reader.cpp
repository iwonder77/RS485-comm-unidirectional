#include "Reader.h"
#include "Config.h"

// NOTE: must call Wire.begin() in setup() before we initialize the reader.
void Reader::init() {
  // Guard selects this reader's channel on the PCA9546A mux for the scope
  // of this call and disables all channels on destruction, so other I2C
  // devices on other channels remain isolated.
  MuxGuard guard(channel_);

  Serial.print("Testing ");
  Serial.print(name_);
  Serial.print(" Reader I2C Communication on Channel ");
  Serial.print(channel_);
  Serial.print(": ");

  Wire.beginTransmission(config::WS1850S_I2C_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println("FAILED - I2C Communication ERROR");
    reader_ok_ = false;
    return;
  }

  Serial.println(" SUCCESS");
  reader_ok_ = true;

  // initialize hardware instance
  reader_.PCD_Init();
}

void Reader::update() {
  if (!reader_ok_) {
    return;
  }

  // Same scoped mux selection as init(): everything below talks to the
  // MFRC522 on channel_, and the mux is disabled when update() returns.
  MuxGuard guard(channel_);

  uint32_t now = millis();
  bool tag_detected = false;

  // --- TAG DETECTION ---
  if (reader_.PICC_IsNewCardPresent() && reader_.PICC_ReadCardSerial()) {
    tag_detected = true;

    bool is_same_tag = (last_UID_length_ == reader_.uid.size) &&
                       compareUID(last_UID_, last_UID_length_,
                                  reader_.uid.uidByte, reader_.uid.size);

    memcpy(last_UID_, reader_.uid.uidByte, reader_.uid.size);
    last_UID_length_ = reader_.uid.size;

    last_seen_time_ = now;
    consecutive_fails_ = 0;

    switch (tag_state_) {
    case TagState::Absent:
      tag_state_ = TagState::Detecting;
      first_seen_time_ = now;
      Serial.print(name_);
      Serial.println(": New tag detected!");
      break;

    case TagState::Detecting:
      // debounce guards against false positives
      if (now - first_seen_time_ > config::TAG_DEBOUNCE_TIME) {
        tag_state_ = TagState::Confirmed;
        tag_read_ = false;
        read_attempts_ = 0;
        Serial.print(name_);
        Serial.println(": Tag confirmed present, reading data");
      }
      break;

    case TagState::Confirmed:
      // tag swap: throw away state and start debounce over for the new tag
      if (!is_same_tag) {
        tag_state_ = TagState::Detecting;
        first_seen_time_ = now;
        Serial.print(name_);
        Serial.println(": Different tag detected, clearing previous data");
        clearTagData();
        break;
      }
      // same tag still here, read data once per placement
      if (!tag_read_) {
        readTagData();
        if (tag_read_) {
          Serial.print(name_);
          Serial.print(": Read ");
          Serial.print(TAG_DATA_LEN);
          Serial.println(" bytes from tag");
        } else {
          read_attempts_++;
          if (read_attempts_ >= config::MAX_READ_ATTEMPTS) {
            Serial.print(name_);
            Serial.println(": Tag present but unreadable after max attempts");
            // tag is physically here but unreadable; stop hammering it.
          }
        }
      }
      break;

    case TagState::Departing:
      tag_state_ = TagState::Detecting;
      first_seen_time_ = now;
      Serial.print(name_);
      Serial.println(": Tag returned!");
      break;

    default:
      break;
    }
  }

  // --- ABSENCE DETECTION ---
  if (!tag_detected && tag_state_ != TagState::Absent) {
    consecutive_fails_++;

    switch (tag_state_) {
    case TagState::Detecting:
      if (consecutive_fails_ > 2) {
        tag_state_ = TagState::Absent;
        Serial.print(name_);
        Serial.println(": Tag detection failed");
        clearTagData();
      }
      break;

    case TagState::Confirmed:
      if (consecutive_fails_ >= config::TAG_PRESENCE_THRESHOLD) {
        tag_state_ = TagState::Departing;
        Serial.print(name_);
        Serial.println(": Tag removed");
        clearTagData();
      }
      break;

    case TagState::Departing:
      if (now - last_seen_time_ > config::TAG_ABSENCE_TIMEOUT) {
        tag_state_ = TagState::Absent;
        Serial.print(name_);
        Serial.println(": Tag removal confirmed");
      }
      break;

    default:
      break;
    }
  }
}

void Reader::printStatus() const {
  switch (tag_state_) {
  case TagState::Absent:
    Serial.println("No card");
    break;
  case TagState::Detecting:
    Serial.println("Detecting...");
    break;
  case TagState::Confirmed:
    Serial.println("Tag present");
    break;
  case TagState::Departing:
    Serial.println("Card removed (confirming...)");
    break;
  }
}

void Reader::clearTagData() {
  last_UID_length_ = 0;
  memset(last_UID_, 0, sizeof(last_UID_));
  memset(tag_data_, 0, sizeof(tag_data_));
  tag_read_ = false;
  data_ready_ = false;
  read_attempts_ = 0;
}

void Reader::readTagData() {
  if (!reader_ok_ || tag_state_ != TagState::Confirmed)
    return;

  Serial.print(name_);
  Serial.println(": Reading tag data...");

  // MIFARE_Read fills 16 bytes (4 pages) + 2 CRC bytes into the buffer.
  // We only keep the first TAG_DATA_LEN bytes, which correspond to page 4.
  byte buffer[18];
  byte bufferSize = sizeof(buffer);

  if (reader_.MIFARE_Read(config::TAG_START_PAGE, buffer, &bufferSize) !=
      MFRC522::StatusCode::STATUS_OK) {
    Serial.print(name_);
    Serial.println(": Failed to read card data");
    return;
  }

  memcpy(tag_data_, buffer, TAG_DATA_LEN);
  tag_read_ = true;
  data_ready_ = true;

  // Don't halt the card so continuous presence detection keeps working.
  reader_.PCD_StopCrypto1();
}

// ========== UTILITY FUNCTIONS ==========
bool Reader::compareUID(byte *uid1, uint8_t len1, byte *uid2, uint8_t len2) {
  return (len1 == len2) && memcmp(uid1, uid2, len1) == 0;
}
