// S05 - Extension C3: History API
// GET /api/getHistory?from=2026-12-19T00:00:00&to=2026-12-20T23:59:59
// The Cosmos DB input binding runs the query with {from} and {to} taken from the URL.
// Timestamps are stored as UTC text "YYYY-MM-DDTHH:mm:ss.sss", so text comparison = time comparison.
module.exports = async function (context, req) {
  const readings = context.bindings.history || [];
  context.log(`getHistory from=${req.query.from} to=${req.query.to} -> ${readings.length} reading(s)`);
  context.res = {
    status: 200,
    headers: { "Content-Type": "application/json" },
    body: readings
  };
};
