#pragma once
/**
 * CommPacket.h
 *
 * Defines the TagDataPacket used by the TX (sender) and the RX (receiver)
 * of the unidirectional RS-485 link. Centralized so both sides use identical
 * framing & checksum.
 *
 * NOTE: Keep this file identical in the tx/ and rx/ sketches. Both copies
 * must match byte-for-byte or the checksum will never validate.
 */

#include <Arduino.h>

// Number of raw data bytes read from the RFID tag. A single NTAG page is
// 4 bytes; bump this if you later want to read more pages at once.
constexpr uint8_t TAG_DATA_LEN = 4;

struct __attribute__((packed)) TagDataPacket {
  uint8_t START1;
  uint8_t START2;
  uint8_t data[TAG_DATA_LEN];
  uint8_t CHK;
};

static_assert(sizeof(TagDataPacket) == 3 + TAG_DATA_LEN,
              "TagDataPacket must be TAG_DATA_LEN + 3 bytes (packed)");

// XOR checksum across the payload bytes only (headers & CHK excluded).
inline uint8_t xorChecksum(const TagDataPacket &pkt) {
  uint8_t sum = 0;
  for (uint8_t i = 0; i < TAG_DATA_LEN; i++) {
    sum ^= pkt.data[i];
  }
  return sum;
}
