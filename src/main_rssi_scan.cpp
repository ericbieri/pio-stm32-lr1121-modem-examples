#include <Arduino.h>
#include <SPI.h>
#include <lr1121_bootloader.h>
#include <lr1121_bootloader_types.h>
#include <lr1121_hal.h>
#include <lr1121_modem_bsp_types.h>
#include <lr1121_modem_common.h>
#include <lr1121_modem_driver_version.h>
#include <lr1121_modem_hal.h>
#include <lr1121_modem_hal_context.h>
#include <lr1121_modem_helper.h>
#include <lr1121_modem_lorawan.h>
#include <lr1121_modem_lorawan_types.h>
#include <lr1121_modem_lr_fhss_types.h>
#include <lr1121_modem_modem.h>
#include <lr1121_modem_modem_types.h>
#include <lr1121_modem_radio.h>
#include <lr1121_modem_radio_timings.h>
#include <lr1121_modem_relay.h>
#include <lr1121_modem_relay_types.h>
#include <lr1121_modem_regmem.h>
#include <lr1121_modem_system.h>
#include <lr1121_modem_system_types.h>
#include <lr1121_modem_radio_types.h>
#include <lr_fhss_v1_base_types.h>

/*!
 * @brief Helper macro that returned a human-friendly message if a command does not return LR11XX_STATUS_OK
 *
 * @remark The macro is implemented to be used with functions returning a @ref lr11xx_status_t
 *
 * @param[in] rc  Return code
 */
#define str(x) #x
#define xstr(x) str(x)


volatile bool event_pending = false;
volatile bool joined = false;
volatile bool joining = false;
volatile bool tx_done = true;

lr1121_modem_hal_context_t hal_context = {
  .cs_pin = 5,
  .busy_pin = 6,
  .int_pin = 11,
  .reset_pin = 12,
  .dio7_pin = 9,
  .dio8_pin = 10
};

lr1121_modem_system_rfswitch_cfg_t   modem_system_rf_switch_cfg = {
	.enable  = LR1121_MODEM_SYSTEM_RFSW0_HIGH | LR1121_MODEM_SYSTEM_RFSW1_HIGH | LR1121_MODEM_SYSTEM_RFSW2_HIGH | LR1121_MODEM_SYSTEM_RFSW3_HIGH,
	.standby = 0,
	.rx      = LR1121_MODEM_SYSTEM_RFSW1_HIGH,
	.tx      = LR1121_MODEM_SYSTEM_RFSW0_HIGH | LR1121_MODEM_SYSTEM_RFSW1_HIGH,
	.tx_hp   = LR1121_MODEM_SYSTEM_RFSW0_HIGH,
	.tx_hf   = 0
};

static uint16_t loop_counter = 0;

void assert(lr1121_modem_response_code_t rc, const char* message, const char* file, const char* func, int line) {
  if (rc != LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.print("Error at ");
    Serial.print(file);
    Serial.print(" - ");
    Serial.print(func);
    Serial.print(" (line ");
    Serial.print(line);
    Serial.print("): ");
    Serial.print(message);
    Serial.print(" Response code: ");
    const char* rc_str = nullptr;
    switch (rc) {
      case LR1121_MODEM_RESPONSE_CODE_OK: rc_str = "OK"; break;
      case LR1121_MODEM_RESPONSE_CODE_UNKOWN: rc_str = "UNKNOWN_COMMAND"; break;
      case LR1121_MODEM_RESPONSE_CODE_NOT_IMPLEMENTED: rc_str = "NOT_IMPLEMENTED"; break;
      case LR1121_MODEM_RESPONSE_CODE_NOT_INITIALIZED: rc_str = "NOT_INITIALIZED"; break;
      case LR1121_MODEM_RESPONSE_CODE_INVALID: rc_str = "INVALID_PARAMS"; break;
      case LR1121_MODEM_RESPONSE_CODE_BUSY: rc_str = "BUSY"; break;
      case LR1121_MODEM_RESPONSE_CODE_FAIL: rc_str = "FAIL"; break;
      case LR1121_MODEM_RESPONSE_CODE_BAD_CRC: rc_str = "BAD_CRC"; break;
      case LR1121_MODEM_RESPONSE_CODE_BAD_SIZE: rc_str = "BAD_SIZE"; break;
      case LR1121_MODEM_RESPONSE_CODE_FRAME_ERROR: rc_str = "FRAME_ERROR"; break;
      case LR1121_MODEM_RESPONSE_CODE_NO_TIME: rc_str = "NO_TIME"; break;
      case LR1121_MODEM_RESPONSE_CODE_NO_EVENT: rc_str = "NO_EVENT"; break;
      default: rc_str = "UNKNOWN"; break;
    }
    Serial.print(rc_str);
  } else {
    Serial.print(message);
    Serial.println(" - OK");
  }
}

void init_ports() {
   Serial.begin(115200);
  // while (!Serial) {
  //   // wait for serial port to connect. Needed for native USB
  // }

  SPI.begin();
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); // 1 MHz, adjust as needed
  Serial.println("SPI initialized");
  delay(1000);
}

