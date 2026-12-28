"use strict";

/*
 * The only place where the page talks to a service over HTTP.
 *
 * Every request of the page goes through request() below. It:
 *   - adds the administrator token to every path under /v1/, in the header
 *     "Authorization: Bearer <token>"; the token is kept in the
 *     sessionStorage of the browser tab, so it stays after a reload and a
 *     new tab starts without it;
 *   - reads the reply as JSON when it can, and reads the error body of the
 *     API, {"error":{"code":"...","message":"..."}}, into reply.error;
 *   - writes down each request and its answer for the developer console,
 *     with a curl command that repeats it. The token never goes into that
 *     record: the curl command holds $EVC_ADMIN_TOKEN in its place;
 *   - notes whether the active service answered, so the page can say when
 *     the connection to it is lost and when it is back.
 *
 * The module also keeps the list of servers the page can talk to. For now
 * that is only the service that served the page; it is the active one.
 *
 * The screens learn about changes of the stations from the poll at the
 * end of this file: it asks GET /v1/stations again and again and gives
 * every answer to the screens that watch the stations.
 */

// =============================================================================
// Administrator token
// =============================================================================

// The key of the token in the sessionStorage of the tab.
const TOKEN_STORAGE_KEY = "evc.adminToken";

// The paths that need the administrator token start with this prefix.
const TOKEN_PATH_PREFIX = "/v1/";

// The name of the environment variable that a curl command of the console
// uses in place of the token.
const TOKEN_VARIABLE = "$EVC_ADMIN_TOKEN";

export function readToken()
{
  try
  {
    return sessionStorage.getItem(TOKEN_STORAGE_KEY) || "";
  }
  catch (error)
  {
    // Blocked storage means no token is remembered: the field starts empty.
    return "";
  }
}

export function storeToken(token)
{
  try
  {
    if (token === "")
    {
      sessionStorage.removeItem(TOKEN_STORAGE_KEY);
    }
    else
    {
      sessionStorage.setItem(TOKEN_STORAGE_KEY, token);
    }
  }
  catch (error)
  {
    // Blocked storage only means the token is not kept after a reload.
  }
}

// =============================================================================
// Servers
// =============================================================================

// The servers the page can talk to. The address of the own server is the
// address the page came from, so its requests use plain paths.
const servers = [
  {
    id: "own",
    address: window.location.origin,
    health: null,
  },
];

let activeServer = servers[0];

const serverListeners = [];

export function listServers()
{
  return servers;
}

export function isActiveServer(server)
{
  return server === activeServer;
}

// Calls listener() after the health of a server has changed.
export function onServersChange(listener)
{
  serverListeners.push(listener);
}

// Asks GET /health of the server and keeps the answer in server.health:
//   { checkedAt, ok, status, version, error }
// ok is true when the server answered 200 with "status":"ok".
export async function checkHealth(server = activeServer)
{
  const reply = await request("GET", "/health", undefined, server);
  const ok = reply.ok && reply.body !== null && reply.body.status === "ok";
  server.health = {
    checkedAt: new Date(),
    ok: ok,
    status: reply.status,
    version: ok && typeof reply.body.version === "string" ? reply.body.version : "",
    error: reply.error,
  };
  for (const listener of serverListeners)
  {
    listener(server);
  }
  return server.health;
}

// =============================================================================
// Connection: whether the active service answers
// =============================================================================

// A gateway in front of the service, a reverse proxy, answers with one of
// these statuses and a page of its own when it cannot reach the service.
// The service itself answers 503 too, but always with an API error body.
const GATEWAY_STATUSES = new Set([502, 503, 504]);

// Whether the last request to the active service got its answer. The page
// starts as connected, so nothing is shown before the first request.
let connected = true;

const connectionListeners = [];

export function isConnected()
{
  return connected;
}

// Calls listener(connected) when the active service stops answering and
// when it answers again.
export function onConnectionChange(listener)
{
  connectionListeners.push(listener);
}

// Notes the reply of a request to the active service. Any answer of the
// service counts, an error too: only no answer, or the page of a gateway
// that did not reach the service, means the connection is lost.
function noteConnection(reply)
{
  const gatewayPage = GATEWAY_STATUSES.has(reply.status) && reply.error.code === "unexpected_reply";
  const answered = reply.status !== 0 && !gatewayPage;
  if (answered === connected)
  {
    return;
  }
  connected = answered;
  for (const listener of connectionListeners)
  {
    listener(connected);
  }
}

// =============================================================================
// Traffic: the record of every request
// =============================================================================

// The console keeps the latest requests only, so a page left open for a
// long time does not grow without end.
const MAX_TRAFFIC_RECORDS = 200;

