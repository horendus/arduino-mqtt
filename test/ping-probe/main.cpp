#include <MQTT.h>

#include <algorithm>
#include <cassert>
#include <deque>

static uint32_t clockNow;
uint32_t millis() { return clockNow; }
void delay(uint32_t elapsed) { clockNow += elapsed; }

struct Broker : Client {
  bool open = false;
  int pings = 0;
  int reads = 0;
  std::deque<uint8_t> bytes;

  int connect(const char*, uint16_t) override { return 1; }
  int connect(IPAddress, uint16_t) override { return 1; }
  int available() override { return bytes.size(); }
  int read(uint8_t* buf, size_t len) override {
    ++reads;
    size_t n = std::min(len, bytes.size());
    for (size_t i = 0; i < n; ++i) { buf[i] = bytes.front(); bytes.pop_front(); }
    return n;
  }
  size_t write(const uint8_t* buf, size_t len) override {
    if (len == 2 && buf[0] == 0xc0 && buf[1] == 0x00) ++pings;
    // Like TCP in a black hole: still accepts outgoing bytes into a local
    // buffer, even though the broker hasn't received or confirmed them.
    return len;
  }
  int connected() override { return open; }
  void stop() override { open = false; bytes.clear(); }
  void accept() { open = true; bytes = {0x20, 0x02, 0x00, 0x00}; }
  void reply() { bytes = {0xd0, 0x00}; }
};

static void start(MQTTClient& mqtt, Broker& broker, uint32_t now) {
  clockNow = now;
  broker.accept();
  assert(mqtt.connect("test", true));
}

int main() {
  Broker broker;
  MQTTClient mqtt(128);
  mqtt.begin(broker);
  mqtt.setOptions(60, true, 1000);
  mqtt.setPingProbe(20000, 10000);

  // Outbound QoS 0 activity does not postpone either probe scheduling or
  // expiry when the broker has silently stopped responding.
  start(mqtt, broker, 1000);
  for (clockNow = 2000; clockNow < 21000; clockNow += 1000) {
    assert(mqtt.publish("progress", "data"));
    assert(mqtt.loop() && broker.pings == 0);
  }
  const int reads = broker.reads;
  assert(mqtt.loop() && broker.pings == 1 && broker.reads == reads);
  for (clockNow = 22000; clockNow < 31000; clockNow += 1000) {
    assert(mqtt.publish("progress", "data"));
    assert(mqtt.loop() && broker.pings == 1 && broker.reads == reads);
  }
  assert(!mqtt.loop() && !mqtt.connected() && mqtt.lastError() == LWMQTT_PONG_TIMEOUT);

  // A timely broker packet proves liveness; a later missed response is
  // independent. Neither the failed probe nor its time carries into reconnect.
  start(mqtt, broker, 45000);
  clockNow = 64999;
  assert(mqtt.loop() && broker.pings == 1);
  clockNow = 65000;
  assert(mqtt.loop() && broker.pings == 2);
  clockNow = 74400;
  broker.reply();
  assert(mqtt.loop() && mqtt.connected());
  clockNow = 94399;
  assert(mqtt.loop() && broker.pings == 2);
  clockNow = 94400;
  assert(mqtt.loop() && broker.pings == 3);
  clockNow = 104400;
  assert(!mqtt.loop() && mqtt.lastError() == LWMQTT_PONG_TIMEOUT);

  // Independent timer uses wrap-safe unsigned subtraction.
  start(mqtt, broker, UINT32_MAX - 10000u);
  clockNow = 9999;
  assert(mqtt.loop() && broker.pings == 4);
  clockNow = 19998;
  assert(mqtt.loop());
  clockNow = 19999;
  assert(!mqtt.loop() && mqtt.lastError() == LWMQTT_PONG_TIMEOUT);

  // Existing users can keep stock behavior, including resetting the
  // ordinary keepalive timer after a successful local publish.
  mqtt.setPingProbe(0, 0);
  start(mqtt, broker, 3000);
  clockNow = 60000;
  assert(mqtt.publish("progress", "data"));
  clockNow = 90000;
  assert(mqtt.loop() && broker.pings == 4);
  clockNow = 120001;
  assert(mqtt.loop() && broker.pings == 5);
}
