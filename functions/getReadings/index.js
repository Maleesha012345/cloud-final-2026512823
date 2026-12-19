// S05 Baby Nursery - getReadings
// HTTP GET -> returns the 20 newest readings from Cosmos DB (newest first) as JSON
module.exports = async function (context, req) {
  const readings = context.bindings.readings || [];   // filled by the Cosmos DB input binding
  context.log(`getReadings: returning ${readings.length} reading(s).`);

  context.res = {
    status: 200,
    headers: { "Content-Type": "application/json" },
    body: readings
  };
};
