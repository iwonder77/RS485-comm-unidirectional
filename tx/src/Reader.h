#pragma once

#include <Arduino.h>
#include <MFRC522Debug.h>
#include <MFRC522DriverI2C.h>
#include <MFRC522v2.h>
#include <Wire.h>

#include "CommPacket.h" // for TAG_DATA_LEN
#include "Config.h"
#include "MuxController.h"

enum class TagState : uint8_t {
  Absent,    // no tag present, waiting for first detection
  Detecting, // first detection, now must pass debounce
  Confirmed, // debounce passed, reading data
  Departing  // stopped seeing tag, confirming removal w/ debounce
};

// Reader class owns channel switching on mux for now
struct MuxGuard {
  MuxGuard(uint8_t ch) { MuxController::selectChannel(ch); }
  ~MuxGuard() { MuxController::disableChannel(); }
};

class Reader {
public:
  Reader(const char *name, uint8_t channel)
      : name_(name), channel_(channel), driver_(config::WS1850S_I2C_ADDR, Wire),
        reader_(driver_) {};

  void init();
  void update();
  void printStatus() const;

  TagState getTagState() const { return tag_state_; }
  uint8_t getChannel() const { return channel_; }
  bool getReaderStatus() const { return reader_ok_; }

  // Polling interface consumed by the sketch's main loop. hasNewData()
  // latches true once when a fresh read completes, and stays true until
  // the consumer calls clearNewData(). No callback is used.
  bool hasNewData() const { return data_ready_; }
  const uint8_t *getData() const { return tag_data_; }
  void clearNewData() { data_ready_ = false; }

private:
  const char *name_;
  uint8_t channel_;
  MFRC522DriverI2C driver_;
  MFRC522 reader_;
  bool reader_ok_ = false;

  uint8_t tag_data_[TAG_DATA_LEN]{};
  bool data_ready_ = false; // one-shot: fresh bytes waiting to be sent
  bool tag_read_ = false;   // latch: this tag's data already captured once
  uint8_t read_attempts_ = 0;

  TagState tag_state_ = TagState::Absent;
  uint32_t last_seen_time_ = 0;
  uint32_t first_seen_time_ = 0;

  uint8_t consecutive_fails_ = 0;
  uint8_t last_UID_[10]{};
  uint8_t last_UID_length_ = 0;

  void clearTagData();
  void readTagData();
  bool compareUID(uint8_t *uid1, uint8_t len1, uint8_t *uid2, uint8_t len2);
};
