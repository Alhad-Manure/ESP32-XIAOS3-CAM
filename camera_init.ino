// Camera pin map for XIAO ESP32-S3 Sense (OV2640)

bool initCamera() {
  camera_config_t config;

  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;

  config.pin_pwdn     = -1;
  config.pin_reset    = -1;
  config.pin_xclk     = 10;
  config.pin_sccb_sda = 40;
  config.pin_sccb_scl = 39;

  config.pin_d7       = 48;
  config.pin_d6       = 11;
  config.pin_d5       = 12;
  config.pin_d4       = 14;
  config.pin_d3       = 16;
  config.pin_d2       = 18;
  config.pin_d1       = 17;
  config.pin_d0       = 15;

  config.pin_vsync    = 38;
  config.pin_href     = 47;
  config.pin_pclk     = 13;

  config.xclk_freq_hz = 20000000;        // 20 MHz
  config.pixel_format = PIXFORMAT_JPEG;   // JPEG for AVI
  config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;              // 0=best, 63=worst
  config.fb_count     = 2;              // double-buffered

  // Use SVGA (800×600) for a good quality/speed balance
  config.frame_size   = FRAMESIZE_SVGA;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }

  // Fine-tune image settings
  sensor_t *s = esp_camera_sensor_get();
  s->set_brightness(s, 0);
  s->set_contrast(s, 0);
  s->set_saturation(s, 0);
  s->set_whitebal(s, 1);      // auto white balance
  s->set_exposure_ctrl(s, 1);  // auto exposure
  s->set_gain_ctrl(s, 1);      // auto gain
  s->set_vflip(s, 0);          // flip vertically if needed
  s->set_hmirror(s, 0);        // mirror horizontally if needed

  Serial.println("Camera OK — SVGA JPEG");
  return true;
}

/* Supported frame sizes (pick in config.frame_size):
   FRAMESIZE_QVGA  = 320×240   (fast, small files)
   FRAMESIZE_VGA   = 640×480   (balanced)
   FRAMESIZE_SVGA  = 800×600   (recommended)
   FRAMESIZE_XGA   = 1024×768  (higher quality)
   FRAMESIZE_SXGA  = 1280×1024 (may drop frames at 15fps)
*/