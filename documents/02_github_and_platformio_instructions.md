# GitHub and PlatformIO Instructions

## 1. Fork the Library

Fork the upstream repository:

```text
https://github.com/256dpi/arduino-mqtt
```

For the easiest PlatformIO usage, keep the fork public.

A private fork can work, but PlatformIO then needs GitHub authentication, an SSH key, or token-based access. A public fork is simpler for local builds, CI, new PCs, and future maintenance.

## 2. Create a Focused Branch

Clone your fork:

```bash
git clone https://github.com/YOUR_GITHUB_USERNAME/arduino-mqtt.git
cd arduino-mqtt
```

Create a branch:

```bash
git checkout -b external-buffers
```

Make the code changes from `01_agentic_coding_instructions.md`.

Commit them:

```bash
git add .
git commit -m "Add external buffer constructor for MQTTClient"
```

Push the branch:

```bash
git push origin external-buffers
```

## 3. Point PlatformIO at Your Fork

In your AutoBell `platformio.ini`, replace:

```ini
lib_deps =
    256dpi/MQTT
```

with:

```ini
lib_deps =
    https://github.com/YOUR_GITHUB_USERNAME/arduino-mqtt.git#external-buffers
```

Example:

```ini
lib_deps =
    https://github.com/jaspernp/arduino-mqtt.git#external-buffers
```

## 4. Clean Old PlatformIO Dependency Cache

After changing `lib_deps`, remove the old registry version so the wrong `MQTT.h` is not used.

Option A:

```bash
pio pkg uninstall -l "MQTT"
pio run -t clean
pio run
```

Option B: manually delete the cached dependency folder:

```text
.pio/libdeps/<your_env_name>/MQTT
```

Then rebuild.

## 5. Tag a Known Good Version

Once the branch builds and is tested, create a stable tag:

```bash
git tag v2.5.2-autobell-psram
git push origin v2.5.2-autobell-psram
```

Then update PlatformIO to use the tag instead of the moving branch:

```ini
lib_deps =
    https://github.com/YOUR_GITHUB_USERNAME/arduino-mqtt.git#v2.5.2-autobell-psram
```

This makes production builds repeatable.

## 6. Offer the Enhancement Back Upstream

Open a pull request from your fork branch into the original repository.

GitHub PR settings:

```text
base repository: 256dpi/arduino-mqtt
base branch: master or main

head repository: YOUR_GITHUB_USERNAME/arduino-mqtt
compare branch: external-buffers
```

Suggested PR title:

```text
Add external buffer constructor for MQTTClient
```

Suggested PR description:

```text
This adds an optional MQTTClient constructor that allows callers to provide externally allocated read/write buffers.

This is useful on embedded platforms where applications may want explicit control over where large MQTT buffers are allocated, for example external RAM, static memory, custom memory pools, or PSRAM on ESP32-class devices.

The existing constructors and default allocation behaviour are unchanged.

The new constructor does not take ownership of the supplied buffers, so the caller remains responsible for keeping them valid for the lifetime of the MQTTClient instance.

The read buffer size argument keeps the same usable-size semantics as the existing constructor. Callers should provide one extra byte of read-buffer capacity for the library's existing null-termination behaviour.
```

## 7. Upstream-Friendly Design Notes

Keep the PR generic. Avoid naming the API after PSRAM.

Good wording:

```text
external buffers
caller-provided buffers
explicit memory placement
custom memory allocation
```

Avoid wording like:

```text
AutoBell-specific PSRAM fix
ESP32-only buffer patch
```

The more generic and boring the patch is, the more likely it is to be accepted.
