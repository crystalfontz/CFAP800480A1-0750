//=============================================================================
// "Arduino" example program for Crystalfontz ePaper.
//
// This project is for the CFAP800480A1-0750 which uses the UC8179 controller:
//   https://www.crystalfontz.com/product/cfap800480a10750
//   https://www.crystalfontz.com/controllers/UltraChip/UC8179/
//
// It was written against a Seeduino v4.2 @3.3v. An Arduino UNO modified to
// operate at 3.3v should also work.
//-----------------------------------------------------------------------------
// This is free and unencumbered software released into the public domain.
//
// Anyone is free to copy, modify, publish, use, compile, sell, or
// distribute this software, either in source code form or as a compiled
// binary, for any purpose, commercial or non-commercial, and by any
// means.
//
// In jurisdictions that recognize copyright laws, the author or authors
// of this software dedicate any and all copyright interest in the
// software to the public domain. We make this dedication for the benefit
// of the public at large and to the detriment of our heirs and
// successors. We intend this dedication to be an overt act of
// relinquishment in perpetuity of all present and future rights to this
// software under copyright law.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
// IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
// OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
// ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
// OTHER DEALINGS IN THE SOFTWARE.
//
// For more information, please refer to <http://unlicense.org/>
//=============================================================================
// Connecting the Arduino to the display
//
// ARDUINO |CFA10098 |Wire Color |Function
// --------+---------+-----------+--------------------
// D3      |17       |Green      |Busy Line
// D4      |18       |Brown      |Reset Line
// D5      |15       |Purple     |Data/Command Line
// D10     |16       |Blue       |Chip Select Line
// D11     |14       |White      |MOSI
// D13     |13       |Orange     |Clock
// 3.3V    |5        |Red        |Power
// GND     |3        |Black      |Ground
//
//=============================================================================
// Creating image data arrays
//
// Bmp_to_epaper is code that will aid in creating bitmaps necessary from .bmp files.
// The code can be downloaded from the Crystalfontz website: https://www.Crystalfontz.com
// or it can be downloaded from github: https://github.com/crystalfontz/bmp_to_epaper
//=============================================================================
// Flash storage note:
// This display requires 48000 bytes per image (800x480/8). This exceeds the
// flash available on Arduino UNO / Seeeduino (32KB total). Use RLE compression
// via bmp_to_epaper, or store images on the SD card and stream them at runtime.
//=============================================================================

#include <SPI.h>
#include <SD.h>

#include "Images_for_CFAP800480A10750.h"

//=============================================================================
// Pin definitions and macros
//=============================================================================
#define EPD_READY 3
#define EPD_RESET 4
#define EPD_DC 5
#define EPD_CS 10
#define SD_CS 8

#define EPD_WIDTH 800
#define EPD_HEIGHT 480
// Use literal to avoid 16-bit integer overflow on AVR (800*480 > INT16_MAX)
#define EPD_NUM_PIX 48000u

#define ePaper_RST_0 (digitalWrite(EPD_RESET, LOW))
#define ePaper_RST_1 (digitalWrite(EPD_RESET, HIGH))
#define ePaper_CS_0 (digitalWrite(EPD_CS, LOW))
#define ePaper_CS_1 (digitalWrite(EPD_CS, HIGH))
#define ePaper_DC_0 (digitalWrite(EPD_DC, LOW))
#define ePaper_DC_1 (digitalWrite(EPD_DC, HIGH))

// UC8179: BUSY is HIGH when ready, LOW when busy (opposite of SSD1683)
#define EPDReadBusy waitForReady()

//=============================================================================
// Low-level SPI communication functions
//=============================================================================

void writeCMD(uint8_t command)
{
  ePaper_DC_0;
  ePaper_CS_0;
  SPI.transfer(command);
  ePaper_CS_1;
}

void writeData(uint8_t data)
{
  ePaper_DC_1;
  ePaper_CS_0;
  SPI.transfer(data);
  ePaper_CS_1;
}

// UC8179 requires issuing 0x71 (Get Status) to latch the BUSY pin output,
// then polls until BUSY goes HIGH (ready). A 200ms settling delay follows.
void waitForReady(void)
{
  delay(10);
  uint8_t busy;
  do
  {
    writeCMD(0x71);
    busy = digitalRead(EPD_READY);
  } while (busy == 0);
  delay(200);
}

