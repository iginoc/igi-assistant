# Handoff: Menu Hassio (igi-assistant)

Repository: https://github.com/iginoc/igi-assistant
Data: 29 dicembre 2026. Versione in `package.json`: 1.5.1.

## File principali

| File | Contenuto |
|---|---|
| `src/c/orologio-hassio.c` | Interfaccia sull'orologio: gauge, grafico, luci, chat |
| `src/pkjs/index.js` | Telefono: Home Assistant, Hue, Shelly, chat, pagina di configurazione |
| `package.json` | UUID, piattaforme, risorse |
| `pebble-config.html` | Non usato: la pagina è generata da `getConfigPage()` |

Piattaforme: aplite, basalt, chalk, diorite, emery, gabbro.

## Come funziona

L'orologio e il telefono comunicano con AppMessage, con chiavi numeriche definite **in entrambi i file** (0–22, devono restare allineate). Il 12 e il 13 erano del multimediale, ora rimosso.

- Luci e switch: aggiornati ogni 30 s, inviati uno alla volta.
- Sensore: aggiornato ogni 5 s. L'elenco e l'indice corrente stanno sul telefono; l'orologio invia solo `KEY_SENSOR_STEP`.
- Chat: `input_text.pebble_chat`, formato `(destinatario) testo (mittente)`.

ID dei dispositivi:

- Home Assistant: `light.nome`, `switch.nome`
- Hue: `hue:<numero>`
- Shelly: `shelly:<ip>:<g1|g2>:<tipo>:<canale>`

Chiavi in `localStorage`: `pebble_ha_url`, `pebble_ha_token`, `pebble_nickname`, `pebble_lights_config`, `pebble_light_names`, `pebble_sensors_config`, `pebble_sensor_index`, `pebble_sensor_config` (vecchia, letta per compatibilità), `pebble_hue_ip`, `pebble_hue_user`, `pebble_hue_status`, `pebble_shelly_ips`.

## Scelte da mantenere

- Nessuna conversione in maiuscolo di nomi e destinatari.
- Chat: testo in Bitham 42 Bold, intestazione in Bitham 30 Black, con le lettere accentate sostituite da `replace_accents()`.
- Se una sorgente (HA, Hue, Shelly) non risponde, le altre continuano a funzionare e la selezione salvata resta.

## Stato delle verifiche

Il codice JavaScript è stato provato con servizi simulati. Il file C non è stato compilato nell'ambiente in cui è stato modificato. Restano da verificare sull'orologio: Hue e Shelly veri, disposizione di chat e nome sensore sulle varie piattaforme (soprattutto rotonde).

Bridge Hue: rifiutava HTTP finché non sono state abilitate le connessioni non protette; dopo risponde correttamente.

## Problemi noti e prossimi passi

- [ ] `build/` è tracciata da git: `git rm -r --cached build`, poi commit.
- [ ] Se si riducono le voci selezionate, quelle in più restano sull'orologio fino al riavvio dell'app (`s_num_lights` non diminuisce).
- [ ] Il toggle su Home Assistant non controlla `response.ok`.
- [ ] Il limite di 20 voci è fisso in `s_lights` e `s_display_order`; oltre, vengono ignorate.
- [ ] Shelly con password non supportati.
- [ ] Il firmware Hue futuro potrebbe eliminare HTTP: in quel caso passare da Home Assistant.
- [ ] La scala del gauge è fissa: 0–100, oppure 0–4000 per i Watt e i valori sopra 100.
- [ ] Pulizia: risorse in `resources/` non dichiarate in `package.json`, `pebble-config.html`, `messageKeys: targetDate`.
- [ ] Manca il file `LICENSE` (il README indica MIT).

## Sicurezza

Il token di Home Assistant e la chiave Hue stanno solo nel `localStorage` del telefono. Non inserirli nei sorgenti o nel repository.
