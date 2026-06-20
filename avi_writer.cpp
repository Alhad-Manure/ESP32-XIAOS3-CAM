#include "avi_writer.h"

void AviWriter::writeStr(const char *s) {
  _f->write((const uint8_t*)s, 4);
}
void AviWriter::write32LE(uint32_t v) {
  uint8_t b[4] = {(uint8_t)v,(uint8_t)(v>>8),
                   (uint8_t)(v>>16),(uint8_t)(v>>24)};
  _f->write(b, 4);
}
void AviWriter::write16LE(uint16_t v) {
  uint8_t b[2] = {(uint8_t)v,(uint8_t)(v>>8)};
  _f->write(b, 2);
}
void AviWriter::patchDword(uint32_t pos, uint32_t v) {
  uint32_t cur = _f->position();
  _f->seek(pos);
  write32LE(v);
  _f->seek(cur);
}

void AviWriter::begin(File *f, uint8_t fps, uint32_t sampleRate) {
  _f          = f;
  _fps        = fps;
  _sampleRate = sampleRate;
  _frameCount = 0;
  _audioSize  = 0;
  writeAviHeaders();
  _moviStart = _f->position();
  writeStr("movi");
}

void AviWriter::writeAviHeaders() {
  // RIFF AVI header — sizes patched at finish()
  writeStr("RIFF"); write32LE(0);         // ← patched
  writeStr("AVI ");

  // LIST hdrl
  writeStr("LIST"); write32LE(0);         // ← patched
  writeStr("hdrl");

  // avih — AVI main header
  writeStr("avih"); write32LE(56);
  write32LE(1000000 / _fps); // µs per frame
  write32LE(0);                // max bytes/sec
  write32LE(0);                // padding
  write32LE(0x110);           // flags: has index + interleaved
  write32LE(0);                // total frames ← patched
  write32LE(0);                // initial frames
  write32LE(2);                // streams: video + audio
  write32LE(0);                // suggested buffer size
  write32LE(_width);
  write32LE(_height);
  for(int i=0; i<4; i++) write32LE(0); // reserved

  // ── Video stream ─────────────────────────────────────
  writeStr("LIST"); write32LE(116);
  writeStr("strl");
  writeStr("strh"); write32LE(56);
  writeStr("vids");            // video stream
  writeStr("MJPG");            // codec
  write32LE(0);               // flags
  write16LE(0); write16LE(0); // priority, language
  write32LE(0);               // initial frames
  write32LE(1);               // scale
  write32LE(_fps);            // rate
  write32LE(0);               // start
  write32LE(0);               // length ← patched
  write32LE(0);               // suggested buffer
  write32LE(0);               // quality
  write32LE(0);               // sample size
  write16LE(0); write16LE(0); write16LE(_width); write16LE(_height);

  writeStr("strf"); write32LE(40);       // BITMAPINFOHEADER
  write32LE(40);              // header size
  write32LE(_width);
  write32LE(_height);
  write16LE(1);               // planes
  write16LE(24);              // bit count
  writeStr("MJPG");
  write32LE(_width * _height * 3);
  write32LE(0); write32LE(0);
  write32LE(0); write32LE(0);

  // ── Audio stream ─────────────────────────────────────
  writeStr("LIST"); write32LE(100);
  writeStr("strl");
  writeStr("strh"); write32LE(56);
  writeStr("auds");            // audio stream
  write32LE(1);               // PCM
  write32LE(0);               // flags
  write16LE(0); write16LE(0); // priority
  write32LE(0);               // initial frames
  write32LE(1);               // scale
  write32LE(_sampleRate);
  write32LE(0);               // start
  write32LE(0);               // length
  write32LE(_sampleRate * 2); // suggested buffer
  write32LE(0); write32LE(0);
  write16LE(0); write16LE(0); write16LE(0); write16LE(0);

  writeStr("strf"); write32LE(18);       // WAVEFORMATEX
  write16LE(1);               // PCM
  write16LE(1);               // mono
  write32LE(_sampleRate);
  write32LE(_sampleRate * 2); // bytes/sec
  write16LE(2);               // block align
  write16LE(16);              // bits per sample
  write16LE(0);               // extension size

  // movi LIST header (size patched at finish)
  writeStr("LIST"); write32LE(0);
}

void AviWriter::writeVideoFrame(const uint8_t *data, size_t len) {
  uint32_t padded = (len + 1) & ~1; // RIFF word-align
  writeStr("00dc");
  write32LE(padded);
  _f->write(data, len);
  if (padded > len) _f->write((uint8_t)0);
  _frameCount++;
}

void AviWriter::writeAudioChunk(const uint8_t *data, size_t len) {
  uint32_t padded = (len + 1) & ~1;
  writeStr("01wb");
  write32LE(padded);
  _f->write(data, len);
  if (padded > len) _f->write((uint8_t)0);
  _audioSize += padded + 8;
}

void AviWriter::finish(uint32_t totalFrames) {
  uint32_t moviEnd = _f->position();

  // Patch RIFF size
  patchDword(4, moviEnd - 8);
  // Patch hdrl LIST size (offset 16)
  patchDword(16, _moviStart - 24);
  // Patch avih total frames (offset 48)
  patchDword(48, totalFrames);
  // Patch video strh length (offset 140)
  patchDword(140, totalFrames);
  // Patch movi LIST size
  patchDword(_moviStart - 4, moviEnd - _moviStart);

  Serial.printf("AVI saved: %u frames, %u bytes audio\n",
               totalFrames, _audioSize);
}