//=============================================================================
// Display update functions
//=============================================================================

// Full screen refresh
void updateFull(void)
{
  writeCMD(0x12); // Display refresh
  delay(100);     // At least 200us required before polling busy
  EPDReadBusy;
}

void updatePartial(void)
{
  writeCMD(0x12); // Display refresh
  delay(100);
  EPDReadBusy;
  writeCMD(0x92); // Partial Out - exit partial mode
}

//=============================================================================
// Display initialization
//=============================================================================

void initEPD(void)
{
  // Hardware reset
  ePaper_RST_0;
  delay(100);
  ePaper_RST_1;
  delay(100);

  // Power setting: VGH=20V, VGL=-20V, VDH=15V, VDL=-15V
  writeCMD(0x01);
  writeData(0x07);
  writeData(0x07);
  writeData(0x3F);
  writeData(0x3F);

  writeCMD(0x06); // Booster Soft Start
  writeData(0x17);
  writeData(0x17);
  writeData(0x28);
  writeData(0x17);

  writeCMD(0x04); // Power on
  delay(100);
  EPDReadBusy;

  writeCMD(0x00); // Panel setting: KW mode, use internal (OTP) LUTs
  writeData(0x1F);

  // Resolution setting: 800 x 480
  writeCMD(0x61);
  writeData(0x03); // Source: 800 = 0x0320, high byte
  writeData(0x20); // Source: 800 = 0x0320, low byte
  writeData(0x01); // Gate:   480 = 0x01E0, high byte
  writeData(0xE0); // Gate:   480 = 0x01E0, low byte

  writeCMD(0x15); // Dual SPI mode off
  writeData(0x00);

  writeCMD(0x50); // VCOM and data interval setting
  writeData(0x10);
  writeData(0x07);

  writeCMD(0x60); // TCON setting
  writeData(0x22);
}

void initFast(void)
{
  ePaper_RST_0;
  delay(10);
  ePaper_RST_1;
  delay(10);

  writeCMD(0x00); // Panel setting: KW mode, OTP LUTs
  writeData(0x1F);

  writeCMD(0x50); // VCOM and data interval setting
  writeData(0x10);
  writeData(0x07);

  writeCMD(0x04); // Power on
  delay(100);
  EPDReadBusy;

  // Booster soft start tuned for fast mode
  writeCMD(0x06);
  writeData(0x27);
  writeData(0x27);
  writeData(0x18);
  writeData(0x17);

  writeCMD(0xE0); // Cascade setting
  writeData(0x02);
  writeCMD(0xE5); // Force temperature: 0x5A selects ~1.5s fast LUT
  writeData(0x5A);
}

// 4-gray init: same abbreviated sequence as initFast but 0xE5=0x5F selects
// the 4-gray waveform LUT instead of the 1.5s fast LUT.
void initGray(void)
{
  ePaper_RST_0;
  delay(10);
  ePaper_RST_1;
  delay(10);

  writeCMD(0x00); // Panel setting: KW mode, OTP LUTs
  writeData(0x1F);

  writeCMD(0x50); // VCOM and data interval setting
  writeData(0x10);
  writeData(0x07);

  writeCMD(0x04); // Power on
  delay(100);
  EPDReadBusy;

  writeCMD(0x06); // Booster soft start
  writeData(0x27);
  writeData(0x27);
  writeData(0x18);
  writeData(0x17);

  writeCMD(0xE0); // Cascade setting
  writeData(0x02);
  writeCMD(0xE5); // Force temperature: 0x5F selects 4-gray LUT
  writeData(0x5F);
}

void initPartialMode(void)
{
  ePaper_RST_0;
  delay(10);
  ePaper_RST_1;
  delay(10);

  writeCMD(0x00); // Panel setting: KW mode, OTP LUTs
  writeData(0x1F);

  writeCMD(0x04); // Power on
  delay(100);
  EPDReadBusy;

  writeCMD(0xE0); // Cascade setting
  writeData(0x02);
  writeCMD(0xE5); // Force temperature for partial LUT
  writeData(0x6E);
}

//=============================================================================
// Display data transfer functions
//=============================================================================

