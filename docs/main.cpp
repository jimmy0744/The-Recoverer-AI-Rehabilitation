#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>

// ESP32 UART2 pins connected to M55M1.
// ESP32 TX2 GPIO17 -> M55M1 RX
// ESP32 RX2 GPIO16 -> M55M1 TX
static const int M55M1_RX_PIN = 16;
static const int M55M1_TX_PIN = 17;
static const uint32_t M55M1_BAUD = 115200;
static const int STATUS_LED_PIN = 2;

// Lock the bridge to the TriAnswer used in this project.
// If the BLE address changes after a TriAnswer reset, the exact name still works.
static const char *TARGET_NAME_EXACT = "TriBLE 2503-1";
static const char *TARGET_ADDRESS_EXACT = "d2:ef:aa:2f:bc:1d";
static const bool DEBUG_PRINT_RAW_TEXT = false;
static const bool DEBUG_DUMP_PACKET_HEX = false;
static const bool DEBUG_ECHO_M55M1_TO_USB = false;

static BLEAdvertisedDevice *targetDevice = nullptr;
static BLERemoteCharacteristic *notifyCharacteristic = nullptr;
static bool connected = false;
static bool everConnected = false;
static bool scanFinished = false;
static String targetNameSeen = "";
static String targetAddressSeen = "";
static int targetRssiSeen = 0;
static uint32_t triAnswerPacketCount = 0;

static bool stringEqualsIgnoreCase(String value, const char *expected) {
  if (expected == nullptr || strlen(expected) == 0) {
    return false;
  }

  value.toLowerCase();
  String expectedString = expected;
  expectedString.toLowerCase();
  return value == expectedString;
}

static bool isLockedTarget(const String &name, const String &address) {
  if (stringEqualsIgnoreCase(address, TARGET_ADDRESS_EXACT)) {
    return true;
  }

  return stringEqualsIgnoreCase(name, TARGET_NAME_EXACT);
}

static void sendLockedTargetStatus(const char *status) {
  Serial.print("TRI_STATUS,");
  Serial.print(status);
  Serial.print(",NAME=");
  Serial.print(targetNameSeen.length() ? targetNameSeen : "(no name)");
  Serial.print(",ADDR=");
  Serial.print(targetAddressSeen);
  Serial.print(",RSSI=");
  Serial.println(targetRssiSeen);

  Serial2.print("TRI_STATUS,");
  Serial2.print(status);
  Serial2.print(",NAME=");
  Serial2.print(targetNameSeen.length() ? targetNameSeen : "(no name)");
  Serial2.print(",ADDR=");
  Serial2.print(targetAddressSeen);
  Serial2.print(",RSSI=");
  Serial2.println(targetRssiSeen);
}

static void sendHexToM55M1(const uint8_t *data, size_t length) {
  Serial2.print("TRI_HEX,");
  for (size_t i = 0; i < length; i++) {
    if (data[i] < 0x10) {
      Serial2.print('0');
    }
    Serial2.print(data[i], HEX);
    if (i + 1 < length) {
      Serial2.print(' ');
    }
  }
  Serial2.print('\n');
}

static void printHexToSerial(const uint8_t *data, size_t length) {
  Serial.print("TRI_HEX,");
  for (size_t i = 0; i < length; i++) {
    if (data[i] < 0x10) {
      Serial.print('0');
    }
    Serial.print(data[i], HEX);
    if (i + 1 < length) {
      Serial.print(' ');
    }
  }
  Serial.print('\n');
}

static bool looksPrintable(const uint8_t *data, size_t length) {
  if (length == 0) {
    return false;
  }

  for (size_t i = 0; i < length; i++) {
    if (data[i] == '\r' || data[i] == '\n' || data[i] == '\t') {
      continue;
    }
    if (data[i] < 0x20 || data[i] > 0x7E) {
      return false;
    }
  }

  return true;
}

static void notifyCallback(BLERemoteCharacteristic *characteristic,
                           uint8_t *data,
                           size_t length,
                           bool isNotify) {
  (void)isNotify;

  triAnswerPacketCount++;

  Serial.print("TRI_PACKET,COUNT=");
  Serial.print(triAnswerPacketCount);
  Serial.print(",BYTES=");
  Serial.println(length);
  Serial.print("TRI_PACKET_UUID,");
  Serial.println(characteristic->getUUID().toString().c_str());

  if (DEBUG_PRINT_RAW_TEXT && looksPrintable(data, length)) {
    Serial2.print("TRI_TEXT,");
    Serial2.write(data, length);
    Serial2.print('\n');

    Serial.print("TRI_TEXT,");
    Serial.write(data, length);
    Serial.print('\n');
  } else {
    sendHexToM55M1(data, length);
    if (DEBUG_DUMP_PACKET_HEX) {
      printHexToSerial(data, length);
    }
  }
}

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) override {
    String name = advertisedDevice.haveName()
                      ? String(advertisedDevice.getName().c_str())
                      : "";
    String address = advertisedDevice.getAddress().toString().c_str();

    Serial.print("BLE found: ");
    Serial.print(name.length() ? name : "(no name)");
    Serial.print(" address=");
    Serial.print(address);
    Serial.print(" RSSI=");
    Serial.println(advertisedDevice.getRSSI());

    if (isLockedTarget(name, address)) {
      targetNameSeen = name;
      targetAddressSeen = address;
      targetRssiSeen = advertisedDevice.getRSSI();

      Serial.print("Locked target found: ");
      Serial.println(name);
      sendLockedTargetStatus("FOUND");

      BLEDevice::getScan()->stop();
      targetDevice = new BLEAdvertisedDevice(advertisedDevice);
      scanFinished = true;
    }
  }
};

