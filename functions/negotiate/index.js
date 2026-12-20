// S05 - negotiate: the dashboard calls this first and gets the SignalR URL + access token
module.exports = async function (context, req, connectionInfo) {
  context.res = { body: connectionInfo };
};
