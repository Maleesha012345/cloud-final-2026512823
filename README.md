# SenseCloud Scenario Deployment – S05 Baby Nursery

**Student:** Hangamuwe Nayakage Maleesha Mahanama (2026512823) – Global IT Engineering, Kyungsung University
**Course:** Cloud Computing – Final Project · **Card:** S05 Baby Nursery · **Region:** Korea Central

> Note: the Azure resources run in another student's *Azure for Students* subscription, used with the professor's permission.

## 1. What it does
A simulated ESP32-S3 + DHT22 in a baby nursery sends temperature and humidity every 30 s to Azure.
The cloud calculates the **discomfort index**, stores every reading, shows it **live** on a web dashboard
(Azure SignalR), draws a history chart (extension C3), emails an alert when the room is too hot **and** humid,
and warns when the device goes silent.

**Demo video (≤ 5 min):** https://drive.google.com/file/d/1FvTNMRVhcN9uI7a2y_-UGQm4T84Slqwi/view?usp=drive_link

## 2. Architecture
```
Wokwi ESP32-S3 + DHT22 ──MQTT/TLS (SAS token)──► IoT Hub (F1) iot-s05-2026512823
                                                   │ route s05-storage-route ──► Blob "raw-telemetry" (raw JSON archive)
                                                   │ route s05-events-route  ──► built-in events ──► Function processTelemetry
                                                   │                                         ├─► Cosmos DB NurseryDB/Readings
                                                   │                                         └─► Azure SignalR (hub "nursery") ──► dashboard (live push)
                                                   │ RouteToEventGrid ──► Event Grid (filter T>26 AND RH>60) ──► Logic App ──► Gmail
                                                   └─ metric d2c.telemetry.ingress.success ──► Azure Monitor alert (silent device) ──► email
Browser dashboard ── 1. GET getReadings (last 20, on page load) ◄── Cosmos DB
                  ── 2. POST negotiate ──► SignalR URL + token, then live "newReading" messages
                  ── 3. GET getHistory?from=..&to=.. ◄── Cosmos DB range query (extension C3 chart)
```

| Resource | Type | Tier / plan | Region | Tags |
|---|---|---|---|---|
| rg-cloud-final-s05-2026512823 | Resource group | – | Korea Central | course=cloud-final, scenario=S05 |
| iot-s05-2026512823 (device `s05-2026512823`) | IoT Hub | Free F1 | Korea Central | course=cloud-final, scenario=S05 |
| s05storage2026512823 (container `raw-telemetry`) | Storage account | Standard LRS | Korea Central | course=cloud-final, scenario=S05 |
| func-s05-2026512823 | Function App (Node, Windows) | Consumption Y1 | Korea Central | course=cloud-final, scenario=S05 |
| cosmos-s05-2026512823 (NurseryDB / Readings, `/scenario`) | Azure Cosmos DB (NoSQL) | Free tier | Korea Central | course=cloud-final, scenario=S05 |
| sig-s05-2026512823 (hub `nursery`) | Azure SignalR Service | Free F1, Serverless | Korea Central | course=cloud-final, scenario=S05 |
| egt-s05-2026512823 / evs-s05-alert | Event Grid system topic / subscription | Basic (pay per operation) | Korea Central | course=cloud-final, scenario=S05 |
| logic-s05-2026512823 (+ API connection `gmail`) | Logic App | Consumption | Korea Central | course=cloud-final, scenario=S05 |
| alert-s05-silent-device / ag-s05-2026512823 | Metric alert / Action group | – | Global | course=cloud-final, scenario=S05 |
| Application Insights for func-s05-2026512823 | Application Insights | Pay as you go | Korea Central | course=cloud-final, scenario=S05 |
| budget-s05-2026512823 | Cost Management budget | $10 / month, 80 % email | – | – |

All resources are tagged `course = cloud-final`, `scenario = S05`.

## 3. Card S05 logic
```
discomfortIndex = 0.81*T + 0.01*RH*(0.99*T - 14.3) + 46.3   (rounded to 2 decimals)
< 68 COMFORTABLE · < 75 SLIGHTLY UNCOMFORTABLE · < 80 UNCOMFORTABLE · else VERY UNCOMFORTABLE
```
| Test | T (°C) | RH (%) | discomfortIndex | Status | Email alert |
|---|---|---|---|---|---|
| 1 | 22 | 50 | 67.86 | COMFORTABLE | no |
| 2 | 28 | 70 | 78.37 | UNCOMFORTABLE | **yes** (T>26 and RH>60) |
| 3 | 24 | 40 | 69.52 | SLIGHTLY UNCOMFORTABLE | no |

All three were verified in Cosmos DB.

## 4. Repository layout
| Folder | Content |
|---|---|
| `firmware/` | `sketch.ino`, `diagram.json`, `libraries.txt`, `secrets.example.h`, Wokwi link |
| `functions/processTelemetry/` | Event Hub trigger → discomfort index + status → Cosmos DB output binding |
| `functions/getReadings/` | HTTP GET API, Cosmos DB input binding (last 20 readings) |
| `functions/negotiate/` | SignalR negotiate endpoint (`signalRConnectionInfo` input binding) |
| `functions/getHistory/` | Extension C3: HTTP GET history API with a Cosmos DB range query |
| `dashboard/index.html` | Dashboard: loads recent readings, then live updates via SignalR; coloured status badge; widget (counters per status since the page was opened); table of last 20; history chart |
| `logicapp/logic-s05-alert.json` | Logic App definition: Event Grid validation handshake + Gmail "Send email (V2)" |
| `docs/` | Progress notes and `evidence/` screenshots |

Wokwi project: https://wokwi.com/projects/483559517517587457

