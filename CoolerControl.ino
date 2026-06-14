// CoolerControl.ino — ESP-NOW sender + charging logic
// Sends fan/charger commands to MobileStandCooler via ESP-NOW.
// Replaces CoolerStatus.ino (old BLE client to cooler).

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>

// ── ESP-NOW Protocol (mirrors MobileStandCooler) ────────────────
#define CMD_FAN_ON       0x01
#define CMD_FAN_OFF      0x02
#define CMD_CHARGER_ON   0x03
#define CMD_CHARGER_OFF  0x04
#define MSG_BUTTON_PRESSED     0x10
#define MSG_STATUS_FAN_ON      0x11
#define MSG_STATUS_FAN_OFF     0x12
#define MSG_STATUS_CHARGER_ON  0x13
#define MSG_STATUS_CHARGER_OFF 0x14

typedef struct {
  uint8_t command;
} espnow_packet_t;

static uint8_t broadcastMac[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// ── Charging logic state (moved from MobileStandCooler/logic.ino) ──
static bool thermalCutoff = false;
static bool isChargingCycle = false;

// ── Commanded state (what we last told the cooler to do) ─────────
static uint8_t sCmdFan = 0;
static uint8_t sCmdCharger = 0;
static unsigned long sLastCmdMs = 0;

// ── Actual cooler state (from status reports) ────────────────────
static uint8_t sActualFan = 0;
static uint8_t sActualCharger = 0;
static bool sCoolerStatusChanged = false;
static unsigned long sLastStatusMs = 0;

// ── Forward declarations ─────────────────────────────────────────
static void sendEspNow(uint8_t cmd);
static void onDataRecv(const esp_now_recv_info_t *recvInfo, const uint8_t *data, int len);
static void onDataSent(const esp_now_send_info_t *txInfo, esp_now_send_status_t status);

// ── Public accessors (called from display.ino / SmartCharger.ino) ─
uint8_t getCmdFan()     { return sCmdFan; }
uint8_t getCmdCharger() { return sCmdCharger; }
uint8_t getActualFan()          { return sActualFan; }
uint8_t getActualCharger()      { return sActualCharger; }
bool didCoolerStatusChange()    { bool r = sCoolerStatusChanged; sCoolerStatusChanged = false; return r; }
void requestChargingCycle() { isChargingCycle = true; }

// Returns true if no status from MobileStandCooler for 65s
bool isCoolerOffline() { return (millis() - sLastStatusMs) > 65000; }

// Resend commands if actual cooler state doesn't match commanded state
void checkAndResendIfMismatch() {
  if (sActualFan != sCmdFan || sActualCharger != sCmdCharger) {
    sendCoolerCommands();
    Serial.println("State mismatch → resent commands");
  }
}

// ── Setup ────────────────────────────────────────────────────────
void setupCoolerControl() {
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed, restarting");
    ESP.restart();
  }
  esp_wifi_set_max_tx_power(8);  // 2 dBm minimum — devices are 1-1.5m apart
  esp_now_register_recv_cb(onDataRecv);
  esp_now_register_send_cb(onDataSent);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcastMac, 6);
  peer.channel = 0;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Failed to add broadcast peer");
  }

  Serial.println("ESP-NOW ready");
}

// ── Logic (from MobileStandCooler/logic.ino) ─────────────────────
void processLogic(uint8_t batteryLevel, uint8_t thermalStatus) {
  // 1. FAN — on at thermal >= 1 (proactive cooling)
  sCmdFan = (thermalStatus >= 1) ? 1 : 0;

  // 2. THERMAL PROTECTION with hysteresis (cutoff at >=3, restore at <=1)
  if (thermalStatus >= 3) {
    thermalCutoff = true;
  } else if (thermalStatus <= 1) {
    thermalCutoff = false;
  }

  // 3. CHARGING — start at <70%, stop at >=90%
  if (batteryLevel == 0) {
    // transient BLE read error, skip
  } else if (!isChargingCycle && !thermalCutoff && batteryLevel < 70) {
    isChargingCycle = true;
  } else if (batteryLevel >= 90) {
    isChargingCycle = false;
  }

  // 4. EXECUTION
  sCmdCharger = (isChargingCycle && !thermalCutoff) ? 1 : 0;
}

// ── Send current commanded state to MobileStandCooler ────────────
void sendCoolerCommands() {
  sendEspNow(sCmdFan ? CMD_FAN_ON : CMD_FAN_OFF);
  delay(5);
  sendEspNow(sCmdCharger ? CMD_CHARGER_ON : CMD_CHARGER_OFF);
  sLastCmdMs = millis();
}

// Returns true if it's been long enough to warrant a re-send
bool isCoolerCommandStale() {
  return (millis() - sLastCmdMs) > 30000;
}

// ── ESP-NOW callbacks ────────────────────────────────────────────

static void onDataRecv(const esp_now_recv_info_t *recvInfo, const uint8_t *data, int len) {
  if (len < (int)sizeof(espnow_packet_t)) return;

  espnow_packet_t *pkt = (espnow_packet_t*)data;
  switch (pkt->command) {
    case MSG_BUTTON_PRESSED:
      isChargingCycle = true;
      Serial.println("Button press from cooler → charging cycle ON");
      break;
    case MSG_STATUS_FAN_ON:
      sActualFan = 1;
      sCoolerStatusChanged = true;
      sLastStatusMs = millis();
      Serial.println("Status: Fan ON");
      break;
    case MSG_STATUS_FAN_OFF:
      sActualFan = 0;
      sCoolerStatusChanged = true;
      sLastStatusMs = millis();
      Serial.println("Status: Fan OFF");
      break;
    case MSG_STATUS_CHARGER_ON:
      sActualCharger = 1;
      sCoolerStatusChanged = true;
      sLastStatusMs = millis();
      Serial.println("Status: Charger ON");
      break;
    case MSG_STATUS_CHARGER_OFF:
      sActualCharger = 0;
      sCoolerStatusChanged = true;
      sLastStatusMs = millis();
      Serial.println("Status: Charger OFF");
      break;
    default:
      Serial.print("Unknown command: 0x");
      Serial.println(pkt->command, HEX);
      break;
  }
}

static void onDataSent(const esp_now_send_info_t *txInfo, esp_now_send_status_t status) {
  if (status != ESP_NOW_SEND_SUCCESS) {
    Serial.println("ESP-NOW send failed");
  }
}

static void sendEspNow(uint8_t cmd) {
  espnow_packet_t pkt;
  pkt.command = cmd;
  esp_now_send(broadcastMac, (uint8_t*)&pkt, sizeof(pkt));
}