static BLERemoteCharacteristic *findNotifyCharacteristic(BLERemoteService *service) {
  String serviceUuid = service->getUUID().toString().c_str();
  serviceUuid.toLowerCase();

  if (serviceUuid == "00001800-0000-1000-8000-00805f9b34fb" ||
      serviceUuid == "00001801-0000-1000-8000-00805f9b34fb") {
    Serial.println("  skip standard GAP/GATT service");
    return nullptr;
  }

  std::map<std::string, BLERemoteCharacteristic *> *characteristics =
      service->getCharacteristics();

  for (auto &entry : *characteristics) {
    BLERemoteCharacteristic *characteristic = entry.second;
    String characteristicUuid = characteristic->getUUID().toString().c_str();
    characteristicUuid.toLowerCase();

    Serial.print("  characteristic ");
    Serial.print(characteristicUuid);
    Serial.print(" notify=");
    Serial.print(characteristic->canNotify());
    Serial.print(" indicate=");
    Serial.println(characteristic->canIndicate());

    if (characteristicUuid == "00002a05-0000-1000-8000-00805f9b34fb") {
      Serial.println("  skip GATT service-changed characteristic");
      continue;
    }

    if (characteristic->canNotify() || characteristic->canIndicate()) {
      return characteristic;
    }
  }

  return nullptr;
}

static bool connectToTarget() {
  if (targetDevice == nullptr) {
    return false;
  }

  Serial.print("Connecting to ");
  Serial.println(targetDevice->toString().c_str());

  BLEClient *client = BLEDevice::createClient();
  if (!client->connect(targetDevice)) {
    Serial.println("BLE connect failed");
    return false;
  }

  Serial.println("BLE connected");

  std::map<std::string, BLERemoteService *> *services = client->getServices();
  for (auto &entry : *services) {
    BLERemoteService *service = entry.second;

    Serial.print("service ");
    Serial.println(service->getUUID().toString().c_str());

    notifyCharacteristic = findNotifyCharacteristic(service);
    if (notifyCharacteristic != nullptr) {
      notifyCharacteristic->registerForNotify(notifyCallback);

      Serial.print("Subscribed notify characteristic: ");
      Serial.println(notifyCharacteristic->getUUID().toString().c_str());
      sendLockedTargetStatus("CONNECTED");
      connected = true;
      everConnected = true;
      digitalWrite(STATUS_LED_PIN, HIGH);
      return true;
    }
  }

  Serial.println("No notify/indicate characteristic found");
  client->disconnect();
  return false;
}

static void startScan() {
  delete targetDevice;
  targetDevice = nullptr;
  notifyCharacteristic = nullptr;
  connected = false;
  scanFinished = false;

  Serial.print("Scanning for locked TriAnswer BLE device: ");
  Serial.print(TARGET_NAME_EXACT);
  Serial.print(" / ");
  Serial.println(TARGET_ADDRESS_EXACT);
  Serial2.print("TRI_STATUS,SCANNING,NAME=");
  Serial2.print(TARGET_NAME_EXACT);
  Serial2.print(",ADDR=");
  Serial2.println(TARGET_ADDRESS_EXACT);
  digitalWrite(STATUS_LED_PIN, LOW);

  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new ScanCallbacks());
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);
  scan->start(5, false);
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(M55M1_BAUD, SERIAL_8N1, M55M1_RX_PIN, M55M1_TX_PIN);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);
  delay(500);

  Serial.println();
  Serial.println("ESP32 TriAnswer BLE-to-M55M1 UART bridge");
  Serial.print("Locked target name: ");
  Serial.println(TARGET_NAME_EXACT);
  Serial.print("Locked target address: ");
  Serial.println(TARGET_ADDRESS_EXACT);
  Serial2.println("TRI_STATUS,BOOT");

  BLEDevice::init("ESP32_TRIANSWER_BRIDGE");
  startScan();
}

void loop() {
  static unsigned long lastScanBlinkMs = 0;
  static bool scanLed = false;

  if (everConnected) {
    while (Serial2.available()) {
      int value = Serial2.read();
      if (DEBUG_ECHO_M55M1_TO_USB) {
        Serial.write(value);
      }
    }
    delay(20);
    return;
  }

  if (scanFinished && !connected) {
    if (!connectToTarget()) {
      delay(1000);
      startScan();
    }
  }

  if (!scanFinished && !connected) {
    startScan();
  }

  while (Serial2.available()) {
    int value = Serial2.read();
    if (DEBUG_ECHO_M55M1_TO_USB) {
      Serial.write(value);
    }
  }

  if (!connected && millis() - lastScanBlinkMs >= 500) {
    lastScanBlinkMs = millis();
    scanLed = !scanLed;
    digitalWrite(STATUS_LED_PIN, scanLed ? HIGH : LOW);
  }

  delay(20);
}
