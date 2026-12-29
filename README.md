# Menu Hassio for Pebble

A Pebble watchapp to monitor sensors, control lights and switches, and chat through Home Assistant. Lights can also come directly from a Philips Hue bridge or from Shelly devices.

## Features

- **Sensor gauges:** select one or more sensors and cycle through them on the main screen.
- **History graph:** shake your wrist to see the current sensor's history.
- **Lights and switches:** one device per full screen, with a different background for on and off. Up to 20 devices in total.
- **Sources:** Home Assistant (`light.*`, `switch.*`), Philips Hue (local API) and Shelly (Gen1 and Gen2+).
- **Chat:** one message per screen, with the sender (`da:`) or recipient (`a:`) at the top. Dictation and canned messages. The last 5 messages are kept.

## Requirements

- Pebble SDK
- Home Assistant with a Long-Lived Access Token
- For the chat: an `input_text.pebble_chat` helper and a to-do list `todo.utenti_chat` with one active item per recipient

```yaml
input_text:
  pebble_chat:
    name: Pebble Chat
    max: 255
```

## Build and install

```bash
pebble build
pebble install --phone PHONE_IP
pebble logs --phone PHONE_IP
```

## Configuration

Open the app settings in the Pebble mobile app.

1. Enter the Home Assistant URL, the access token and your chat nickname.
2. Select lights, switches and sensors (both lists can be searched).
3. Save.

**Philips Hue:** enter the bridge IP (or leave it empty for automatic discovery), tap *Associa bridge Hue* and press the bridge button within 30 seconds. Then reopen the settings. The bridge must accept plain HTTP: if it answers `403 HTTP access is blocked`, enable unsecured connections in the Hue app. With HTTP, the API key travels unencrypted on your network.

**Shelly:** enter one or more IP addresses separated by commas, save, then reopen the settings. Password-protected devices are not supported.

## Controls

| Screen | Button | Action |
|---|---|---|
| Main | Up | Next sensor |
| Main | Select | Lights and switches |
| Main | Down | Chat |
| Main | Shake | History graph |
| Lights | Up / Down | Previous / next device |
| Lights | Select or shake | Toggle |
| Chat | Up / Down | Scroll, then previous / next message |
| Chat | Select | Choose recipient and write |
| Graph | Up / Down | Longer / shorter time range (6 h steps) |

The app closes automatically after a short period of inactivity on the main screen.

## Notes

- Accented letters in chat are shown with an apostrophe (`è` becomes `e'`) because of the large system font.
- The phone must be able to reach Home Assistant, the Hue bridge and the Shelly devices.

---

**Author:** Igino  
**License:** MIT
