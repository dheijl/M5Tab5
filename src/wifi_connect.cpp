// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#include "wifi_connect.h"
#include "nvs_config.h"
#include "ui.h"

static NETWORK_CFG cfg;

// given on GOT_IP so the connect wait loop wakes immediately
static SemaphoreHandle_t got_ip_sem = nullptr;

static void wifi_got_ip_event(arduino_event_id_t, arduino_event_info_t) {
  xSemaphoreGive(got_ip_sem);
}

// WiFi.mode() blocks ~2.2 s while esp_hosted brings up the C6 over SDIO.
// Run it in a background task during setup so it overlaps with display/SD
// init; connect_wifi() waits for it to finish.
static SemaphoreHandle_t early_start_done = nullptr;

static void wifi_early_start_task(void *) {
  WiFi.mode(WIFI_STA);
  xSemaphoreGive(early_start_done);
  vTaskDelete(nullptr);
}

void start_wifi_early() {
  if (early_start_done) {
    return;
  }
  early_start_done = xSemaphoreCreateBinary();
  if (xTaskCreate(wifi_early_start_task, "wifi_early", 8192, nullptr, 1,
                  nullptr) != pdPASS) {
    // fall back to the normal synchronous WiFi.mode() in connect_wifi()
    vSemaphoreDelete(early_start_done);
    early_start_done = nullptr;
  }
}

// wifi connection, with ui in the status bar (UI_WIFI_X, UI_WIFI_Y)
void connect_wifi() {
  if (early_start_done) {
    xSemaphoreTake(early_start_done, portMAX_DELAY);
    vSemaphoreDelete(early_start_done);
    early_start_done = nullptr;
  }
  M5Canvas wifi_canvas(&M5.Display);
  wifi_canvas.setPsram(true);
  wifi_canvas.createSprite(UI_HALF_W, UI_STATUS_H);
  wifi_canvas.setFont(&fonts::FreeMonoBold12pt7b);
  wifi_canvas.setTextDatum(top_left);
  wifi_canvas.setTextColor(WHITE);

  if (!read_wifi(cfg)) {
    wifi_canvas.setTextColor(RED);
    wifi_canvas.drawString("no wifi config", 0, 4);
    wifi_canvas.pushSprite(UI_WIFI_X, UI_WIFI_Y);
    wifi_canvas.deleteSprite();
    vTaskDelay(10000);
    return;
  } else {
    log_d("NVS wifi config: %s %s", cfg.ssid, cfg.psw);
  }
  if (!got_ip_sem) {
    got_ip_sem = xSemaphoreCreateBinary();
    WiFi.onEvent(wifi_got_ip_event, ARDUINO_EVENT_WIFI_STA_GOT_IP);
  }
  // STA MODE
  // nothing to disconnect at boot; before the early start this call was a
  // no-op there anyway (hosted link not yet up)
  static bool first_connect = true;
  if (!first_connect) {
    WiFi.disconnect(false, false, 1UL);
  }
  first_connect = false;
  WiFi.setSleep(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  xSemaphoreTake(got_ip_sem, 0); // drop any stale GOT_IP from earlier
  WiFi.begin(cfg.ssid, cfg.psw);
  // Wait for connection
  uint32_t i = 0;
  while (WiFi.status() != WL_CONNECTED) {
    // wake on GOT_IP, or after 250 ms to blink the SSID
    if (xSemaphoreTake(got_ip_sem, pdMS_TO_TICKS(250)) == pdTRUE) {
      continue; // re-check status
    }
    if (i % 4 == 0) {
      wifi_canvas.setTextColor(WHITE);
    } else {
      wifi_canvas.setTextColor(RED);
    }
    wifi_canvas.drawString(cfg.ssid, 0, 4);
    wifi_canvas.pushSprite(UI_WIFI_X, UI_WIFI_Y);
    if (++i > 100) {
      break;
    }
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifi_canvas.setTextColor(GREEN);
    wifi_canvas.drawString(cfg.ssid, 0, 4);
    wifi_canvas.setTextColor(WHITE);
    wifi_canvas.drawString(WiFi.localIP().toString(), 160, 4);
  } else {
    wifi_canvas.setTextColor(RED);
    wifi_canvas.drawString(cfg.ssid, 0, 4);
  }
  wifi_canvas.pushSprite(UI_WIFI_X, UI_WIFI_Y);
  wifi_canvas.deleteSprite();
}

void wifiscan() {
  M5.Display.print("Wifi scan ..");
  int n = WiFi.scanNetworks();
  M5.Display.println("Scan done");
  if (n == 0) {
    M5.Display.println("no networks found");
  } else {
    M5.Display.print(n);
    M5.Display.println(" networks found");
    M5.Display.println(
        "Nr | SSID                             | RSSI | CH | Encryption");
    for (int i = 0; i < n; ++i) {
      // Print SSID and RSSI for each network found
      M5.Display.printf("%2d", i + 1);
      M5.Display.print(" | ");
      M5.Display.printf("%-32.32s", WiFi.SSID(i).c_str());
      M5.Display.print(" | ");
      M5.Display.printf("%4" PRId32, WiFi.RSSI(i));
      M5.Display.print(" | ");
      M5.Display.printf("%2" PRId32, WiFi.channel(i));
      M5.Display.print(" | ");
      switch (WiFi.encryptionType(i)) {
      case WIFI_AUTH_OPEN:
        M5.Display.print("open");
        break;
      case WIFI_AUTH_WEP:
        M5.Display.print("WEP");
        break;
      case WIFI_AUTH_WPA_PSK:
        M5.Display.print("WPA");
        break;
      case WIFI_AUTH_WPA2_PSK:
        M5.Display.print("WPA2");
        break;
      case WIFI_AUTH_WPA_WPA2_PSK:
        M5.Display.print("WPA+WPA2");
        break;
      case WIFI_AUTH_WPA2_ENTERPRISE:
        M5.Display.print("WPA2-EAP");
        break;
      case WIFI_AUTH_WPA3_PSK:
        M5.Display.print("WPA3");
        break;
      case WIFI_AUTH_WPA2_WPA3_PSK:
        M5.Display.print("WPA2+WPA3");
        break;
      case WIFI_AUTH_WAPI_PSK:
        M5.Display.print("WAPI");
        break;
      default:
        M5.Display.print("unknown");
      }
      M5.Display.println();
      delay(10);
    }
  }
}
