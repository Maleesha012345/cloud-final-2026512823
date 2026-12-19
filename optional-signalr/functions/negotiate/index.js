// S05 - negotiate: gives the dashboard the SignalR URL + access token
module.exports = async function (context, req, connectionInfo) {
  context.res = { body: connectionInfo };
};
