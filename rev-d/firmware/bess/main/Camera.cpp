// Camera: the OV5647 on the board's CAMERA (MIPI-CSI) connector, through esp_video (V4L2-style
// API). The ISP turns the sensor's RAW8 into RGB565 and runs auto exposure / white balance.
// Two tasks while open: capture (preview + luminance for the decoder, ~25 fps) and decode
// (ZXing, as fast as it goes, lower priority). Both on core 0, away from the UI.
#include "Camera.h"
#include "CameraFeed.h"
#include "Config.h"
#include "Platform.h"
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_video_device.h"
#include "esp_video_init.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "linux/videodev2.h"
#include <atomic>
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {
constexpr char     TAG[] = "camera";
constexpr int      BUFFERS = 2;
constexpr uint32_t PREVIEW_EVERY_MS = 40;          // the sensor runs at 50 fps; the screen needs ~25

bool              g_present = false;
int               g_fd = -1;
uint8_t*          g_buf[BUFFERS] = {};
size_t            g_bufLen[BUFFERS] = {};
uint32_t          g_w = 0, g_h = 0, g_stride = 0;   // stride in pixels
std::atomic<bool> g_run{false};
SemaphoreHandle_t g_done = nullptr;                 // each task gives it once on the way out

void captureTask(void*) {
  uint32_t lastPreview = 0;
  while (g_run) {
    v4l2_buffer buf{};
    buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    if (ioctl(g_fd, VIDIOC_DQBUF, &buf) != 0) {
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    const uint32_t now = Platform::millis();
    if (now - lastPreview >= PREVIEW_EVERY_MS && buf.index < BUFFERS) {
      lastPreview = now;
      CameraFeed::onFrame(reinterpret_cast<const uint16_t*>(g_buf[buf.index]), int(g_w), int(g_h), int(g_stride));
    }
    ioctl(g_fd, VIDIOC_QBUF, &buf);
  }
  xSemaphoreGive(g_done);
  vTaskDelete(nullptr);
}

void decodeTask(void*) {
  while (g_run)
    if (!CameraFeed::decodeOnce()) vTaskDelay(pdMS_TO_TICKS(15));
  xSemaphoreGive(g_done);
  vTaskDelete(nullptr);
}

void releaseBuffers() {
  for (int i = 0; i < BUFFERS; ++i) {
    if (g_buf[i]) munmap(g_buf[i], g_bufLen[i]);
    g_buf[i] = nullptr;
  }
  if (g_fd >= 0) {
    v4l2_requestbuffers req{};
    req.count  = 0;
    req.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    ioctl(g_fd, VIDIOC_REQBUFS, &req);
    ::close(g_fd);
  }
  g_fd = -1;
}
}  // namespace

void Camera::begin() {
  if (!USE_CAMERA) {
    ESP_LOGI(TAG, "camera turned off in Config.h");
    return;
  }
  if (bsp_i2c_init() != ESP_OK) return;
  esp_video_init_csi_config_t csi[1] = {};
  csi[0].sccb_config.init_sccb  = false;           // the board's I2C bus is already up (touch, audio)
  csi[0].sccb_config.i2c_handle = bsp_i2c_get_handle();
  csi[0].sccb_config.freq       = 100000;
  csi[0].reset_pin              = GPIO_NUM_NC;
  csi[0].pwdn_pin               = GPIO_NUM_NC;
  esp_video_init_config_t cfg{};
  cfg.csi = csi;
  if (esp_video_init(&cfg) != ESP_OK) {
    ESP_LOGI(TAG, "no camera found: camera scanning off");
    return;
  }
  const int fd = ::open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDONLY);
  if (fd < 0) {
    ESP_LOGI(TAG, "no camera found: camera scanning off");
    return;
  }
  v4l2_format fmt{};
  fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(fd, VIDIOC_G_FMT, &fmt) == 0)
    ESP_LOGI(TAG, "OV5647 ready: %lux%lu", (unsigned long)fmt.fmt.pix.width, (unsigned long)fmt.fmt.pix.height);
  ::close(fd);
  g_present = true;
  g_done = xSemaphoreCreateCounting(2, 0);
}

bool        Camera::present() { return g_present; }
const char* Camera::sensor() { return g_present ? "OV5647" : "none"; }
bool        Camera::isOpen() { return g_run.load(); }

bool Camera::open(int previewW, int previewH, int rotationCW) {
  if (!g_present) return false;
  if (g_run) {
    CameraFeed::setRotation(rotationCW);
    return true;
  }
  g_fd = ::open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDONLY);
  if (g_fd < 0) return false;

  v4l2_format fmt{};
  fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(g_fd, VIDIOC_G_FMT, &fmt) != 0) {
    releaseBuffers();
    return false;
  }
  if (fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_RGB565) {   // the ISP converts from the sensor's RAW8
    const uint32_t w = fmt.fmt.pix.width, h = fmt.fmt.pix.height;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = w;
    fmt.fmt.pix.height = h;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_RGB565;
    if (ioctl(g_fd, VIDIOC_S_FMT, &fmt) != 0) {
      ESP_LOGW(TAG, "RGB565 not available");
      releaseBuffers();
      return false;
    }
  }
  g_w = fmt.fmt.pix.width;
  g_h = fmt.fmt.pix.height;
  g_stride = fmt.fmt.pix.bytesperline ? fmt.fmt.pix.bytesperline / 2 : g_w;

  v4l2_requestbuffers req{};
  req.count  = BUFFERS;
  req.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  req.memory = V4L2_MEMORY_MMAP;
  if (ioctl(g_fd, VIDIOC_REQBUFS, &req) != 0) {
    releaseBuffers();
    return false;
  }
  for (int i = 0; i < BUFFERS; ++i) {
    v4l2_buffer buf{};
    buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index  = i;
    if (ioctl(g_fd, VIDIOC_QUERYBUF, &buf) != 0) {
      releaseBuffers();
      return false;
    }
    g_bufLen[i] = buf.length;
    g_buf[i] = static_cast<uint8_t*>(mmap(nullptr, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, g_fd, buf.m.offset));
    if (!g_buf[i] || ioctl(g_fd, VIDIOC_QBUF, &buf) != 0) {
      releaseBuffers();
      return false;
    }
  }
  if (!CameraFeed::start(previewW, previewH, rotationCW)) {
    ESP_LOGW(TAG, "no memory for the preview");
    CameraFeed::stop();
    releaseBuffers();
    return false;
  }
  int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(g_fd, VIDIOC_STREAMON, &type) != 0) {
    CameraFeed::stop();
    releaseBuffers();
    return false;
  }
  g_run = true;
  xTaskCreatePinnedToCore(captureTask, "cam", 4096, nullptr, 3, nullptr, 0);
  xTaskCreatePinnedToCore(decodeTask, "decode", 16384, nullptr, 1, nullptr, 0);
  ESP_LOGI(TAG, "streaming %lux%lu", (unsigned long)g_w, (unsigned long)g_h);
  return true;
}

void Camera::close() {
  if (!g_run) return;
  g_run = false;
  for (int i = 0; i < 2; ++i) xSemaphoreTake(g_done, pdMS_TO_TICKS(1000));   // capture and decode tasks
  int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  ioctl(g_fd, VIDIOC_STREAMOFF, &type);
  CameraFeed::stop();
  releaseBuffers();
  ESP_LOGI(TAG, "stopped");
}
