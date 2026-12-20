# Progress notes

## 17 Dec 2026
- Part 1 done: both test vectors pass in Cosmos (22/50 -> 67.86 COMFORTABLE, 28/70 -> 78.37 UNCOMFORTABLE).
- Blob route was dropping messages since 13 Dec (metric "telemetry messages dropped"). Fixed with
  IoT Hub -> Message routing -> Endpoints -> s05-storage-endpoint -> Synchronize keys (primary).
- Device primary key regenerated again (was visible in a screenshot).
- IoT Hub tag scenario changed to S05.
- getReadings HTTP function created (anonymous, GET), returns 20 newest readings, newest first.
  URL: https://func-s05-2026512823-gdhzbybtcuf5fwdq.koreacentral-01.azurewebsites.net/api/getReadings
- Evidence taken: 02 IoT Hub messages, 03 blob raw telemetry, 04 Cosmos test1+test2, 05 Function logs, 06 API JSON.
- CORS on func-s05-2026512823: Allowed Origins = * (portal.azure.com entry removed, as the portal instructs).
- NEXT (18 Dec): dashboard (status colours + per-status counters), then SignalR, Event Grid + Logic App email,
  silent-device alert, budget, tags on all resources, extension, GitHub repo, README, video.
- Dashboard (dashboard/index.html) tested with real API: latest reading, status colours, per-status counters, last 20 rows.
- Budget budget-s05-2026512823 on rg-cloud-final-s05-2026512823: $10 monthly, Actual 80% email alert.
- Silent-device alert alert-s05-silent-device on iot-s05-2026512823: metric d2c.telemetry.ingress.success,
  Total < 1, check every 5 min, lookback 5 min (portal offers no 10-min window: 1/5/15/30 only),
  so the alert fires 5-10 min after the device goes silent. Severity 2. Action group ag-s05-2026512823 (email).
- Action group email verified (Azure Monitor verification OTP done).
- TODO 18 Dec: tags on all resources (course=cloud-final, scenario=S05), screenshot of silent alert email,
  dashboard screenshot with counters > 0, then SignalR, Event Grid + Logic App, extension, GitHub, README, video.
- Session 18 Dec: 6 pm - 10 pm (4 h). Plan: check tags, silent-alert email, Event Grid + Logic App, SignalR, extension.
- Tags verified on cosmos-s05-2026512823 (course=cloud-final, scenario=S05). TODO: also tag the resource group itself; screenshot 09b alert rule list.

## 18 Dec 2026 (morning, 10 min)
- Logic App logic-s05-2026512823 (Consumption/multi-tenant, Korea Central, Stateful, tags course/scenario) created
  (user clicked Create; deployment completion not yet confirmed).
- NEXT (6 pm): confirm deployment; build HTTP trigger + Gmail send; IoT Hub Event Grid subscription with filters
  data.body.temperature > 26 AND data.body.humidity > 60; silent-alert email test; SignalR; extension.

## 18 Dec 2026 (12:18-12:30)
- Logic App logic-s05-2026512823 really created now (deployment complete 12:22). Designer trigger add was flaky.
- NEXT: paste logicapp/step1-trigger.json in Code view (HTTP trigger + Event Grid validation reply + Reply_OK), Save.
  Then add Gmail "Send email (V2)" in the else branch before Reply_OK, subject expression
  [S05] Nursery ALERT: <temperature> C, <humidity> %. Then IoT Hub Events -> Event Subscription (Web Hook = trigger URL,
  Device Telemetry, advanced filters NumberGreaterThan data.body.temperature 26 and data.body.humidity 60).

## 18 Dec (late) – stopped 11:31 PM
- Logic App final code pasted + saved (Gmail in else branch after Reply_OK).
- Trigger URL copied to Notepad (secret – never in chat/GitHub).
- Event subscription evs-s05-alert (system topic egt-s05-2026512823, Device Telemetry,
  Web Hook, filters temp>26 AND humidity>60) FAILED: Microsoft.EventGrid not registered.
- NEXT: Subscriptions -> Resource providers -> Microsoft.EventGrid -> Register, then redo the
  event subscription form, then test Wokwi 28/70 -> alert email screenshot.

## 19 Dec
- Microsoft.EventGrid registered. Event subscription evs-s05-alert created (Succeeded).
- TEST PASSED 8:38 PM: Wokwi 28/70 -> email "[S05] Nursery ALERT: 28 C, 70 %" received.
  Evidence: 10-event-subscription.png, 11-alert-email.png
- ROOT CAUSE of "no Cosmos data since 18 Dec": IoT Hub "Connect using shared access policies" was DENY
  (disableLocalAuth=true) -> Function's Event Hub trigger got InvalidSignature, listener unable to start.
  Fix: Shared access policies -> Allow, app setting rebuilt from service policy via Cloud Shell, restart.
  Backlog processed; readings from 19 Dec now in Cosmos (12:20 AM 20 Dec).
- 1 AM 20 Dec: GitHub repo github.com/Maleesha012345/cloud-final-2026512823 created; all files + README + .gitignore uploaded.
- MORNING TODO: silent-alert email screenshot, blur + upload screenshots to docs/evidence, demo video (<=5 min),
  optional SignalR (optional-signalr/) + extension, regenerate device key after grading.