void init_pins() {
   // Initialize pin modes
  pinMode(hal_context.cs_pin, OUTPUT); 
  digitalWrite(hal_context.cs_pin, HIGH);

  pinMode(hal_context.busy_pin, INPUT);
  
  pinMode(hal_context.int_pin, INPUT);
  
  pinMode(hal_context.reset_pin, OUTPUT);
  digitalWrite(hal_context.reset_pin, HIGH);

  pinMode(hal_context.dio7_pin, INPUT);
  pinMode(hal_context.dio8_pin, INPUT);
}


void on_event() {
  event_pending = true;
}

void process_events() {
  lr1121_modem_event_t event;
  
  while(lr1121_modem_helper_get_event_data(&hal_context, &event) == LR1121_MODEM_HELPER_STATUS_OK) {

    switch (event.event_type) {
      case LR1121_MODEM_LORAWAN_EVENT_RESET:
        Serial.print("Reset event, count: ");
        Serial.println(event.event_data.reset.count);
        break;
      case LR1121_MODEM_LORAWAN_EVENT_TX_DONE:
        tx_done = true;
        Serial.print("TX done event, status: ");
        Serial.println(event.event_data.txdone.status);
        break;
      case LR1121_MODEM_LORAWAN_EVENT_LINK_CHECK:
        Serial.print("Link check event, status: ");
        Serial.println(event.event_data.link_check.status);
        break;
      case LR1121_MODEM_LORAWAN_EVENT_LORAWAN_MAC_TIME:
        Serial.print("LoRaWAN MAC time event, status: ");
        Serial.println(event.event_data.mac_time.status);
        break;
      case LR1121_MODEM_LORAWAN_EVENT_ALARM:
        Serial.println("Alarm event");
        break;
      case LR1121_MODEM_LORAWAN_EVENT_JOINED:
        Serial.println("Joined event");
        joined = true;
        joining = false;
        break;
      case LR1121_MODEM_LORAWAN_EVENT_JOIN_FAIL:
        Serial.println("Join fail event");
        joined = false;
        joining = false;
        break;
      case LR1121_MODEM_LORAWAN_EVENT_DOWN_DATA:
        Serial.println("Down data event");
        break;
      default:
        Serial.println("Unknown event type: ");
        Serial.println(event.event_type);
        break;
    }
  }
  event_pending = false;
}

