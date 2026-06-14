#include <Arduino.h>
#include <U8g2lib.h>
#include "BLEDevice.h"

#ifdef U8X8_HAVE_HW_I2C
#include <Wire.h>
#endif
// Tools → Partition Scheme → Select "No OTA (2MB APP/2MB SPIFFS)"

// Physical button pins (change these to match your wiring)
#define PIN_CHARGE_BUTTON   16  // press → request charging cycle
#define PIN_RESTART_BUTTON  17  // press → restart ESP32

// Forward declarations from CoolerControl.ino
void requestChargingCycle();
void setupCoolerControl();
void processLogic(uint8_t batteryLevel, uint8_t thermalStatus);
void sendCoolerCommands();
bool isCoolerCommandStale();
uint8_t getCmdFan();
uint8_t getCmdCharger();
uint8_t getActualFan();
uint8_t getActualCharger();
bool didCoolerStatusChange();
void checkAndResendIfMismatch();
bool isCoolerOffline();

// Forward declarations from display.ino
void setSysMsg(String msg);
void showConnectMsg(const char* msg);
void setDisplayValues();
void setupDisplay(uint8_t mobileBattery, uint8_t thermalStatus, bool connected,
                  uint8_t fan, uint8_t charger, uint8_t error, uint8_t reboot);

// Constructor for SSD1306 128x64 OLED (I2C) - U8G2 full frame buffer
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

static BLEUUID serviceUUID("0000180f-0000-1000-8000-00805f9b34fb");
static BLEUUID    charUUID("00002a19-0000-1000-8000-00805f9b34fb");

static BLEUUID thermalServiceUUID("0000181a-0000-1000-8000-00805f9b34fb");
static BLEUUID    thermalCharUUID("0000181a-0000-1000-8000-00805f9b34fb");
const  boolean run_app = true;
static boolean doConnect = false;
static boolean connected = false;
static boolean doScan = false;
static BLERemoteCharacteristic* pRemoteCharacteristic;
static BLERemoteCharacteristic* pThermalCharacteristic;
static BLEAdvertisedDevice* kDevice;

/**
   Scan for BLE servers and find the first one that advertises the service we are looking for.
*/
class AdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
    /**
        Called for each advertising BLE server.
    */
    void onResult(BLEAdvertisedDevice advertisedDevice) {
      Serial.print("BLE Advertised Device found: ");
      Serial.println(advertisedDevice.toString().c_str());
      // We have found a device, let us now see if it contains the service we are looking for.
      if (advertisedDevice.haveServiceUUID() && advertisedDevice.isAdvertisingService(serviceUUID)) {

        BLEDevice::getScan()->stop();
        kDevice = new BLEAdvertisedDevice(advertisedDevice);
        doConnect = true;
        doScan = true;

      }
    }
};

class ClientCallback : public BLEClientCallbacks {

    void onConnect(BLEClient* pclient) {
      Serial.println("onConnect");
      showConnectMsg("onConnect");
    }

    void onDisconnect(BLEClient* pclient) {
      connected = false;
      doScan = true;
      Serial.println("onDisconnect");
    }
};

bool connectToServer() {
     Serial.print("Forming a connection to ");
    Serial.println(kDevice->getAddress().toString().c_str());
    
    BLEClient* pClient = BLEDevice::createClient();
    showConnectMsg(" - Created client");

    pClient->setClientCallbacks(new ClientCallback());

    // Connect to the remove BLE Server.
    pClient->connect(kDevice);
    showConnectMsg("Connected to server");


    // Obtain a reference to the service we are after in the remote BLE server.
    BLERemoteService* pRemoteService = pClient->getService(serviceUUID);
    if (pRemoteService == nullptr) {
      Serial.print("Failed to find our service UUID: ");
      showConnectMsg("Failed to find UUID");
      Serial.println(serviceUUID.toString().c_str());
      pClient->disconnect();
      return false;
    }
    showConnectMsg("Found our service");


    // Obtain a reference to the characteristic in the service of the remote BLE server.
    pRemoteCharacteristic = pRemoteService->getCharacteristic(charUUID);
    if (pRemoteCharacteristic == nullptr) {
      Serial.print("Failed to find our characteristic UUID: ");
      showConnectMsg("Failed to find char");
      Serial.println(charUUID.toString().c_str());
      pClient->disconnect();
      return false;
    }
    showConnectMsg("Found our char");

    // Read the value of the characteristic.
    if(pRemoteCharacteristic->canRead()) {
      std::string value = std::string(pRemoteCharacteristic->readValue().c_str());
      Serial.print("The characteristic value was: ");
      Serial.println(value.c_str());
    }

    // Get thermal service + characteristic
    BLERemoteService* pThermalService = pClient->getService(thermalServiceUUID);
    if (pThermalService != nullptr) {
        pThermalCharacteristic = pThermalService->getCharacteristic(thermalCharUUID);
        if (pThermalCharacteristic != nullptr) {
            showConnectMsg("Found thermal char");
        } else {
            Serial.println(" - Thermal characteristic not found, continuing without it");
        }
    } else {
        Serial.println(" - Thermal service not found, continuing without it");
    }

    connected = true;
    return true;
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_CHARGE_BUTTON, INPUT_PULLUP);
  pinMode(PIN_RESTART_BUTTON, INPUT_PULLUP);

  u8g2.begin();
  u8g2.clearBuffer();
  u8g2.sendBuffer();

  //just test display
     // Choose font
    // u8x8.setFont(u8x8_font_chroma48medium8_r);
    // // Set cursor position (col, row)
    // u8x8.setCursor(2, 3);
    // // Print message
    // u8x8.print("Hello AKASH & HARSH");
    // u8x8.draw2x2String(0, 5, "Scale U");
    // end test display

  Serial.println("Starting BLE Client application...");
  showConnectMsg("Starting BLE Client");

   if (run_app){
    Serial.println("Starting BLE Client application...");
    showConnectMsg("Starting BLE Client");
    BLEDevice::init("Tonci");
    setupCoolerControl();
    // Display end
    // Retrieve a Scuranner and set the callback we want to use to be informed when we
    // have detected a new device.  Specify that we want active scanning and start the
    // scan to run for 5 seconds.
    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new AdvertisedDeviceCallbacks());
    pBLEScan->setInterval(1349);
    pBLEScan->setWindow(449);
    pBLEScan->setActiveScan(true);
    pBLEScan->start(5, false);
    delay(10000);
  }
}

