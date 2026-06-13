# ESP32 / AutoBell Example: Initialise MQTTClient with External PSRAM Buffers

This example assumes every AutoBell-Net device has PSRAM.

It allocates a large MQTT RX buffer and TX buffer in PSRAM, then passes them into the new external-buffer constructor.

## Recommended Sizes

For AutoBell cloud messaging:

```cpp
static constexpr size_t MQTT_RX_BUFFER_SIZE = 16384;
static constexpr size_t MQTT_TX_BUFFER_SIZE = 8192;
```

This gives:

```text
RX usable MQTT buffer: 16 KB
RX actual allocation:  16 KB + 1 byte
TX buffer:             8 KB
Total PSRAM:           about 24 KB
```

The RX buffer must be able to hold the full MQTT packet, not just the JSON payload.

That means:

```text
MQTT fixed header
+ MQTT remaining length bytes
+ topic length bytes
+ topic string
+ packet id if QoS > 0
+ payload
+ extra null terminator byte
```

## Full Example

```cpp
#include <Arduino.h>
#include <WiFiClient.h>
#include <MQTT.h>
#include <esp_heap_caps.h>

static constexpr size_t MQTT_RX_BUFFER_SIZE = 16384;
static constexpr size_t MQTT_TX_BUFFER_SIZE = 8192;

static uint8_t* mqttRxBuffer = nullptr;
static uint8_t* mqttTxBuffer = nullptr;

static WiFiClient mqttWifiClient;
static MQTTClient* mqttClient = nullptr;

bool initMqttClientWithPsramBuffers() {
  if (!psramFound()) {
    Serial.println("[MQTT] PSRAM not found");
    return false;
  }

  mqttRxBuffer = static_cast<uint8_t*>(
      heap_caps_malloc(MQTT_RX_BUFFER_SIZE + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
  );

  mqttTxBuffer = static_cast<uint8_t*>(
      heap_caps_malloc(MQTT_TX_BUFFER_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
  );

  if (mqttRxBuffer == nullptr || mqttTxBuffer == nullptr) {
    Serial.println("[MQTT] Failed to allocate MQTT PSRAM buffers");

    if (mqttRxBuffer != nullptr) {
      heap_caps_free(mqttRxBuffer);
      mqttRxBuffer = nullptr;
    }

    if (mqttTxBuffer != nullptr) {
      heap_caps_free(mqttTxBuffer);
      mqttTxBuffer = nullptr;
    }

    return false;
  }

  memset(mqttRxBuffer, 0, MQTT_RX_BUFFER_SIZE + 1);
  memset(mqttTxBuffer, 0, MQTT_TX_BUFFER_SIZE);

  mqttClient = new MQTTClient(
      mqttRxBuffer,
      MQTT_RX_BUFFER_SIZE,
      mqttTxBuffer,
      MQTT_TX_BUFFER_SIZE
  );

  if (mqttClient == nullptr) {
    Serial.println("[MQTT] Failed to create MQTTClient instance");

    heap_caps_free(mqttRxBuffer);
    heap_caps_free(mqttTxBuffer);

    mqttRxBuffer = nullptr;
    mqttTxBuffer = nullptr;

    return false;
  }

  mqttClient->begin("autobellnet.com", 1883, mqttWifiClient);
  mqttClient->dropOverflow(true);
  mqttClient->setTimeout(5000);
  mqttClient->setKeepAlive(30);

  Serial.printf("[MQTT] RX PSRAM buffer: %u usable bytes, %u allocated bytes @ %p\n",
                static_cast<unsigned>(MQTT_RX_BUFFER_SIZE),
                static_cast<unsigned>(MQTT_RX_BUFFER_SIZE + 1),
                mqttRxBuffer);

  Serial.printf("[MQTT] TX PSRAM buffer: %u bytes @ %p\n",
                static_cast<unsigned>(MQTT_TX_BUFFER_SIZE),
                mqttTxBuffer);

  Serial.printf("[MQTT] Free PSRAM after MQTT init: %u bytes\n", ESP.getFreePsram());

  return true;
}

void mqttLoop() {
  if (mqttClient == nullptr) {
    return;
  }

  mqttClient->loop();
}

bool mqttPublishJson(const char* topic, const char* payload) {
  if (mqttClient == nullptr) {
    return false;
  }

  if (!mqttClient->connected()) {
    return false;
  }

  return mqttClient->publish(topic, payload);
}
```

## If You Need the Existing Global Name

If your current AutoBell code uses a global object named `MQTT_CLIENT`, the cleanest long-term change is to migrate to a pointer.

However, for minimal code churn, you can do this after declaring the pointer:

```cpp
static MQTTClient* MQTT_CLIENT_PTR = nullptr;

#define MQTT_CLIENT (*MQTT_CLIENT_PTR)
```

Then existing code like this can still compile:

```cpp
MQTT_CLIENT.loop();
MQTT_CLIENT.publish(topic, payload);
MQTT_CLIENT.connected();
```

Only use the macro if you are sure `MQTT_CLIENT_PTR` is initialised before any MQTT access happens.

## Recommended AutoBell Startup Flow

```cpp
void setup() {
  Serial.begin(115200);

  // Start WiFi or Ethernet first.
  // Then initialise the MQTT client.

  if (!initMqttClientWithPsramBuffers()) {
    Serial.println("[MQTT] MQTT init failed; cloud MQTT disabled");
    return;
  }

  // Connect/login/subscribe after this point.
}
```

## Why `dropOverflow(true)` Matters

If an incoming MQTT packet is larger than the RX buffer, the default library behaviour can close the connection.

With:

```cpp
mqttClient->dropOverflow(true);
```

oversized packets are drained/discarded instead of being delivered to the callback or killing the connection.

This is useful for production devices where one oversized cloud message should not destabilise the MQTT session.