void radio_init(lr1121_modem_hal_context_t& hal_context, lr1121_modem_system_rfswitch_cfg_t& modem_system_rf_switch_cfg) {
  

  assert(lr1121_modem_system_reset(&hal_context), "Driver version check", __FILE__, __func__, __LINE__);
  lr1121_modem_response_code_t reset_response = lr1121_modem_system_reset(&hal_context);
  delay(1000);

  assert(lr1121_modem_system_set_reg_mode(&hal_context, LR1121_MODEM_SYSTEM_REG_MODE_DCDC), "Set regulator mode", __FILE__, __func__, __LINE__);
  assert(lr1121_modem_system_set_dio_as_rf_switch(&hal_context, &modem_system_rf_switch_cfg), "Configure RF switch", __FILE__, __func__, __LINE__);
  assert(lr1121_modem_system_set_tcxo_mode(&hal_context, LR1121_MODEM_SYSTEM_TCXO_CTRL_1_8V, 320), "Set TCXO mode", __FILE__, __func__, __LINE__);
  assert(lr1121_modem_system_cfg_lfclk(&hal_context, LR1121_MODEM_SYSTEM_LFCLK_XTAL, true), "Configure LFCLK", __FILE__, __func__, __LINE__);
  
  // ----- Init RSSI scan -----
  assert(lr1121_modem_set_suspend(&hal_context, LR1121_MODEM_SUSPEND), "Modem Suspend",__FILE__, __func__, __LINE__);
  assert(lr1121_modem_radio_set_pkt_type(&hal_context, LR1121_MODEM_RADIO_PKT_TYPE_GFSK), "Set packet type GFSK", __FILE__, __func__, __LINE__);

  lr1121_modem_radio_pa_cfg_t pa_pwr_cfg = {}; // Fill with actual PA config
  uint8_t PA_RAMP_TIME = 0x08; // Example ramp time
  // lr1121_modem_radio_fallback_mode_t FALLBACK_MODE = LR1121_MODEM_RADIO_FALLBACK_STDBY_RC;
  // smtc_shield_lr11xx_t shield = {}; // Fill with actual shield config

  uint32_t rf_frequency_hz = 148000000; 
  assert(lr1121_modem_radio_set_rf_freq(&hal_context, rf_frequency_hz), "Set RF frequency", __FILE__, __func__, __LINE__);
  // assert(lr1121_modem_radio_set_rssi_calibration(&hal_context, smtc_shield_lr11xx_get_rssi_calibration_table(&shield, rf_frequency_hz)), "Set RSSI calibration", __FILE__, __func__, __LINE__);
  // assert(lr1121_modem_radio_set_pa_cfg(&hal_context, &(pa_pwr_cfg.pa_config)), "Set PA config", __FILE__, __func__, __LINE__);
  // assert(lr1121_modem_radio_set_tx_params(&hal_context, pa_pwr_cfg.power, PA_RAMP_TIME), "Set TX params", __FILE__, __func__, __LINE__);
  // assert(lr1121_modem_radio_set_rx_tx_fallback_mode(&hal_context, FALLBACK_MODE), "Set RX/TX fallback mode", __FILE__, __func__, __LINE__);
  // assert(lr1121_modem_radio_cfg_rx_boosted(&hal_context, false), "Configure RX boosted mode", __FILE__, __func__, __LINE__);

  // Example GFSK parameters, replace with actual values as needed
  lr1121_modem_radio_mod_params_gfsk_t gfsk_mod_params = {
    .br_in_bps = 50000, // Bitrate
    .pulse_shape = LR1121_MODEM_RADIO_GFSK_PULSE_SHAPE_OFF, // Pulse shape
    .bw_dsb_param = LR1121_MODEM_RADIO_GFSK_BW_4800, // Bandwidth
    .fdev_in_hz = 25000 // Frequency deviation
  };

  lr1121_modem_radio_pkt_params_gfsk_t gfsk_pkt_params = {
    .preamble_len_in_bits = 32, // Preamble length
    .preamble_detector = LR1121_MODEM_RADIO_GFSK_PREAMBLE_DETECTOR_MIN_16BITS, // Preamble detector
    .sync_word_len_in_bits = 40, // Sync word length
    .address_filtering = LR1121_MODEM_RADIO_GFSK_ADDRESS_FILTERING_DISABLE, // Address filtering
    .header_type = LR1121_MODEM_RADIO_GFSK_PKT_VAR_LEN, // Header type
    .pld_len_in_bytes = 7, // Payload length
    .crc_type = LR1121_MODEM_RADIO_GFSK_CRC_1_BYTE_INV, // CRC type
    .dc_free = LR1121_MODEM_RADIO_GFSK_DC_FREE_WHITENING // DC free (whitening)
  };

  uint8_t gfsk_sync_word[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF }; 

  assert(lr1121_modem_radio_set_gfsk_mod_params(&hal_context, &gfsk_mod_params), "Set GFSK modulation params", __FILE__, __func__, __LINE__);
  assert(lr1121_modem_radio_set_gfsk_pkt_params(&hal_context, &gfsk_pkt_params), "Set GFSK packet params", __FILE__, __func__, __LINE__);
  assert(lr1121_modem_radio_set_gfsk_sync_word(&hal_context, gfsk_sync_word), "Set GFSK sync word", __FILE__, __func__, __LINE__);

  // Define missing constants
  const uint16_t FSK_WHITENING_SEED = 0x0123;
  const uint16_t FSK_CRC_SEED = 0x0123;
  const uint32_t FSK_CRC_POLYNOMIAL = 0x1021; 
  const uint8_t FSK_NODE_ADDRESS = 0xC1;      
  const uint8_t FSK_BROADCAST_ADDRESS = 0xFF; 

  // Set GFSK whitening seed
  assert(lr1121_modem_radio_set_gfsk_whitening_seed(&hal_context, FSK_WHITENING_SEED), "Set GFSK whitening seed", __FILE__, __func__, __LINE__);
  // Set GFSK CRC parameters
  assert(lr1121_modem_radio_set_gfsk_crc_params(&hal_context, FSK_CRC_SEED, FSK_CRC_POLYNOMIAL), "Set GFSK CRC params", __FILE__, __func__, __LINE__);
  // Set GFSK packet address
  // assert(lr1121_modem_radio_set_gfsk_pkt_address(&hal_context, FSK_NODE_ADDRESS, FSK_BROADCAST_ADDRESS), "Set GFSK packet address", __FILE__, __func__, __LINE__);

}

void setup() {
  init_ports();
  init_pins();
  attachInterrupt(digitalPinToInterrupt(hal_context.int_pin), on_event, RISING);
  radio_init(hal_context, modem_system_rf_switch_cfg);

  pinMode(A5, OUTPUT);
  digitalWrite(A5, LOW);

  Serial.println("--- Setup complete ---");
}

void loop() {
  int8_t result = 0;

  uint32_t freq_hz = 148000000; // Example frequency, adjust as needed
  lr1121_modem_radio_set_rf_freq(&hal_context, freq_hz);
  lr1121_modem_radio_set_rx_with_timeout_in_rtc_step(&hal_context, 0xFFFFFF);

  assert(lr1121_modem_radio_get_rssi_inst(&hal_context, &result), "Get RSSI", __FILE__, __func__, __LINE__);
  Serial.print("RSSI: ");
  Serial.print(result);
  Serial.println(" dBm");

  delay(1000); 
}