// A record is
//   { time, method, path, server, requestBody, status, responseBody, curl,
//     poll, repeats, firstTime }
// The requests of a poll come every few seconds. With the same method,
// path, server and status, they are folded into one record, so they do
// not push the other requests out of the list: the record holds the
// latest of them, repeats counts them and firstTime is the time of the
// first. A request folds into its record while only requests of the poll
// came after it, so two polls that take turns, such as the list of the
// stations and the log of one station, keep one record each. Another
// request, or another status, starts a new record.

const traffic = [];
const trafficListeners = [];

export function listTraffic()
{
  return traffic;
}

export function clearTraffic()
{
  traffic.length = 0;
  notifyTraffic(null);
}

// Calls listener(record, place) after each request. place is -1 for a
// new record, the newest of the list; for a folded one it is the place of
// the record it took, counted from the newest, which is 0. record is null
// when the list was cleared.
export function onTraffic(listener)
{
  trafficListeners.push(listener);
}

function notifyTraffic(record, place = -1)
{
  for (const listener of trafficListeners)
  {
    listener(record, place);
  }
}

// The index in the list of the record a request of the poll folds into,
// or -1 when it starts a record of its own. The newest records are looked
// through as long as they are of the poll; the first of the same method,
// path and server takes the request when its status is the same.
function foldTarget(record)
{
  if (!record.poll)
  {
    return -1;
  }
  for (let index = traffic.length - 1; index >= 0 && traffic[index].poll; index--)
  {
    const known = traffic[index];
    if (known.method === record.method && known.path === record.path && known.server === record.server)
    {
      return known.status === record.status ? index : -1;
    }
  }
  return -1;
}

function keepRecord(record)
{
  const index = foldTarget(record);
  if (index >= 0)
  {
    const known = traffic[index];
    record.repeats = known.repeats + 1;
    record.firstTime = known.firstTime;
    traffic[index] = record;
    notifyTraffic(record, traffic.length - 1 - index);
    return;
  }
  record.repeats = 1;
  record.firstTime = record.time;
  traffic.push(record);
  if (traffic.length > MAX_TRAFFIC_RECORDS)
  {
    traffic.shift();
  }
  notifyTraffic(record);
}