// Full screen refresh from PROGMEM (RLE compressed image).
// Register 0x10 holds the previous frame; 0x13 holds the new frame.
// Image must be generated at full display resolution (800x480).
void showImage(const unsigned char *image)
{
  uint8_t count;
  uint8_t data;

  writeCMD(0x10); // Old frame: all white
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0x00);
  }

  writeCMD(0x13); // New frame (RLE decompressed from PROGMEM)
  for (uint16_t i = 0; i < MONO_ARRAY_SIZE; i += 2)
  {
    count = pgm_read_byte(&image[i]);
    data = pgm_read_byte(&image[i + 1]);
    for (uint8_t j = 0; j < count; j++)
    {
      writeData(data);
    }
  }

  updateFull();
}

// Fast refresh from PROGMEM (RLE compressed image). Call initFast() first.
// Image must be generated at full display resolution (800x480).
void showImageFast(const unsigned char *image)
{
  uint8_t count;
  uint8_t data;

  writeCMD(0x10);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0x00);
  }

  writeCMD(0x13);
  for (uint16_t i = 0; i < MONO_ARRAY_SIZE; i += 2)
  {
    count = pgm_read_byte(&image[i]);
    data = pgm_read_byte(&image[i + 1]);
    for (uint8_t j = 0; j < count; j++)
    {
      writeData(data);
    }
  }

  updateFull();
}

// 4-gray refresh from PROGMEM. Image must be 2bpp packed: 96000 bytes for
// 800x480. Each byte holds 4 pixels in the high bits (0xC0=white, 0x80=gray1,
// 0x40=gray2, 0x00=black). Call initGray() first.
//
// NOTE: 96000 bytes far exceeds AVR flash. Store the image on SD card and
// adapt this function to stream from SD rather than PROGMEM.
void showImageGray(const unsigned char *image)
{
  // The 2bpp source is converted to two 1bpp frames whose waveform
  // combination produces the four gray levels:
  //   old=0 new=0 → white   old=1 new=0 → gray2
  //   old=0 new=1 → gray1   old=1 new=1 → black
  // Each output byte is assembled from 2 source bytes (8 pixels total),
  // then bitwise-inverted before writing (1=black in KW mode).

  uint32_t src;

  writeCMD(0x10); // Old frame
  src = 0;
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    uint8_t out = 0;
    for (uint8_t j = 0; j < 2; j++)
    {
      uint8_t b = pgm_read_byte(&image[src++]);
      for (uint8_t k = 0; k < 4; k++)
      {
        uint8_t px = b & 0xC0;
        if (px == 0xC0 || px == 0x40)
          out |= 0x01; // white or gray2 → 1
        if (j != 1 || k != 3)
        {
          out <<= 1;
          b <<= 2;
        }
      }
    }
    writeData(~out);
  }

  writeCMD(0x13); // New frame
  src = 0;
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    uint8_t out = 0;
    for (uint8_t j = 0; j < 2; j++)
    {
      uint8_t b = pgm_read_byte(&image[src++]);
      for (uint8_t k = 0; k < 4; k++)
      {
        uint8_t px = b & 0xC0;
        if (px == 0xC0 || px == 0x80)
          out |= 0x01; // white or gray1 → 1
        if (j != 1 || k != 3)
        {
          out <<= 1;
          b <<= 2;
        }
      }
    }
    writeData(~out);
  }

  updateFull();
}

// Test pattern: four horizontal bands showing all four gray levels.
// No image data needed — useful to verify 4-gray init and waveform.
void clearScreenGray(void)
{
  // 12000 bytes per band (48000 total / 4 bands)
  const uint16_t BAND = EPD_NUM_PIX / 4;

  writeCMD(0x10); // Old frame: 0x00 / 0xFF / 0x00 / 0xFF
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0x00);
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0xFF);
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0x00);
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0xFF);

  writeCMD(0x13); // New frame: 0x00 / 0x00 / 0xFF / 0xFF
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0x00);
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0x00);
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0xFF);
  for (uint16_t i = 0; i < BAND; i++)
    writeData(0xFF);

  updateFull();
}

