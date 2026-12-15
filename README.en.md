<div align="center">

<img src="docs/assets/logo.jpg" alt="neko-meshi-logger" width="720">

**A small M5Stack CoreInk device on the fridge that records when the cat was last fed.**

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-M5Stack%20CoreInk-orange)
![Framework](https://img.shields.io/badge/PlatformIO-Arduino-f5822a)

[日本語](README.md) | **English**

</div>

---

<div align="center">
<img src="docs/assets/device.jpg" alt="The CoreInk on the fridge, showing the time the cat was last fed" width="320">
<br>
<sub>The device, actually mounted on our fridge</sub>
</div>

## Features

- 🐱 **Glanceable**: the screen shows the last feeding time and the one before it. No button press to check
- 🔋 **Battery-friendly**: e-ink draws no power to hold the image. The device stays powered off and wakes on a long press of the side button
- 🛡️ **No double records**: presses within 5 minutes are ignored, and wake-ups other than the button never record
- 📡 **Nothing lost when offline**: records stay in flash and are sent together when Wi-Fi is available
- 📒 **Reviewable later**: records go to a Google Spreadsheet via n8n

## Purpose

Two people in our household feed the cat. The main goal is to stop one person from feeding the cat again, unaware that the other just did.

- Usage: look at the screen → feed the cat → right away, hold the side power button for 2–3 seconds (a short press does nothing)
- To check, just look at the screen. No button press is needed
- It does not record who fed the cat

```
Fed     12/08 (Tue)
     13:43
Before  12/08 07:10
```

(The actual screen text is in Japanese.)

## Architecture

```mermaid
flowchart LR
    subgraph fridge["Fridge"]
        coreink["M5Stack CoreInk<br/>- button → record<br/>- show time on e-ink<br/>- store in flash<br/>- sync clock via NTP"]
    end

    subgraph gcp["VM on Google Cloud"]
        n8n["n8n<br/>Webhook"]
    end

    sheets["Google Spreadsheet"]

    coreink -- "HTTPS" --> n8n --> sheets

    classDef device fill:#fff3e6,stroke:#f5822a,color:#222
    classDef cloud fill:#e8f6fd,stroke:#2f9bd6,color:#222
    class coreink device
    class n8n,sheets cloud
```

The flash on the device is the source of truth. n8n and the spreadsheet are just a log for looking back later.

## Roadmap

| Phase | Description | Status |
| --- | --- | --- |
| 1. Standalone device | Press → record → show on screen → power off. Presses within 5 minutes are ignored. A buzzer confirms a record or an ignored press. Wake-ups other than the button never record. NTP syncs the clock only when it can't be trusted. A "please charge" message appears on low battery | ✅ Implemented and verified on hardware ([add-feeding-button-standalone](openspec/changes/archive/2026-12-13-add-feeding-button-standalone/)). Items to confirm in daily use, such as battery life, are tracked in [#5](https://github.com/kuchida1981/neko-meshi-logger/issues/5) |
| 2. Sending | Sends over HTTPS to an n8n Webhook (press time, device name, battery voltage) and syncs the clock via NTP while connected. Unsent records are stored on the device and sent together next time; the screen shows "unsent". One beep means "sent", three beeps mean "unsent" | ✅ Implemented and verified on hardware ([add-feeding-send](openspec/changes/archive/2026-12-13-add-feeding-send/)). Items not yet verified on hardware: [#7](https://github.com/kuchida1981/neko-meshi-logger/issues/7) |
| 2.5 Diagnostics and response | Attaches device state (unsent count, Wi-Fi connection time, last failure) as `diag` to the first record so it can be checked later in the sheet. n8n returns 200 right after validation and then appends, preventing duplicate records caused by slow responses | ✅ Running (0.4.0. [add-diag-telemetry](openspec/changes/archive/2026-12-15-add-diag-telemetry/), [respond-before-append](openspec/changes/archive/2026-12-15-respond-before-append/)) |
| 3. n8n and storage | Authentication via a secret header, data validation, and recording to Google Spreadsheet ([feeding-webhook](openspec/specs/feeding-webhook/spec.md)) | ✅ Running |
| Later | Undoing accidental presses, periodic wake-ups for battery monitoring, fetching the last time from storage (when there are two or more devices) | 💭 Undecided |

Detailed decisions and requirements for each phase are managed in `openspec/`.

## Design

The primary design document is [docs/design.md](docs/design.md) (in Japanese). It covers the flow, screen and buzzer behavior, the payload, and how the device is called.

## Development

- Firmware: PlatformIO + Arduino + M5Unified
- Put Wi-Fi credentials, the Webhook URL, and the API key in `include/secrets.h` (template: `include/secrets.example.h`). This file is not committed
- Spec management: [OpenSpec](https://github.com/Fission-AI/OpenSpec)

Basic commands:

```bash
pio test -e native            # logic unit tests (no hardware needed)
pio run -e coreink            # development build
pio run -e coreink -t upload  # flash for development (no version constraint)
```

For the device that stays on the fridge, create a tag and then flash with the `coreink-release` environment. See ["端末への書き込み" in docs/design.md](docs/design.md#端末への書き込み) for the procedure.

## License

[MIT License](LICENSE)
