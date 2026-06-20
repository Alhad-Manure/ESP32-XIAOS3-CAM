// Put this in the same sketch folder as xiao_spy_cam.ino

bool initSD() {
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, SPI, 40000000)) {
    Serial.println("ERROR: SD card not detected or not FAT32");
    return false;
  }
  uint8_t cardType = SD.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("ERROR: No SD card inserted");
    return false;
  }
  const char* types[] = {"UNKNOWN","MMC","SDSC","SDHC"};
  uint8_t idx = (cardType <= 3) ? cardType : 0;
  Serial.printf("SD Card Type: %s\n", types[idx]);
  Serial.printf("SD Card Size: %llu MB\n", SD.cardSize() / (1024 * 1024));
  return true;
}