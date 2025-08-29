#include <FastLED.h>

#define LED_PIN 3  // Change if your Dig Uno data pin is different
#define NUM_LEDS 59
#define BRIGHTNESS 20
#define LED_TYPE WS2812B
#define COLOR_ORDER RGB

CRGB leds[NUM_LEDS];

// GPIO inputs
#define TRIGGER_GREEN 15
#define TRIGGER_SPARK 12
#define TRIGGER_DIMWHITE 2  // GPIO_2 on the ESP32

// Variables for pulsing effect
unsigned long pulseStartTime = 0;

void setup() {
  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);
  FastLED.setBrightness(255 * BRIGHTNESS / 100);

  pinMode(TRIGGER_GREEN, INPUT);
  pinMode(TRIGGER_SPARK, INPUT);
  pinMode(TRIGGER_DIMWHITE, INPUT);

  FastLED.clear();
  greenFill();
  delay(1000);
  FastLED.show();
}

void loop() {
  if (digitalRead(TRIGGER_GREEN) == HIGH) {
    greenFill();
  } else if (digitalRead(TRIGGER_SPARK) == HIGH) {
    dimWhitePulse();
  } else if (digitalRead(TRIGGER_DIMWHITE) == HIGH) {
    sparkFlicker();
  } else {
    FastLED.clear();
    FastLED.show();
  }
}

// ===== Green fill animation =====
void greenFill() {
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Green;
    FastLED.show();
    delay(30);  // adjust speed of animation
  }
}

// ===== Spark / Flicker animation =====
void sparkFlicker() {
  FastLED.clear();

  // randomly light a few LEDs
  for (int i = 0; i < 10; i++) {
    int pos = random(NUM_LEDS);
    CRGB color;
    int r = random(3);
    if (r == 0) color = CRGB::White;
    else if (r == 1) color = CRGB::Yellow;
    else color = CRGB::Blue;

    leds[pos] = color;
  }

  FastLED.show();
  fadeToBlackBy(leds, NUM_LEDS, 50);  // quick fade-out
  delay(50);                          // flicker timing
}

// ===== Dim White Pulse animation =====
void dimWhitePulse() {
  if (pulseStartTime == 0) pulseStartTime = millis();

  unsigned long elapsed = millis() - pulseStartTime;

  // Create a sine wave between 10 and 80
  float phase = (elapsed / 1000.0) * 2.0 * PI;      // 2 second cycle
  uint8_t brightness = (45 + 35 * sin(phase)) * 3;  // Range: 10-80

  fill_solid(leds, NUM_LEDS, CRGB(brightness, brightness, brightness));
  FastLED.show();
  delay(30);
}
