# Agentic Coding Instructions: Add External Buffer Constructor to 256dpi/arduino-mqtt

## Goal

Modify the library so `MQTTClient` can optionally use caller-provided read/write buffers instead of always allocating its own internal buffers with `malloc()`.

This is intended for embedded projects that want deterministic memory placement, such as ESP32 projects allocating large MQTT buffers in PSRAM.

Do **not** make this a PSRAM-specific library feature. Implement it as a generic external-buffer constructor.

## Required API

Preserve the existing constructors:

```cpp
MQTTClient(int bufSize = 128);
MQTTClient(int readBufSize, int writeBufSize);
```

Add this new constructor:

```cpp
MQTTClient(
    uint8_t* externalReadBuf,
    size_t externalReadBufSize,
    uint8_t* externalWriteBuf,
    size_t externalWriteBufSize
);
```

## Behaviour Requirements

1. Existing constructors must behave exactly as before.
2. The new constructor must use the provided buffers directly.
3. The new constructor must not allocate the read/write buffers internally.
4. The library must not free externally owned buffers in the destructor.
5. The caller is responsible for keeping external buffers valid for the lifetime of the `MQTTClient` object.
6. The read buffer size argument should represent the usable MQTT read-buffer size, matching the existing constructor semantics.
7. The caller should allocate the read buffer with one extra byte available, because the existing library uses `readBufSize + 1` to allow null termination.
8. Do not silently fall back to `malloc()` if external buffer pointers are null. Let bad usage fail clearly rather than unexpectedly allocating internal RAM.
9. Keep the patch minimal and easy to upstream.

## Suggested Header Change: `src/MQTTClient.h`

Find the public constructor declarations and add the external-buffer constructor:

```cpp
MQTTClient(int bufSize = 128);
MQTTClient(int readBufSize, int writeBufSize);

MQTTClient(
    uint8_t* externalReadBuf,
    size_t externalReadBufSize,
    uint8_t* externalWriteBuf,
    size_t externalWriteBufSize
);
```

Find the private buffer members. If the class already has these:

```cpp
uint8_t *readBuf;
uint8_t *writeBuf;
```

keep them, but add ownership flags:

```cpp
bool ownsReadBuf = true;
bool ownsWriteBuf = true;
```

If the project style avoids in-class initialisers, initialise the flags inside constructors instead.

## Suggested Implementation Change: `src/MQTTClient.cpp`

Keep the normal constructors backwards-compatible:

```cpp
MQTTClient::MQTTClient(int bufSize)
    : MQTTClient(bufSize, bufSize) {
}

MQTTClient::MQTTClient(int readBufSize, int writeBufSize) {
  this->readBufSize = readBufSize;
  this->writeBufSize = writeBufSize;

  this->readBuf = static_cast<uint8_t*>(
      malloc(static_cast<size_t>(readBufSize) + 1)
  );

  this->writeBuf = static_cast<uint8_t*>(
      malloc(static_cast<size_t>(writeBufSize))
  );

  this->ownsReadBuf = true;
  this->ownsWriteBuf = true;

  if (this->readBuf != nullptr) {
    memset(this->readBuf, 0, static_cast<size_t>(readBufSize) + 1);
  }

  if (this->writeBuf != nullptr) {
    memset(this->writeBuf, 0, static_cast<size_t>(writeBufSize));
  }
}
```

Add the external-buffer constructor:

```cpp
MQTTClient::MQTTClient(
    uint8_t* externalReadBuf,
    size_t externalReadBufSize,
    uint8_t* externalWriteBuf,
    size_t externalWriteBufSize
) {
  this->readBufSize = externalReadBufSize;
  this->writeBufSize = externalWriteBufSize;

  this->readBuf = externalReadBuf;
  this->writeBuf = externalWriteBuf;

  this->ownsReadBuf = false;
  this->ownsWriteBuf = false;

  if (this->readBuf != nullptr && externalReadBufSize > 0) {
    memset(this->readBuf, 0, externalReadBufSize + 1);
  }

  if (this->writeBuf != nullptr && externalWriteBufSize > 0) {
    memset(this->writeBuf, 0, externalWriteBufSize);
  }
}
```

Update the destructor so it only frees buffers owned by the library:

```cpp
MQTTClient::~MQTTClient() {
  this->clearWill();

  if (this->hostname != nullptr) {
    free((void*)this->hostname);
    this->hostname = nullptr;
  }

  if (this->ownsReadBuf && this->readBuf != nullptr) {
    free(this->readBuf);
    this->readBuf = nullptr;
  }

  if (this->ownsWriteBuf && this->writeBuf != nullptr) {
    free(this->writeBuf);
    this->writeBuf = nullptr;
  }
}
```

## Important Compatibility Notes

The real library may have slightly different constructor formatting or destructor contents. Preserve any existing logic not shown here.

Do not remove or rewrite unrelated code.

Do not change `lwmqtt` internals.

Do not change publish/subscribe/message callback behaviour.

Do not change the default buffer sizes.

## README Documentation Addition

Add a small example to the README near the buffer-size section:

```cpp
uint8_t readBuffer[1024 + 1];
uint8_t writeBuffer[1024];

MQTTClient client(
    readBuffer,
    1024,
    writeBuffer,
    1024
);
```

Suggested wording:

> Applications that require explicit memory placement can provide externally allocated buffers. The library does not take ownership of these buffers, so they must remain valid for the lifetime of the MQTTClient instance. The read buffer should have one extra byte of capacity for the library's existing null-termination behaviour.

## Acceptance Criteria

- Existing examples still compile.
- Existing constructors still allocate/free internal buffers.
- New constructor compiles with static buffers.
- New constructor compiles with heap/PSRAM allocated buffers.
- Destructor does not free externally owned buffers.
- README documents external buffer lifetime and RX `+1` requirement.