uint8_t lastBattery = 0;
uint8_t lastThermal = 0;
long lastUpdate = millis();
static bool wasOffline = true;  // start as offline until first status arrives

void loop() {
    // ── Physical buttons ─────────────────────────────────────────
    const unsigned long debounceMs = 300;
    static unsigned long lastChargePress = 0;
    static unsigned long lastRestartPress = 0;
    static int lastChargeState = HIGH;
    static int lastRestartState = HIGH;

    int chargeState = digitalRead(PIN_CHARGE_BUTTON);
    if (chargeState == LOW && lastChargeState == HIGH && (millis() - lastChargePress) > debounceMs) {
        lastChargePress = millis();
        requestChargingCycle();
        Serial.println("Charge button → charging cycle ON");
    }
    lastChargeState = chargeState;

    int restartState = digitalRead(PIN_RESTART_BUTTON);
    if (restartState == LOW && lastRestartState == HIGH && (millis() - lastRestartPress) > debounceMs) {
        lastRestartPress = millis();
        Serial.println("Restart button → rebooting");
        delay(100);
        ESP.restart();
    }
    lastRestartState = restartState;

    if (doConnect == true) {
        if (connectToServer()) {
            Serial.println("Connected to BLE Server.");
            delay(500);
        } else {
            Serial.println("Failed to connect.");
            setSysMsg("Failed to connect");
        }
        doConnect = false;
    }

    if (connected) {
        uint8_t battery = 0;
        uint8_t thermal = 0;

        // Read battery
        std::string val = std::string(pRemoteCharacteristic->readValue().c_str());
        if (val.length() >= 1) {
            battery = (uint8_t)val[0];
        }

        // Read thermal (if available)
        if (pThermalCharacteristic != nullptr) {
            std::string tval = std::string(pThermalCharacteristic->readValue().c_str());
            if (tval.length() >= 1) {
                thermal = (uint8_t)tval[0];
            }
        }

        if (battery != lastBattery || thermal != lastThermal) {
            lastBattery = battery;
            lastThermal = thermal;

            Serial.print("Battery: ");
            Serial.print(battery);
            Serial.print("%  Thermal: ");
            Serial.println(thermal);

            // Run control logic and send commands to MobileStandCooler
            processLogic(battery, thermal);
            sendCoolerCommands();

            setupDisplay(battery, thermal, connected, getCmdFan(), getCmdCharger(), 0, 0);
        } else if (didCoolerStatusChange()) {
            setupDisplay(battery, thermal, connected, getCmdFan(), getCmdCharger(), 0, 0);
            checkAndResendIfMismatch();
        } else if (isCoolerCommandStale()) {
            // Periodic resend in case the cooler missed a broadcast
            sendCoolerCommands();
        }

        // Detect cooler online/offline transitions
        {
            bool offline = isCoolerOffline();
            if (offline != wasOffline) {
                wasOffline = offline;
                setupDisplay(battery, thermal, connected, getCmdFan(), getCmdCharger(), 0, 0);
            }
        }

        lastUpdate = millis();
    } else {
        // Detect cooler online/offline transitions (also refreshes display when offline)
        {
            bool offline = isCoolerOffline();
            if (offline != wasOffline) {
                wasOffline = offline;
                setupDisplay(lastBattery, lastThermal, connected, getCmdFan(), getCmdCharger(), 0, 0);
            }
        }
        setupDisplay(lastBattery, lastThermal, connected, getCmdFan(), getCmdCharger(), 0, 0);
        if (doScan) {
            BLEDevice::getScan()->start(0);
            connected = false;
        }
    }

    delay(1000);
}