// Puts a value between single quotes for a POSIX shell: a single quote
// inside it ends the quotes, is written as \' and opens them again.
function shellQuote(value)
{
  return "'" + value.replace(/'/g, "'\\''") + "'";
}

// The curl command that repeats a request. The header of the token holds
// the shell variable, in double quotes so the shell puts its value there.
function curlCommand(method, url, withToken, bodyText)
{
  const parts = ["curl", "-s"];
  if (method !== "GET")
  {
    parts.push("-X", method);
  }
  if (withToken)
  {
    parts.push("-H", "\"Authorization: Bearer " + TOKEN_VARIABLE + "\"");
  }
  if (bodyText !== undefined)
  {
    parts.push("-H", shellQuote("Content-Type: application/json"));
    parts.push("--data-raw", shellQuote(bodyText));
  }
  parts.push(shellQuote(url));
  return parts.join(" ");
}

// =============================================================================
// Requests
// =============================================================================

// Sends one request and answers, without throwing:
//   { ok, status, body, text, error }
// status is the HTTP status, or 0 when the server did not answer. body is
// the reply as JSON, or null when it is not JSON. error is null on success
// and { code, message } otherwise: the error of the API body when there is
// one, else "network_error" or "unexpected_reply".
//
// options may hold:
//   poll       true for a request the page repeats by itself; the console
//              shows such requests in a row of their own
//   timeoutMs  how long to wait for the whole answer; without it the
//              request waits as long as the browser does
export async function request(method, path, payload, server = activeServer, options = {})
{
  const url = server.address + path;
  const withToken = path.startsWith(TOKEN_PATH_PREFIX);
  const bodyText = payload === undefined ? undefined : JSON.stringify(payload);

  const headers = { Accept: "application/json" };
  if (withToken)
  {
    const token = readToken();
    if (token !== "")
    {
      headers.Authorization = "Bearer " + token;
    }
  }
  if (bodyText !== undefined)
  {
    headers["Content-Type"] = "application/json";
  }

  const record = {
    time: new Date(),
    method: method,
    path: path,
    server: server.id,
    requestBody: bodyText === undefined ? "" : bodyText,
    status: 0,
    responseBody: "",
    curl: curlCommand(method, url, withToken, bodyText),
    poll: options.poll === true,
  };

  // The timeout ends the request through its signal; fetch then throws,
  // and the request counts as one without an answer.
  const timeoutMs = options.timeoutMs || 0;
  const controller = timeoutMs > 0 ? new AbortController() : null;
  const timer = controller !== null ? setTimeout(() => controller.abort(), timeoutMs) : 0;

  const reply = { ok: false, status: 0, body: null, text: "", error: null };
  try
  {
    const signal = controller !== null ? controller.signal : undefined;
    const response = await fetch(url, { method: method, headers: headers, body: bodyText, signal: signal });
    reply.status = response.status;
    reply.ok = response.ok;
    reply.text = await response.text();
    reply.body = parseJson(reply.text);
    if (!reply.ok)
    {
      reply.error = errorOf(reply.body, response.status);
    }
  }
  catch (error)
  {
    // Whatever was read before the end does not count: no answer came.
    const timedOut = controller !== null && controller.signal.aborted;
    const message = timedOut ? "No answer within " + timeoutMs + " ms." : String(error);
    Object.assign(reply, { ok: false, status: 0, body: null, text: "" });
    reply.error = { code: "network_error", message: message };
  }
  finally
  {
    clearTimeout(timer);
  }

  record.status = reply.status;
  record.responseBody = reply.text;
  keepRecord(record);
  if (server === activeServer)
  {
    noteConnection(reply);
  }
  return reply;
}

function parseJson(text)
{
  if (text === "")
  {
    return null;
  }
  try
  {
    return JSON.parse(text);
  }
  catch (error)
  {
    // A reply that is not JSON (a page file, a proxy page) has no body to
    // read; the text of it is still kept for the console.
    return null;
  }
}

// The error of a failed reply: { code, message } from the API body, or a
// code of the page when the body is not an API error.
function errorOf(body, status)
{
  const error = body !== null && typeof body === "object" ? body.error : undefined;
  if (error && typeof error.code === "string")
  {
    return {
      code: error.code,
      message: typeof error.message === "string" ? error.message : "",
    };
  }
  return { code: "unexpected_reply", message: "The server answered " + status + "." };
}

// =============================================================================
// Poll of the list of stations
// =============================================================================

// The page learns about the changes of the stations by asking for the list
// again: the next request goes this long after the answer to the previous
// one, so a slow service never gets two requests of the poll at once.
export const STATIONS_POLL_INTERVAL_MS = 2000;

// A request of the poll that has no whole answer after this long counts as
// one without an answer, so a service that hangs is shown as lost too.
const STATIONS_POLL_TIMEOUT_MS = 5000;

const STATIONS_PATH = "/v1/stations";

// The screens that watch the stations: each gets every answer of the poll.
const stationListeners = [];

// The timer of the next request, 0 when none waits; whether a request
// runs now; whether another one was asked for while it ran.
let pollTimer = 0;
let pollRunning = false;
let pollAgain = false;
let pollSetUp = false;

// Calls listener(reply) with every answer of GET /v1/stations of the
// poll, as request() gives it, and asks for the list at once. The poll
// runs while at least one listener watches; the function answers another
// function that stops the watch.
//
// While the tab of the page is in the background the poll waits, and
// once the tab is seen again the list is asked for at once.
export function watchStations(listener)
{
  stationListeners.push(listener);
  if (!pollSetUp)
  {
    pollSetUp = true;
    document.addEventListener("visibilitychange", onVisibilityChange);
  }
  pollStationsNow();

  return () =>
  {
    const index = stationListeners.indexOf(listener);
    if (index >= 0)
    {
      stationListeners.splice(index, 1);
    }
    if (stationListeners.length === 0)
    {
      stopPollTimer();
    }
  };
}

// Asks for the list now, without waiting for the timer: after a start or
// a stop of a station, or a new token. While a request of the poll runs,
// the next one goes as soon as it has its answer.
export function pollStationsNow()
{
  if (stationListeners.length === 0)
  {
    return;
  }
  if (pollRunning)
  {
    pollAgain = true;
    return;
  }
  stopPollTimer();
  pollStations();
}

function stopPollTimer()
{
  clearTimeout(pollTimer);
  pollTimer = 0;
}

async function pollStations()
{
  pollRunning = true;
  pollAgain = false;
  const reply = await request("GET", STATIONS_PATH, undefined, activeServer,
                              { poll: true, timeoutMs: STATIONS_POLL_TIMEOUT_MS });
  pollRunning = false;

  for (const listener of [...stationListeners])
  {
    try
    {
      listener(reply);
    }
    catch (error)
    {
      // A screen that fails on one answer must not end the poll for all.
      console.error(error);
    }
  }
  scheduleNextPoll();
}

// The next request: at once when one was asked for meanwhile, else after
// the interval; none while nobody watches or the tab is in the background.
function scheduleNextPoll()
{
  if (stationListeners.length === 0 || document.hidden)
  {
    return;
  }
  if (pollAgain)
  {
    pollStations();
    return;
  }
  pollTimer = setTimeout(() =>
  {
    pollTimer = 0;
    pollStations();
  }, STATIONS_POLL_INTERVAL_MS);
}

function onVisibilityChange()
{
  if (document.hidden)
  {
    stopPollTimer();
    return;
  }
  pollStationsNow();
}
