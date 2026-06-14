static char sysMsg[22] = "";

void setupDisplay(uint8_t mobileBattery, uint8_t thermalStatus, bool connected,
                  uint8_t fan, uint8_t charger, uint8_t error, uint8_t reboot){

    u8g2.clearBuffer();
    setMobileBatteryStatus(mobileBattery);
    setThermalStatus(thermalStatus);
    setConnectionStatus(connected, fan, charger, error, reboot);
    renderCoolerStatus();
    if (sysMsg[0] && !connected) {
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.drawStr(0, 50, sysMsg);
    }
    u8g2.sendBuffer();
}


void setMobileBatteryStatus(uint8_t percentage){
    char buf[8];
    if (percentage > 99) percentage = 99;
    snprintf(buf, sizeof(buf), "%2d%%", percentage);
    u8g2.setFont(u8g2_font_logisoso32_tf);
    u8g2.drawStr(13, 39, buf);
}

void setThermalStatus(uint8_t status){
    uint8_t n = status > 4 ? 4 : status;
    static const uint8_t xc[] = {21, 37, 53, 69};
    for (uint8_t i = 0; i < 4; i++) {
        if (i < n) {
            u8g2.drawDisc(xc[i], 55, 6, U8G2_DRAW_ALL);
        } else {
            u8g2.drawCircle(xc[i], 55, 6, U8G2_DRAW_ALL);
        }
    }
}

void setConnectionStatus(bool connected, uint8_t fan, uint8_t charger, uint8_t error, uint8_t reboot){
    if (connected) return;
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 63, "DISCONNECTED");
}

void renderCoolerStatus() {
    if (isCoolerOffline()) return;

    u8g2.setFont(u8g2_font_10x20_tf);

    // Fan indicator (top-right) — actual state from cooler
    if (getActualFan()) {
        u8g2.drawBox(88, 9, 26, 26);
        u8g2.setDrawColor(0);
        u8g2.drawStr(97, 29, "F");
        u8g2.setDrawColor(1);
    } else {
        u8g2.drawFrame(88, 9, 26, 26);
        u8g2.drawStr(97, 29, "F");
    }

    // Charger indicator (right, below F) — actual state from cooler
    if (getActualCharger()) {
        u8g2.drawBox(88, 37, 26, 26);
        u8g2.setDrawColor(0);
        u8g2.drawStr(97, 57, "C");
        u8g2.setDrawColor(1);
    } else {
        u8g2.drawFrame(88, 37, 26, 26);
        u8g2.drawStr(97, 57, "C");
    }
}

void setSysMsg(String msg){
    strncpy(sysMsg, msg.c_str(), sizeof(sysMsg) - 1);
    sysMsg[sizeof(sysMsg) - 1] = '\0';
}

void showConnectMsg(const char* msg){
    strncpy(sysMsg, msg, sizeof(sysMsg) - 1);
    sysMsg[sizeof(sysMsg) - 1] = '\0';
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 12, msg);
    u8g2.sendBuffer();
}
