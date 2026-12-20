# Deploy SignalR + extension C3 (tonight)
1. Cloud Shell: create SignalR (Free, Serverless, tags) and set AzureSignalRConnectionString app setting.
2. Portal: create function `negotiate` (HTTP) -> paste function.json + index.js
3. Portal: create function `getHistory` (HTTP) -> paste function.json + index.js
4. Portal: processTelemetry -> paste new function.json + index.js (SignalR output)
5. Open dashboard/index.html -> "SignalR: LIVE", chart shows data
6. Upload functions/, dashboard/, README.md to GitHub