## 5. Key design decisions
* **The device only sends raw values** (`deviceId, scenario, temperature, humidity`). The calculation is done in the cloud, so the formula can change without re-flashing devices.
* **Content type in the MQTT topic** (`$.ct=application%2Fjson&$.ce=utf-8`) – without it IoT Hub treats the body as binary and Event Grid cannot filter on `data.body.temperature`.
* **The device makes its own SAS token** (HMAC-SHA256 of the resource URI with the device key), valid 7 days, so it never needs a hard-coded token.
* **Alert filtering in Event Grid** (two `NumberGreaterThan` advanced filters) – the Logic App only runs for real alerts, which keeps cost and email noise low.
* **Raw archive in Blob storage** (JSON, 60 s batches) independent of the Function – data is kept even if processing fails.
* **Silent-device alert:** the portal offers look-back windows of 1/5/15/30 min only (not 10). I used *check every 5 min, look-back 5 min, Total < 1*, so the alert fires 5–10 minutes after the last message – this matches the 10-minute requirement as closely as the portal allows.
* **Dashboard widget counters** count only readings that arrive *after* the page was opened (each SignalR `newReading` message adds 1 to its status), as required by the card.

## 6. Live dashboard (Azure SignalR)
1. On page load the dashboard calls `getReadings` once and shows the latest 20 readings.
2. It then calls `/api/negotiate`; the `signalRConnectionInfo` binding returns the SignalR Service URL and an access token.
3. `processTelemetry` has a **SignalR output binding**: for every reading it sends a `newReading` message (hub `nursery`) that contains the full document, **including `discomfortIndex` and `status`**.
4. The page updates the big numbers, the status colour, the table and the **widget counters** the moment the message arrives – no polling.

SignalR Service runs in **Serverless** mode (Free F1), which is the mode required for Azure Functions bindings.

## 7. Extension – C3 History API and chart
**What it does:** the user picks a *From* and *To* time on the dashboard and gets a line chart of the discomfort index for that range.

**How it works:**
* New HTTP Function `getHistory?from=...&to=...` (anonymous GET).
* Its Cosmos DB **input binding** runs
  `SELECT c.timestamp, c.temperature, c.humidity, c.discomfortIndex, c.status FROM c WHERE c.timestamp >= {from} AND c.timestamp <= {to} ORDER BY c.timestamp ASC`
  – `{from}` and `{to}` are filled from the query string by the binding, so no SDK code is needed.
* Timestamps are stored as UTC text `YYYY-MM-DDTHH:mm:ss.sss`, so a text comparison is also a time comparison. The dashboard converts the user's local (Korean) time to UTC before calling the API, and back to local time on the chart axis.
* The dashboard draws the chart with Chart.js. Default range: the last 24 hours.

**Why I chose it:** for a nursery the trend matters more than one value – parents and staff want to see *when* the room became uncomfortable (e.g. every afternoon). It reuses the existing Cosmos DB container and Function App, so it adds **no new cost** and fits the free-tier 1000 RU/s limit (one range query per click).

## 8. Security
* No keys in the repository: `secrets.h`, `local.settings.json`, `.env` and `node_modules/` are in `.gitignore`; only `secrets.example.h` with a placeholder is committed.
* The Wokwi public project also only contains the placeholder; the real device key is pasted before each run and never saved.
* Device keys that were exposed during development (screenshots) were **regenerated**.
* Connection strings live only in Function App settings (`COSMOS_CONNECTION`, `iot-s05-2026512823_events_IOTHUB`).
* The Logic App trigger URL (contains a `sig`) is not published; the email address in the repo copy is a placeholder.
* `getReadings` is anonymous **read-only** and returns only non-sensitive fields; CORS is open (`*`) for the local dashboard file.
* Budget alert at 80 % of $10.

## 9. Problems I solved (troubleshooting log)
1. **Cosmos DB 400 error** – documents had no `id` → added `crypto.randomUUID()`.
2. **Blob archive stopped** – metrics showed all storage deliveries *dropped*; the endpoint key was outdated → *Synchronize keys* on the storage endpoint.
3. **Event Grid subscription failed** – `Microsoft.EventGrid` resource provider was not registered → registered it in the subscription.
4. **Gmail connector 403 "insufficient scopes"** – re-signed in and granted all requested Google permissions.
5. **No new readings in Cosmos (but email alerts worked)** – Function Log stream showed `InvalidSignature … listener for processTelemetry was unable to start`. Root cause: the IoT Hub setting *Connect using shared access policies* was **Deny** (`disableLocalAuth = true`), so the Function's Event Hub connection string was rejected, while device SAS and Event Grid still worked. Fixed by setting it to **Allow**, rebuilding the app setting from the `service` policy with Cloud Shell and restarting the Function App – the waiting messages (IoT Hub keeps them 1 day) were then processed.

6. **Alert emails for normal readings (22 °C / 50 %)** – after re-creating the Event Grid subscription the advanced filters were missing, so every reading triggered the Logic App. Re-added `data.body.temperature > 26` and `data.body.humidity > 60` on *evs-s05-alert* → only hot-and-humid readings send email.

## 10. Cost
Free/low tiers only: IoT Hub F1, SignalR Free F1, Functions Consumption, Cosmos DB (low RU), Logic App Consumption, Event Grid (first 100k ops free). Budget alert guards the subscription.

## 11. How to run
1. Open the Wokwi link, paste the device primary key into `secrets.h` (do **not** save), press Play.
2. Open `dashboard/index.html` in a browser – it loads recent readings, shows **SignalR: LIVE**, and updates on every new reading. Pick a range and click **Show chart** for the history.
3. Set the DHT22 to 28 °C / 70 % → an email "[S05] Nursery ALERT: 28 C, 70 %" arrives.
4. Stop the simulation → after 5–10 minutes the silent-device alert email arrives.
