#pragma once
#include "Arduino.h"
#include "FS.h"

class AviWriter {
public:
  void begin(File *f, uint8_t fps, uint32_t sampleRate);
  void writeVideoFrame(const uint8_t *data, size_t len);
  void writeAudioChunk(const uint8_t *data, size_t len);
  void finish(uint32_t totalFrames);
  void setResolution(uint32_t w, uint32_t h) { _width = w; _height = h; }

private:
  File        *_f;
  uint8_t      _fps;
  uint32_t     _sampleRate;
  uint32_t     _moviStart;
  uint32_t     _frameCount;
  uint32_t     _audioSize;
  uint32_t     _width = 800;   // SVGA
  uint32_t     _height = 600;

  void writeRiff(const char *tag, uint32_t size);
  void write32LE(uint32_t v);
  void write16LE(uint16_t v);
  void writeStr(const char *s);
  void patchDword(uint32_t pos, uint32_t v);
  void writeAviHeaders();
};