// ============================================================
//  XIAO ESP32-S3 Sense — Reliable Dual-Core AVI Recorder
//  Core 0: camera capture → frame queue
//  Core 1: dequeue → SD write + audio interleave
// ============================================================
#include "esp_camera.h"
#include "SD.h"
#include "SPI.h"
#include "driver/i2s.h"
#include "avi_writer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// ── Pins ──────────────────────────────────────────────────
#define BOOT_BTN     0
#define LED_PIN      21
#define SD_CS        21
#define SD_MOSI       9
#define SD_MISO       8
#define SD_SCK        7

// ── Audio ─────────────────────────────────────────────────
#define SAMPLE_RATE      16000
#define PDM_CLK_PIN      42
#define PDM_DATA_PIN     41
#define AUDIO_BUF_SIZE   512     // samples per chunk

// ── Video ─────────────────────────────────────────────────
#define TARGET_FPS       15
#define FRAME_INTERVAL   (1000 / TARGET_FPS)

// ── Queue ─────────────────────────────────────────────────
// Each slot holds a pointer + length (frame lives in PSRAM)
typedef struct {
  uint8_t *buf;
  size_t   len;
} FrameSlot;

#define QUEUE_DEPTH   12          // frames buffered in PSRAM
QueueHandle_t  frameQueue;
SemaphoreHandle_t recordSem;     // signals writer to stop

// ── State ─────────────────────────────────────────────────
volatile bool isRecording = false;
volatile bool btnWasPressed = false;

AviWriter  aviWriter;
File       videoFile;
uint32_t   frameCount = 0;
int16_t    audioBuf[AUDIO_BUF_SIZE];

// ─────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  //while (!Serial) delay(10);
  Serial.println("\n=== XIAO ESP32-S3 Spy Cam (dual-core) ===");
  Serial.printf("PSRAM: %s (%u bytes free)\n",
    psramFound() ? "YES" : "NO", ESP.getFreePsram());

  pinMode(BOOT_BTN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);

  if (!initSD())     { Serial.println("SD failed!"); while(true); }
  if (!initCamera()) { Serial.println("Cam failed!"); while(true); }
  initMic();

  frameQueue = xQueueCreate(QUEUE_DEPTH, sizeof(FrameSlot));
  recordSem  = xSemaphoreCreateBinary();

  // Writer task on Core 1 (SD write + audio)
  xTaskCreatePinnedToCore(writerTask, "writer", 8192, NULL, 3, NULL, 1);
  // Capture task on Core 0 (camera)
  xTaskCreatePinnedToCore(captureTask, "capture", 4096, NULL, 2, NULL, 0);

  Serial.println("Ready. Press BOOT to start/stop recording.");
}

void loop() {
  // Just handle button — everything else is in tasks
  bool pressed = (digitalRead(BOOT_BTN) == LOW);
  if (pressed && !btnWasPressed) {
    delay(50);
    if (digitalRead(BOOT_BTN) == LOW) {
      if (!isRecording) startRecording();
      else              stopRecording();
    }
  }
  btnWasPressed = pressed;
  delay(10);
}

// ─────────────────────────────────────────────────────────
// Core 0: Capture task — grabs frames, copies to PSRAM buf,
//         pushes pointer into queue. Drops frame if queue full.
// ─────────────────────────────────────────────────────────
void captureTask(void *pvParams) {
  TickType_t lastWake = xTaskGetTickCount();

  while (true) {
    if (isRecording) {
      camera_fb_t *fb = esp_camera_fb_get();
      if (fb) {
        // Allocate in PSRAM and copy so we can return fb immediately
        uint8_t *copy = (uint8_t *)ps_malloc(fb->len);
        if (copy) {
          memcpy(copy, fb->buf, fb->len);
          FrameSlot slot = { copy, fb->len };
          if (xQueueSend(frameQueue, &slot, 0) != pdTRUE) {
            // Queue full — drop this frame, free memory
            free(copy);
            Serial.println("Q full — frame dropped");
          }
        }
        esp_camera_fb_return(fb);
      }
      // Precise timing: sleep until next frame slot
      vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(FRAME_INTERVAL));
    } else {
      lastWake = xTaskGetTickCount();
      vTaskDelay(pdMS_TO_TICKS(50));
    }
  }
}

// ─────────────────────────────────────────────────────────
// Core 1: Writer task — dequeues frames, writes to AVI,
//         also drains audio between frames.
// ─────────────────────────────────────────────────────────
void writerTask(void *pvParams) {
  while (true) {
    FrameSlot slot;
    if (isRecording && xQueueReceive(frameQueue, &slot, pdMS_TO_TICKS(100)) == pdTRUE) {
      // Write audio accumulated since last frame first
      writeAudioToFile();
      // Write video frame
      aviWriter.writeVideoFrame(slot.buf, slot.len);
      free(slot.buf);
      frameCount++;
    } else {
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }
}

// ─────────────────────────────────────────────────────────
void writeAudioToFile() {
  size_t bytesRead = 0;
  // Drain all available audio in small chunks
  do {
    i2s_read(I2S_NUM_0, audioBuf, sizeof(audioBuf), &bytesRead, 0);
    if (bytesRead > 0) aviWriter.writeAudioChunk((uint8_t*)audioBuf, bytesRead);
  } while (bytesRead == sizeof(audioBuf));
}

// ─────────────────────────────────────────────────────────
void startRecording() {
  // Drain stale frames from queue
  FrameSlot stale;
  while (xQueueReceive(frameQueue, &stale, 0) == pdTRUE) free(stale.buf);

  String filename = "/VID_" + String(millis() / 1000) + ".avi";
  videoFile = SD.open(filename, FILE_WRITE);
  if (!videoFile) { Serial.println("File open failed!"); return; }

  if (psramFound()) aviWriter.setResolution(800, 600);
  else              aviWriter.setResolution(320, 240);

  aviWriter.begin(&videoFile, TARGET_FPS, SAMPLE_RATE);
  frameCount  = 0;
  isRecording = true;
  digitalWrite(LED_PIN, LOW);
  Serial.println("REC → " + filename);
}

void stopRecording() {
  isRecording = false;

  // Wait for writer to flush remaining queued frames
  delay(500);
  FrameSlot remaining;
  while (xQueueReceive(frameQueue, &remaining, 0) == pdTRUE) {
    writeAudioToFile();
    aviWriter.writeVideoFrame(remaining.buf, remaining.len);
    free(remaining.buf);
    frameCount++;
  }

  aviWriter.finish(frameCount);
  videoFile.close();
  digitalWrite(LED_PIN, HIGH);
  Serial.printf("STOP — %u frames written\n", frameCount);
}