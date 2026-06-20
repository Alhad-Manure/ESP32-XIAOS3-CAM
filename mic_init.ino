#include "driver/i2s.h"

void initMic() {
  i2s_config_t i2sCfg = {
    .mode             = (i2s_mode_t)(I2S_MODE_MASTER |
                                      I2S_MODE_RX     |
                                      I2S_MODE_PDM),
    .sample_rate      = SAMPLE_RATE,
    .bits_per_sample  = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format   = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count    = 4,
    .dma_buf_len      = 256,
    .use_apll         = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk       = 0
  };

  i2s_pin_config_t pinCfg = {
    .mck_io_num   = I2S_PIN_NO_CHANGE,
    .bck_io_num   = I2S_PIN_NO_CHANGE,
    .ws_io_num    = PDM_CLK_PIN,   // GPIO 42
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num  = PDM_DATA_PIN  // GPIO 41
  };

  i2s_driver_install(I2S_NUM_0, &i2sCfg, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pinCfg);
  i2s_set_clk(I2S_NUM_0, SAMPLE_RATE,
               I2S_BITS_PER_SAMPLE_16BIT,
               I2S_CHANNEL_MONO);

  Serial.println("Mic OK — 16kHz PDM");
}