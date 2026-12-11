#include <Arduino.h>
#include <cstring>

const int RADAR_RX = 16;  // D16 nhan du lieu tu TX cua radar
const int RADAR_TX = 17;  // D17 gui lenh den RX cua radar

const uint8_t HEADER[] = {0xF4, 0xF3, 0xF2, 0xF1};
const uint8_t TAIL[]   = {0xF8, 0xF7, 0xF6, 0xF5};

uint8_t frame[128];
size_t used = 0;
unsigned long lastReport = 0;
unsigned long bytesReceived = 0;
unsigned long validFrames = 0;

void printTargets(const uint8_t *data, size_t length) {
    if (length == 0 || data[0] == 0) {
        Serial.println("Radar OK | Khong co muc tieu");
        return;
    }

    int count = data[0];
    Serial.printf("Radar OK | So muc tieu: %d\n", count);

    for (int i = 0; i < count; i++) {
        const uint8_t *target = data + 2 + 5 * i;

        Serial.printf("  #%d: D=%d m | goc=%d do | "
                      "v_rel=%d km/h | huong_raw=%02X | SNR=%d\n",
                      i + 1, target[1], int(target[0]) - 128,
                      target[3], target[2], target[4]);
    }
}

void discardBytes(size_t count) {
    used -= count;
    memmove(frame, frame + count, used);
}

void readRadarByte(uint8_t value) {
    frame[used++] = value;

    while (used >= sizeof(HEADER)) {
        if (memcmp(frame, HEADER, sizeof(HEADER)) != 0) {
            discardBytes(1);
            continue;
        }

        if (used < 6) return;  // Chua du 2 byte do dai

        size_t length = frame[4] | (size_t(frame[5]) << 8);
        size_t total = 6 + length + sizeof(TAIL);

        if (total > sizeof(frame)) {
            discardBytes(1);
            continue;
        }

        if (used < total) return;  // Cho nhan het khung

        const uint8_t *data = frame + 6;
        bool tailOK = memcmp(data + length, TAIL, sizeof(TAIL)) == 0;
        bool lengthOK = length == 0 ||
                        (length >= 2 && length == 2u + 5u * data[0]);

        if (tailOK && lengthOK) {
            validFrames++;
            printTargets(data, length);
            discardBytes(total);
        } else {
            discardBytes(1);  // Tim lai dau khung
        }
    }
}

void setup() {
    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1, RADAR_RX, RADAR_TX);
    Serial.println("Bat dau doc radar HLK-LD2451...");
}

void loop() {
    while (Serial2.available() > 0) {
        bytesReceived++;
        readRadarByte(Serial2.read());
    }

    if (millis() - lastReport >= 3000) {
        if (bytesReceived == 0) {
            Serial.println("Chua nhan byte nao tu radar");
        } else if (validFrames == 0) {
            Serial.printf("Da nhan %lu byte, chua co khung hop le\n",
                          bytesReceived);
        }
        bytesReceived = 0;
        validFrames = 0;
        lastReport = millis();
    }
}