// x_start must be byte-aligned (multiple of 8). The UC8179 partial window
// addresses pixels as bits within bytes; an unaligned x_start shifts the
// image data within the window and corrupts the output.
void writePartialImage(uint16_t x_start, uint16_t y_start,
                       const unsigned char *image,
                       uint16_t width, uint16_t height)
{
  x_start &= ~0x07; // enforce byte alignment — clears bits 2:0

  uint16_t x_end = x_start + width - 1;
  uint16_t y_end = y_start + height - 1;

  writeCMD(0x50); // VCOM: switch to partial interval settings
  writeData(0xA9);
  writeData(0x07);

  writeCMD(0x91); // Partial In
  writeCMD(0x90); // Partial Window
  writeData(x_start >> 8);
  writeData(x_start & 0xFF);
  writeData(x_end >> 8);
  writeData((x_end & 0xFF) - 1);
  writeData(y_start >> 8);
  writeData(y_start & 0xFF);
  writeData(y_end >> 8);
  writeData((y_end & 0xFF) - 1);
  writeData(0x01); // Scan inside partial window only

  uint16_t bytes = (width / 8) * height;

  writeCMD(0x13); // New frame only - no old frame needed for partial
  for (uint16_t i = 0; i < bytes; i++)
  {
    writeData(pgm_read_byte(&image[i]));
  }
}

void showPartialImage(uint16_t x_start, uint16_t y_start,
                      const unsigned char *image,
                      uint16_t width, uint16_t height)
{
  initPartialMode();
  writePartialImage(x_start, y_start, image, width, height);
  updatePartial();
}

// Clear screen to white
void clearScreenBlack(void)
{
  writeCMD(0x10);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0xFF);
  }

  writeCMD(0x13);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0xFF);
  }

  updateFull();
}

// Clear screen to black
void clearScreen(void)
{
  writeCMD(0x10);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0x00);
  }

  writeCMD(0x13);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0x00);
  }

  updateFull();
}

// Clear screen to a repeating byte pattern
void clearScreenPattern(uint8_t pattern)
{
  writeCMD(0x10);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(0x00);
  }

  writeCMD(0x13);
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
  {
    writeData(pattern);
  }

  updateFull();
}

// Establish a white basemap before entering partial mode.
// Must be called after initEPD() and before initPartialMode().
// Sets 0x10 (old frame) to 0xFF and 0x13 (new frame) to 0x00, then does a
// full refresh so the display and both RAM registers are in a known white state.
// Skipping this causes ghosting and unstable partial updates.
void setBaseMapWhite(void)
{
  writeCMD(0x10); // Old frame: 0xFF
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
    writeData(0xFF); // This is the important part. This register must be set 
                     // to 0xFF for partial updates to work correctly.

  writeCMD(0x13); // New frame: 0x00 (white)
  for (uint16_t i = 0; i < EPD_NUM_PIX; i++)
    writeData(0x00);
}

// Deep sleep mode (power saving)
void enterDeepSleep(void)
{
  writeCMD(0x50); // VCOM and data interval
  writeData(0xF7);

  writeCMD(0x02); // Power off
  EPDReadBusy;

  writeCMD(0x07); // Deep sleep
  writeData(0xA5);
  delay(100);
}

//=============================================================================
// Arduino setup and main loop. If unfamiliar with Arduino, setup() runs once
// at startup, and loop() is your super loop that runs repeatedly.
//=============================================================================

void setup(void)
{
  Serial.begin(115200);
  Serial.println("CFAP800480A1-0750 Demo");

  pinMode(EPD_CS, OUTPUT);
  pinMode(EPD_RESET, OUTPUT);
  pinMode(EPD_DC, OUTPUT);
  pinMode(EPD_READY, INPUT);
  pinMode(SD_CS, OUTPUT);

  // SD card can be used to store large images that exceed AVR program flash.
  // Load images from SD before calling SPI.beginTransaction() below, then
  // re-call SPI.beginTransaction() to restore EPD SPI settings.
  digitalWrite(SD_CS, HIGH);
  if (!SD.begin(SD_CS))
  {
    Serial.println("SD card initialization failed");
  }
  else
  {
    Serial.println("SD card initialized");
  }

  SPI.begin();
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));

  Serial.println("Initialization complete");
}

