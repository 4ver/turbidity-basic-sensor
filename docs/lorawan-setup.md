# LoRaWAN Setup (The Things Network)

This project uses **LoRaWAN OTAA** via the [MCCI LMIC](https://github.com/mcci-catena/arduino-lmic) library on EU868. Uplinks are forwarded to your application by TTN; from there you can POST to [webhook.site](https://webhook.site) or any HTTP endpoint.

## Architecture

```
TTGO sensor  →  LoRaWAN gateway  →  The Things Network  →  HTTP webhook
  (this repo)     (community/yours)    (console.thethings.network)
```

The ESP32 never talks to the internet directly. TTN receives the uplink and triggers your webhook integration.

## 1. Create a TTN account and application

1. Sign up at [console.thethings.network](https://console.thethings.network/) (The Things Stack v3).
2. **Applications → Create application** (e.g. `cork-turbidity`).
3. Note your **Application ID**.

## 2. Register the end device

1. Inside the application: **End devices → Add end device**.
2. **Manually** enter the following:
   - **JoinEUI / AppEUI:** `0000000000000000` (TTN default; tick "Fill with zeros")
   - **DevEUI:** click **Generate** (or use the MAC-based ID printed on boot if you add that later)
   - **AppKey:** **Generate**
3. **Frequency plan:** Europe 863–870 MHz (SF9 for EU868–868.1 used by DR2/SF9)
4. **LoRaWAN version:** 1.0.2 or 1.0.3
5. **Regional Parameters version:** RP001 or RP002 (match TTN defaults for EU868)

Save the device. Copy **JoinEUI**, **DevEUI**, and **AppKey** from the device overview.

## 3. Configure `include/secrets.h`

```bash
cp include/secrets.h.example include/secrets.h
```

Fill in the byte arrays. **Byte order matters:**

| Field | TTN console setting |
|-------|---------------------|
| Join EUI | **LSB** |
| Dev EUI | **LSB** |
| App Key | **MSB** (default) |

Example — if TTN shows DevEUI `70B3D57ED0051234`:

- LSB array ends with the bytes as shown reversed in pairs: `0x34, 0x12, 0x05, 0xD0, 0x7E, 0xD5, 0xB3, 0x70`

When in doubt, use TTN's **copy** button with the LSB/MSB toggle indicated in the console.

`secrets.h` is gitignored — never commit real keys.

## 4. Flash firmware

```bash
# Bench: continuous uplinks every 2 s
pio run -e ttgo-lora32-v21-test -t upload
pio device monitor

# Field: one uplink per wake, 15 min deep sleep
pio run -t upload
```

Expected serial output after credentials are correct:

```
[lorawan] joining...
[lorawan] joined
[meas] raw=... avg=... clarity=...% vbat=...V
[lorawan] TX start
[lorawan] TX complete
[lorawan] uplink OK
```

## 5. Verify uplinks on TTN

**Live data** tab on your end device should show uplinks on **FPort 1** with a CSV payload:

```
CORK-TURB-01,<avg_adc>,<clarity_pct>,<battery_v>
```

## 6. HTTP webhook integration (webhook.site)

1. Open your [webhook.site URL](https://webhook.site/c8ae4679-cef5-4796-bbc4-3036c0f5937a) and leave the page open.
2. In TTN: **Application → Webhooks → Add webhook → Custom webhook**.
3. **Webhook ID:** `webhook-site`
4. **Webhook format:** JSON
5. **Base URL:** `https://webhook.site/c8ae4679-cef5-4796-bbc4-3036c0f5937a`
6. Enable **Uplink message** (and optionally **Join accept** for debugging).
7. Save.

Each successful uplink from the sensor should appear on webhook.site as a JSON POST from TTN.

### Optional payload formatter

To send a cleaner JSON body, add an **Application → Payload formatters → Uplink** JavaScript formatter:

```javascript
function decodeUplink(input) {
  var text = String.fromCharCode.apply(null, input.bytes);
  var parts = text.split(',');
  return {
    data: {
      device_id: parts[0],
      avg_adc: parseInt(parts[1]),
      clarity_pct: parseInt(parts[2]),
      battery_v: parseFloat(parts[3])
    }
  };
}
```

## 7. Gateway coverage (Cork)

OTAA join and uplinks require a **LoRaWAN gateway** in range (typically 2–15 km outdoors depending on terrain).

- Check [TTN map](https://www.thethingsnetwork.org/map) for community gateways near Cork Harbor.
- For bench dev at home: a **USB LoRaWAN gateway** (e.g. RAK7268, SenseCAP M1) or a second TTGO running a packet-forwarder is often needed if no public gateway is in range.

Without a gateway in range, serial will show `join failed` or join timeout.

## Troubleshooting

| Symptom | Likely cause |
|---------|----------------|
| `join failed` | Wrong DevEUI/AppKey byte order, or no gateway in range |
| Join timeout | No gateway heard; check antenna and EU868 plan |
| `uplink FAIL` | Not joined yet, or previous TX still pending |
| TTN sees data, webhook empty | Webhook URL wrong or integration not enabled for uplinks |
| Join works at desk, fails in field | Move closer to gateway or deploy your own |

See also [troubleshooting.md](troubleshooting.md) for board-specific issues (GPIO16, USB upload, etc.).
