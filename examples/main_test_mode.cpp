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
#include <lr_fhss_v1_base_types.h>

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

void lorawan_init(lr1121_modem_hal_context_t& hal_context, lr1121_modem_system_rfswitch_cfg_t& modem_system_rf_switch_cfg) {
  lr1121_modem_response_code_t reset_response = lr1121_modem_system_reset(&hal_context);
  if (reset_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("System reset successful.");
  } else {
    Serial.print("System reset failed. Response code: ");
    Serial.println(reset_response);
  }
  delay(1000);

  uint8_t dev_eui[8] = {0x70, 0xB3, 0xD5, 0x7E, 0xD0, 0x06, 0xE0, 0xBC};
  lr1121_modem_response_code_t dev_eui_response = lr1121_modem_set_dev_eui(&hal_context, dev_eui);
  if (dev_eui_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("Dev EUI set successfully.");
  } else {
    Serial.print("Failed to set Dev EUI. Response code: ");
    Serial.println(dev_eui_response);
  }

  uint8_t join_eui[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  lr1121_modem_response_code_t join_eui_response = lr1121_modem_set_join_eui(&hal_context, join_eui);
  if (join_eui_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("Join EUI set successfully.");
  } else {
    Serial.print("Failed to set Join EUI. Response code: ");
    Serial.println(join_eui_response);
  }

  uint8_t nwk_key[16] = {0x11, 0x7D, 0xB0, 0x65, 0x48, 0x96, 0x55, 0xEF, 0x5B, 0x1A, 0x99, 0xA3, 0x29, 0x34, 0x3F, 0x33};
  lr1121_modem_response_code_t nwk_key_response = lr1121_modem_set_nwk_key(&hal_context, nwk_key);
  if (nwk_key_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("Network key set successfully.");
  } else {
    Serial.print("Failed to set network key. Response code: ");
    Serial.println(nwk_key_response);
  }

  lr1121_modem_response_code_t reg_mode_response = lr1121_modem_system_set_reg_mode(&hal_context, LR1121_MODEM_SYSTEM_REG_MODE_DCDC);
  if (reg_mode_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("Regulator mode set successfully.");
  } else {
    Serial.print("Failed to set regulator mode. Response code: ");
    Serial.println(reg_mode_response);
  }

  lr1121_modem_response_code_t rf_switch_response = lr1121_modem_system_set_dio_as_rf_switch(&hal_context, &modem_system_rf_switch_cfg);
  if (rf_switch_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("RF switch configured successfully.");
  } else {
    Serial.print("Failed to configure RF switch. Response code: ");
    Serial.println(rf_switch_response);
  }

  lr1121_modem_response_code_t tcxo_response = lr1121_modem_system_set_tcxo_mode(&hal_context, LR1121_MODEM_SYSTEM_TCXO_CTRL_1_8V, 320);
  if (tcxo_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("TCXO mode set successfully.");
  } else {
    Serial.print("Failed to set TCXO mode. Response code: ");
    Serial.println(tcxo_response);
  }

  lr1121_modem_response_code_t lfclk_response = lr1121_modem_system_cfg_lfclk(&hal_context, LR1121_MODEM_SYSTEM_LFCLK_XTAL, true );
  if (lfclk_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("LFCLK configured successfully.");
  } else {
    Serial.print("Failed to configure LFCLK. Response code: ");
    Serial.println(lfclk_response);
  }

  // ----- Start Test Mode -----
  lr1121_modem_response_code_t lorawan_mode_start_response = lr1121_modem_test_mode_start(&hal_context);
  if (lorawan_mode_start_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("LoRaWAN test mode started successfully.");
  } else {
    Serial.print("Failed to start LoRaWAN test mode. Response code: ");
    Serial.println(lorawan_mode_start_response);
  }

  lr1121_modem_response_code_t test_tx_cw_response = lr1121_modem_test_tx_cw(&hal_context, 150000000, 14);
  if (test_tx_cw_response == LR1121_MODEM_RESPONSE_CODE_OK) {
    Serial.println("Test TX CW command sent successfully.");
  } else {
    Serial.print("Failed to send Test TX CW command. Response code: ");
    Serial.println(test_tx_cw_response);
  }

  // lr1121_modem_response_code_t tx_inf_preamble_response = lr1121_modem_radio_set_tx_infinite_preamble(&hal_context);
  // if (tx_inf_preamble_response == LR1121_MODEM_RESPONSE_CODE_OK) {
  //   Serial.println("TX infinite preamble set successfully.");
  // } else {
  //   Serial.print("Failed to set TX infinite preamble. Response code: ");
  //   Serial.println(tx_inf_preamble_response);
  // }
}

void setup() {
  init_ports();
  init_pins();
  attachInterrupt(digitalPinToInterrupt(hal_context.int_pin), on_event, RISING);
  lorawan_init(hal_context, modem_system_rf_switch_cfg);

  pinMode(A5, OUTPUT);
  digitalWrite(A5, LOW);

  Serial.println("--- Setup complete ---");
}

void loop() {
  // if (joined == false && joining == false) {
  //   joining = true;
  //   lr1121_modem_response_code_t join_response = lr1121_modem_join(&hal_context);
  //   if (join_response == LR1121_MODEM_RESPONSE_CODE_OK) {
  //     Serial.println("Join request sent.");
  //   } else {
  //     Serial.print("Failed to send join request. Response code: ");
  //     Serial.println(join_response);
  //   }
  // }

  if (event_pending) {
    event_pending = false;
    process_events();
  }

  static unsigned long last_uplink_time = 0;
  unsigned long current_time = millis();

  // if (joined && (current_time - last_uplink_time >= 5000) && tx_done) {
  //   tx_done = false;
  //   last_uplink_time = current_time;
  //   // increment counter and send uplink
  //   loop_counter++;
  //   uint8_t payload[2];
  //   payload[0] = (loop_counter >> 8) & 0xFF;
  //   payload[1] = loop_counter & 0xFF;

  //   lr1121_modem_response_code_t uplink_response = lr1121_modem_request_tx(&hal_context, 1, LR1121_MODEM_UPLINK_UNCONFIRMED, payload, sizeof(payload));

  //   if (uplink_response == LR1121_MODEM_RESPONSE_CODE_OK) {
  //     Serial.print("Uplink sent: ");
  //     Serial.println(loop_counter);
  //   } else {
  //     Serial.print("Failed to send uplink. Response code: ");
  //     Serial.println(uplink_response);
  //   }
  // }

}