//=============================================================================
// Demo selection
//=============================================================================
#define DEMO_FULL_REFRESH 1    // Full screen refresh demo
#define DEMO_FAST_REFRESH 1    // Fast refresh demo (~1.5s)
#define DEMO_GRAY 1            // 4-gray test pattern (4 bands: white/gray2/gray1/black)
#define DEMO_PARTIAL_LETTERS 1 // Partial refresh with CFAP letters
#define DEMO_CLEAR_WHITE 0     // Clear to white
#define DEMO_CLEAR_BLACK 0     // Clear to black

#define DELAY_TIME 1000

void loop()
{
  Serial.println("Starting demo...");

#if DEMO_FAST_REFRESH
  Serial.println("Fast refresh demo - clearing to white");
  initEPD();
  clearScreen();
  enterDeepSleep();
  delay(DELAY_TIME);

  Serial.println("Fast refresh demo - showing image");
  initFast();
  setBaseMapWhite();
  showImageFast(Mono_1BPP);
  delay(DELAY_TIME);
  enterDeepSleep();
#endif

#if DEMO_FULL_REFRESH
  Serial.println("Full screen refresh demo");
  initEPD();
  showImage(Mono_1BPP);
// Skip deep sleep when the partial demo follows: deep sleep clears frame RAM,
// forcing setBaseMapWhite() to wipe the screen before partial mode can begin.
  enterDeepSleep();
  delay(DELAY_TIME);
#endif

#if DEMO_PARTIAL_LETTERS
  Serial.println("Partial refresh demo");

// If the full refresh demo just ran, showImage() already left the frame RAM
// in the correct basemap state (old=0xFF, new=image). The hardware reset
// inside initPartialMode() preserves frame RAM, so we skip initEPD() and
// setBaseMapWhite() to avoid wiping the displayed image.
// If running standalone (no full refresh), set up a white basemap first.
  initEPD();  
  setBaseMapWhite();
  initPartialMode();

  // x positions must be multiples of 8.
  // 4 letters * 64px + 3 gaps * 16px = 304px total; (800-304)/2 = 248 start.
  uint16_t x_pos = 248; // C=248, F=328, A=408, P=488 — all multiples of 8
  uint16_t y_pos = 60;
  uint16_t x_spacing = 64; // 64px letter + 16px gap

  // Step 3: each letter uses writePartialImage + updatePartial directly.
  // 0x91/0x92 (Partial In/Out) toggle per update inside those functions;
  // initPartialMode() is NOT called again between updates.
  Serial.println("Showing C");
  writePartialImage(x_pos, y_pos, Mono_Letter_C, LETTER_WIDTH_PIXELS, LETTER_HEIGHT_PIXELS);
  updatePartial();

  Serial.println("Showing F");
  writePartialImage(x_pos + x_spacing, y_pos, Mono_Letter_F, LETTER_WIDTH_PIXELS, LETTER_HEIGHT_PIXELS);
  updatePartial();

  Serial.println("Showing A");
  writePartialImage(x_pos + x_spacing * 2, y_pos, Mono_Letter_A, LETTER_WIDTH_PIXELS, LETTER_HEIGHT_PIXELS);
  updatePartial();

  Serial.println("Showing P");
  writePartialImage(x_pos + x_spacing * 3, y_pos, Mono_Letter_P, LETTER_WIDTH_PIXELS, LETTER_HEIGHT_PIXELS);
  updatePartial();
  enterDeepSleep();
  delay(DELAY_TIME);
#endif

#if DEMO_GRAY
  Serial.println("4-gray test pattern");
  initEPD();
  clearScreen();
  delay(1000);
  initGray();
  clearScreenGray();
  delay(DELAY_TIME);
  enterDeepSleep();
#endif

#if DEMO_CLEAR_WHITE
  Serial.println("Clearing to white");
  initEPD();
  clearScreen();
  enterDeepSleep();
  delay(DELAY_TIME);
#endif

#if DEMO_CLEAR_BLACK
  Serial.println("Clearing to black");
  initEPD();
  clearScreenBlack();
  enterDeepSleep();
  delay(DELAY_TIME);
#endif

  // End on a clear screen to prevent ghosting during storage
  Serial.println("Demo complete - clearing screen");
  initEPD();
  clearScreen();
  enterDeepSleep();
  delay(DELAY_TIME);
  // Stop here - loop runs once
  while (1);
}
//=============================================================================
