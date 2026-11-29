#include "Display.h"
#include "UiTiming.h"
#include "config.h"
#include <Arduino.h>
#include <lvgl.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace {
// ---- Panel + touch driver ------------------------------------------------------
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796  _panel;
  lgfx::Bus_SPI       _bus;
  lgfx::Touch_FT5x06  _touch;   // FT6336U speaks the FT5x06 protocol

 public:
  LGFX() {
    {
      auto cfg        = _bus.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = TFT_SPI_HZ;
      cfg.freq_read   = 16000000;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = PIN_TFT_SCLK;
      cfg.pin_mosi    = PIN_TFT_MOSI;
      cfg.pin_miso    = PIN_TFT_MISO;
      cfg.pin_dc      = PIN_TFT_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg         = _panel.config();
      cfg.pin_cs       = PIN_TFT_CS;
      cfg.pin_rst      = PIN_TFT_RST;
      cfg.pin_busy     = -1;
      cfg.panel_width  = 320;
      cfg.panel_height = 480;
      cfg.readable     = true;
      cfg.invert       = false;   // colors inverted? flip this
      cfg.rgb_order    = false;   // red and blue swapped? flip this
      _panel.config(cfg);
    }
    {
      auto cfg     = _touch.config();
      cfg.i2c_port = 0;
      cfg.pin_sda  = PIN_TOUCH_SDA;
      cfg.pin_scl  = PIN_TOUCH_SCL;
      cfg.pin_int  = PIN_TOUCH_INT;
      cfg.i2c_addr = TOUCH_I2C_ADDR;
      cfg.freq     = 400000;
      cfg.x_min = 0;  cfg.x_max = 319;
      cfg.y_min = 0;  cfg.y_max = 479;
      cfg.offset_rotation = 0;    // taps land in the wrong spot? try 1, 2 or 3
      _touch.config(cfg);
      _panel.setTouch(&_touch);
    }
    setPanel(&_panel);
  }
};

LGFX tft;

constexpr int32_t  SCREEN_W  = 480;
constexpr int32_t  SCREEN_H  = 320;
constexpr uint32_t BUF_LINES = 40;
constexpr size_t   BUF_BYTES = SCREEN_W * BUF_LINES * sizeof(uint16_t);   // 38,400 bytes each

bool g_singleBuffer = false;   // only if the second DMA buffer couldn't be allocated

#if UI_TIMING_DIAG
uint32_t g_flushUs = 0, g_flushMaxUs = 0, g_flushes = 0;   // UI task only
#endif

// ---- LVGL <-> hardware glue ----------------------------------------------------
// LVGL renders a strip into one buffer; DMA ships it over SPI while LVGL draws the next.
//
// Calling flush_ready right away is safe with two buffers (checked against the pinned
// LovyanGFX 1.2.31 / LVGL 9.2.2): LVGL's next render goes into the OTHER buffer, and the
// next pushImageDMA (and its setWindow) spins on the SPI busy bit before touching the bus,
// so a buffer is never redrawn while DMA still reads it. tft.startWrite() in begin() keeps
// the transaction open, so the endWrite() inside pushImage doesn't wait either.
// Not fully asynchronous, though: LovyanGFX splits a DMA write at the SPI length register's
// limit, sends the remainder first and spins until it's out, then leaves the last chunk
// to DMA. If the limit is 32 KB, a full strip waits for ~5.6 KB (~1.1 ms at 40 MHz).
// Confirm the target register limit and use UI_TIMING_DIAG to measure the actual wait.
void flushCb(lv_display_t* disp, const lv_area_t* area, uint8_t* px) {
#if UI_TIMING_DIAG
  const uint32_t t0 = micros();
#endif
  const uint32_t w = lv_area_get_width(area);
  const uint32_t h = lv_area_get_height(area);
  lv_draw_sw_rgb565_swap(px, w * h);                 // SPI panels want big-endian pixels
  tft.pushImageDMA(area->x1, area->y1, w, h, reinterpret_cast<lgfx::swap565_t*>(px));
  if (g_singleBuffer) tft.waitDMA();                 // one buffer: LVGL draws into it next
#if UI_TIMING_DIAG
  const uint32_t us = micros() - t0;
  g_flushUs += us;
  if (us > g_flushMaxUs) g_flushMaxUs = us;
  ++g_flushes;
#endif
  lv_display_flush_ready(disp);
}

void touchCb(lv_indev_t*, lv_indev_data_t* data) {
  int32_t x, y;
  if (tft.getTouch(&x, &y)) {
    data->point.x = x;
    data->point.y = y;
    data->state   = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

uint32_t tickCb() { return millis(); }
}  // namespace

bool Display::begin() {
  if (!psramFound()) {
    Serial.println("[display] PSRAM not found. Check memory_type = qio_opi in platformio.ini");
    return false;
  }
  if (PIN_TFT_BL >= 0) {
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, HIGH);
  }
  tft.init();
  tft.setRotation(1);                                // landscape, 480x320
  tft.fillScreen(TFT_BLACK);
  tft.startWrite();                                  // keep the SPI bus for DMA

  lv_init();
  lv_tick_set_cb(tickCb);

  // Draw buffers in internal DMA-capable RAM. Without even one, LVGL can't draw: report it
  // instead of letting LVGL assert on a null buffer. Without the second, keep going on one
  // buffer (slower: each flush waits for its DMA) rather than refuse to start.
  void* buf1 = heap_caps_malloc(BUF_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  void* buf2 = heap_caps_malloc(BUF_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!buf1) {
    Serial.printf("[display] no internal DMA RAM for a %u-byte draw buffer\n", (unsigned)BUF_BYTES);
    heap_caps_free(buf2);
    return false;
  }
  if (!buf2) {
    g_singleBuffer = true;
    Serial.println("[display] only one draw buffer fits in DMA RAM; drawing will be slower");
  }
  lv_display_t* disp = lv_display_create(SCREEN_W, SCREEN_H);
  if (!disp) {
    Serial.println("[display] LVGL couldn't create the display");
    heap_caps_free(buf1);
    heap_caps_free(buf2);
    return false;
  }
  lv_display_set_buffers(disp, buf1, buf2, BUF_BYTES, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flushCb);

  lv_indev_t* touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, touchCb);

  Serial.println("[display] ready");
  return true;
}

void Display::tick() { lv_timer_handler(); }

void Display::takeFlushStats(uint32_t& totalUs, uint32_t& maxUs, uint32_t& count) {
#if UI_TIMING_DIAG
  totalUs = g_flushUs;
  maxUs   = g_flushMaxUs;
  count   = g_flushes;
  g_flushUs = g_flushMaxUs = g_flushes = 0;
#else
  totalUs = maxUs = count = 0;
#endif
}
