#include <Arduino.h>
#include <FastLED.h>

#if defined(USE_BLUETOOTH)
  #include <BluetoothSerial.h>
  BluetoothSerial SerialBT;
#endif

#define LED_PIN     5
#define NUM_LEDS    5
#define BRIGHTNESS  40
#define ANIM_STEP   24
#define ANIM_INTERVAL_MS 20

// Effect presets
#define MODE_STATIC 0
#define MODE_FLOW   1
#define MODE_BLINK  2
#define MODE_MAX    2

#define VAL_MIN 0
#define VAL_50  128
#define VAL_MAX 255

CRGB    leds[NUM_LEDS];
uint8_t ledBrightness[NUM_LEDS];

static const size_t CMD_BUF_SIZE = 32;
char   cmdBuf[CMD_BUF_SIZE];
size_t cmdLen = 0;

uint8_t targetR = 0, targetG = 0, targetB = 0;
uint8_t targetCount = 0;
uint8_t targetMode = MODE_STATIC;
uint8_t masterBrightness = BRIGHTNESS;

// Linear triangle wave 255..128..255 over periodMs, with phase offset
uint8_t triWave(uint32_t periodMs, uint32_t phase) {
  uint32_t t = (millis() + phase) % periodMs;
  uint32_t half = periodMs / 2;
  if (t < half) return (uint8_t)(VAL_MAX - (VAL_MAX - VAL_50) * t / half);
  return (uint8_t)(VAL_50 + (VAL_MAX - VAL_50) * (t - half) / half);
}

void renderStatic() {
  for (int i = 0; i < NUM_LEDS; i++) {
    uint8_t target = (i < targetCount) ? 255 : 0;
    ledBrightness[i] = lerp8by8(ledBrightness[i], target, ANIM_STEP);
    leds[i].setRGB(targetR, targetG, targetB);
    leds[i].nscale8(ledBrightness[i]);
  }
}

// Flow: specified color flows left-to-right, each LED at a different VALUE phase
void renderFlow() {
  uint32_t period = 3000;
  uint32_t phaseStep = period / NUM_LEDS;
  for (int i = 0; i < NUM_LEDS; i++) {
    if (i < targetCount) {
      uint32_t phase = (uint32_t)(NUM_LEDS - i) * phaseStep;
      uint8_t v = triWave(period, phase);
      leds[i].setRGB(targetR, targetG, targetB);
      leds[i].nscale8(v);
      ledBrightness[i] = 255;
    } else {
      ledBrightness[i] = lerp8by8(ledBrightness[i], 0, ANIM_STEP);
      leds[i].setRGB(targetR, targetG, targetB);
      leds[i].nscale8(ledBrightness[i]);
    }
  }
}

// Blink: VALUE ease-out 50% -> 100%, then ease-in 100% -> 50%
void renderBlink() {
  uint32_t period = 1500;
  uint32_t t = millis() % period;
  uint32_t half = period / 2;
  uint8_t v;
  if (t < half) {
    // Rise: 50% -> 100% with ease-out (fast start, slow end)
    uint8_t x = (uint8_t)(t * 255 / half);
    uint8_t inv = 255 - x;
    uint8_t eased = 255 - (uint8_t)((inv * inv) / 255);
    v = VAL_50 + (uint8_t)((eased * (VAL_MAX - VAL_50)) / 255);
  } else {
    // Fall: 100% -> 50% with ease-in (slow start, fast end)
    uint8_t x = (uint8_t)((t - half) * 255 / half);
    uint8_t eased = (uint8_t)((x * x) / 255);
    v = VAL_MAX - (uint8_t)((eased * (VAL_MAX - VAL_50)) / 255);
  }

  for (int i = 0; i < NUM_LEDS; i++) {
    if (i < targetCount) {
      leds[i].setRGB(targetR, targetG, targetB);
      leds[i].nscale8(v);
      ledBrightness[i] = 255;
    } else {
      ledBrightness[i] = lerp8by8(ledBrightness[i], 0, ANIM_STEP);
      leds[i].setRGB(targetR, targetG, targetB);
      leds[i].nscale8(ledBrightness[i]);
    }
  }
}

