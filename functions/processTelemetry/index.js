// S05 Baby Nursery - processTelemetry
// IoT Hub (built-in events endpoint) -> calculate discomfortIndex + status -> Cosmos DB + SignalR (live dashboard)
const crypto = require("crypto");

// Card S05: discomfortIndex = 0.81*T + 0.01*RH*(0.99*T - 14.3) + 46.3, rounded to 2 decimals
function calcDiscomfortIndex(T, RH) {
  const di = 0.81 * T + 0.01 * RH * (0.99 * T - 14.3) + 46.3;
  return Math.round((di + Number.EPSILON) * 100) / 100;
}

// Card S05 status bands (use the ROUNDED value)
function getStatus(di) {
  if (di < 68) return "COMFORTABLE";
  if (di < 75) return "SLIGHTLY UNCOMFORTABLE";
  if (di < 80) return "UNCOMFORTABLE";
  return "VERY UNCOMFORTABLE";
}

module.exports = async function (context, IoTHubMessages) {
  context.log("S05 processTelemetry function started.");

  const messages = Array.isArray(IoTHubMessages) ? IoTHubMessages : [IoTHubMessages];
  const enqueuedTimes = context.bindingData.enqueuedTimeUtcArray || [];
  const documents = [];

  for (let index = 0; index < messages.length; index++) {
    try {
      let data = messages[index];
      if (Buffer.isBuffer(data)) data = data.toString("utf8");
      if (typeof data === "string") data = JSON.parse(data);

      const T = Number(data.temperature);
      const RH = Number(data.humidity);
      if (!Number.isFinite(T) || !Number.isFinite(RH)) {
        context.log.warn("Skipping message without valid temperature/humidity:", JSON.stringify(data));
        continue;
      }

      const discomfortIndex = calcDiscomfortIndex(T, RH);
      const status = getStatus(discomfortIndex);

      const doc = {
        id: crypto.randomUUID(),          // Cosmos DB needs a unique "id" in every document
        deviceId: data.deviceId,
        scenario: data.scenario,
        temperature: T,
        humidity: RH,
        discomfortIndex: discomfortIndex,
        status: status,
        timestamp: enqueuedTimes[index] || new Date().toISOString()
      };
      documents.push(doc);
      context.log(`Reading: T=${T} RH=${RH} -> discomfortIndex=${discomfortIndex} (${status})`);
    } catch (err) {
      context.log.error("Could not process message " + index + ": " + err.message);
    }
  }

  context.bindings.outputDocuments = documents;   // Cosmos DB output binding
  context.log(`Saved ${documents.length} document(s) to Cosmos DB.`);

  // SignalR output binding: push each new reading (with discomfortIndex + status) to the dashboard
  context.bindings.signalRMessages = documents.map(doc => ({
    target: "newReading",
    arguments: [doc]
  }));
};

module.exports.calcDiscomfortIndex = calcDiscomfortIndex;
module.exports.getStatus = getStatus;