void applyLeds() {
  FastLED.setBrightness(masterBrightness);
  switch (targetMode) {
    case MODE_FLOW:   renderFlow();   break;
    case MODE_BLINK:  renderBlink();  break;
    case MODE_STATIC:
    default:          renderStatic(); break;
  }
  FastLED.show();
}

void parseCommand(const char* cmd) {
  const char* sep1 = strchr(cmd, '|');
  if (!sep1 || (sep1 - cmd) != 6) {
    Serial.printf("ERR bad fmt (want RRGGBB|N[|B[|M]]): %s\r\n", cmd);
    return;
  }

  char hex[7];
  memcpy(hex, cmd, 6);
  hex[6] = 0;
  for (int i = 0; i < 6; i++) {
    if (!isxdigit((unsigned char)hex[i])) {
      Serial.printf("ERR bad hex: %s\r\n", hex);
      return;
    }
  }

  long rgb = strtol(hex, nullptr, 16);
  targetR = (rgb >> 16) & 0xFF;
  targetG = (rgb >> 8)  & 0xFF;
  targetB =  rgb        & 0xFF;

  int count = atoi(sep1 + 1);
  if (count < 0)        count = 0;
  if (count > NUM_LEDS) count = NUM_LEDS;
  targetCount = (uint8_t)count;

  const char* sep2 = strchr(sep1 + 1, '|');
  if (sep2) {
    int b = atoi(sep2 + 1);
    if (b < 0)   b = 0;
    if (b > 255) b = 255;
    masterBrightness = (uint8_t)b;

    const char* sep3 = strchr(sep2 + 1, '|');
    if (sep3) {
      int m = atoi(sep3 + 1);
      if (m < 0)          m = 0;
      if (m > MODE_MAX)   m = MODE_MAX;
      targetMode = (uint8_t)m;
    }
  }

  Serial.printf("OK rgb=%02X%02X%02X n=%u b=%u m=%u\r\n",
                targetR, targetG, targetB, targetCount, masterBrightness, targetMode);
}

void processBuffer() {
  cmdBuf[cmdLen] = 0;
  parseCommand(cmdBuf);
  cmdLen = 0;
}

void feedChar(char c) {
  if (c == '\r' || c == '\n') {
    if (cmdLen > 0) processBuffer();
    return;
  }
  if (cmdLen < CMD_BUF_SIZE - 1) {
    cmdBuf[cmdLen++] = c;
  } else {
    cmdLen = 0;
  }
}

void setup() {
  Serial.begin(115200);

  FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(masterBrightness);
  FastLED.clear();
  FastLED.show();
  for (int i = 0; i < NUM_LEDS; i++) ledBrightness[i] = 0;

#if defined(USE_BLUETOOTH)
  if (SerialBT.begin("ESP32_WS2812")) {
    Serial.println("BT 'ESP32_WS2812' ready. Send: RRGGBB|N[|B[|M]]");
  } else {
    Serial.println("BT init failed. Use Serial: RRGGBB|N[|B[|M]]");
  }
#else
  Serial.println("BT disabled. Send via Serial: RRGGBB|N[|B[|M]]");
#endif
  Serial.println("  M: 0=static 1=flow 2=blink");
}

void loop() {
#if defined(USE_BLUETOOTH)
  while (SerialBT.available()) feedChar((char)SerialBT.read());
#endif
  while (Serial.available())   feedChar((char)Serial.read());

  static uint32_t lastTick = 0;
  uint32_t now = millis();
  if (now - lastTick >= ANIM_INTERVAL_MS) {
    lastTick = now;
    applyLeds();
  }
}
