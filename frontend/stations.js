"use strict";

/*
 * The stations of the administrator screen: the form "Start a station"
 * and the table of the stations.
 *
 * The form sends POST /v1/stations with the name, the profile chosen from
 * the titles of GET /v1/station-profiles, and the place:
 *
 *   {"name":"station-01","profile":"ac-22-type2",
 *    "location":{"latitude":50.4501,"longitude":30.5234,"address":"..."}}
 *
 * Its hints repeat the rules of the fields, and the length of the name and
 * the address is counted in characters, but the service decides: the page
 * sends what was typed, and shows the error of the reply by its code.
 *
 * The map of the form, drawn by map.js, gives the place: a click on it,
 * or a drag of its pin, fills the latitude and the longitude, and a point
 * typed into the two fields moves the pin. The fields stay the source of
 * the request, so the form works without the map too. The map also shows
 * every station of the table as a mark with its name and state.
 *
 * The table comes from GET /v1/stations, through service.js like every
 * request of the page:
 *
 *   {"stations":[{"id":"st-7f3a","name":"station-01","profile":"ac-22-type2",
 *     "location":{"latitude":50.4501,"longitude":30.5234,"address":"..."},
 *     "state":"online","last_heartbeat_at":"2026-12-20T10:25:00Z",
 *     "connectors":[{"id":1,"type":"type2","state":"available",...}]}]}
 *
 * Each row shows the name, the profile, the state of the station, every
 * connector with its type and state, the time of the last heartbeat and
 * the place, and a button "Stop", which sends DELETE /v1/stations/{id}
 * after a confirmation.
 *
 * The table follows the poll of service.js, which asks for the list every
 * 2 seconds while the tab is seen; there is no button to ask for it. Each
 * answer changes only the cells whose part of a station changed: a new
 * station adds its row, a station gone takes its row away, and the rest
 * of the table keeps its elements, so the cursor, a selected text and
 * what is typed in the form stay where they are. A list read without an
 * error changes nothing in the line of the notice,
 * so a screen reader does not read it out every 2 seconds. An error of the
 * poll is shown there once, and goes away with the first good answer;
 * while the service does not answer, the band at the top of the page says
 * so, and the table keeps what it showed.
 *
 * Every text from the service (a name, an address, a message) is put on
 * the page as text, never as HTML. A reply 401 means the token of the top
 * bar is missing or wrong: the screen says so and puts the cursor into
 * the token field, and the table keeps what it showed. Once a new token is
 * typed, the list is read again. The poll moves the cursor only when the
 * 401 is new and the cursor is in no other field, so it never takes the
 * cursor away from what is being typed.
 */

import { errorText, t } from "./i18n.js";
import { removeMap, showMap, showPickedPoint, showPlaces } from "./map.js";
import { STATIONS_POLL_INTERVAL_MS, isConnected, pollStationsNow, request, watchStations }
  from "./service.js";
import { StationTable, connectorsCell, heartbeatCell, stateClass } from "./stationTable.js";
import { characterCount, clearElement, createElement } from "./ui.js";

// The stations of the last answer of GET /v1/stations, or null while the
// list has not been read.
let stations = null;

// The line of the notice, which changes with the actions.
let notice = null;

// =============================================================================
// Notice: the line that says what the last action did
// =============================================================================

function showNotice(text, kind = "muted")
{
  notice.textContent = text;
  notice.className = "stations__notice " + kind;
}

// Marks the token field of the top bar, where the administrator types the
// token, and puts the cursor there when moveCursor is true.
function askForToken(moveCursor)
{
  const tokenField = document.getElementById("token");
  tokenField.classList.add("needs-attention");
  if (moveCursor)
  {
    tokenField.focus();
  }
}

// Shows the error of a reply to an action of the administrator. A 401
// also leads to the token field.
function showError(reply)
{
  showNotice(errorText(reply.error), "error");
  if (reply.status === 401)
  {
    askForToken(true);
  }
}

// =============================================================================
// Stop
// =============================================================================

// The button "Stop" of a row. It asks first, then sends
// DELETE /v1/stations/{id}; the reply 202 comes at once and the row shows
// the station "stopping" until the poll finds it gone. The button is off
// while the request runs and for a station that is stopping already.
function stopButton(station)
{
  const button = createElement("button", { text: t("stop.button"), attributes: { type: "button" } });
  button.disabled = station.state === "stopping";
  button.addEventListener("click", () => stopStation(station, button));
  return button;
}

async function stopStation(station, button)
{
  if (button.disabled || !window.confirm(t("stop.confirm", { name: station.name })))
  {
    return;
  }
  button.disabled = true;
  const reply = await request("DELETE", "/v1/stations/" + encodeURIComponent(station.id));
  if (!reply.ok)
  {
    button.disabled = false;
    showError(reply);
    if (reply.error.code === "station_not_found")
    {
      // The station has left the list already: the table drops its row.
      pollStationsNow();
    }
    return;
  }
  // The list may have been read again meanwhile: the state goes into the
  // station of the current list, and its row shows it at once.
  const state = reply.body !== null && typeof reply.body.state === "string" ? reply.body.state : "stopping";
  for (const current of stations || [])
  {
    if (current.id === station.id)
    {
      current.state = state;
    }
  }
  showStations();
  showNotice(t("stop.accepted", { name: station.name }), "ok");
}

// =============================================================================
// Table of stations
// =============================================================================

// The point of the station and, under it, its address when it has one.
function placeCell(location)
{
  const cell = createElement("td");
  if (location)
  {
    cell.append(createElement("div", { text: location.latitude + ", " + location.longitude }));
    if (typeof location.address === "string" && location.address !== "")
    {
      cell.append(createElement("div", { className: "muted", text: location.address }));
    }
  }
  return cell;
}

// The columns of the table, in order: the key of the heading, the part of
// a station the cell shows, and how the cell is made from the station. A
// cell is made again only when its part has changed.
const COLUMNS = [
  {
    header: "name",
    part: (station) => [station.name, station.id],
    cell: (station) => createElement("td", { text: station.name, attributes: { title: station.id } }),
  },
  {
    header: "profile",
    part: (station) => station.profile,
    cell: (station) => createElement("td", { text: station.profile }),
  },
  {
    header: "state",
    part: (station) => station.state,
    cell: (station) => createElement("td", {}, [
      createElement("span", { className: stateClass(station.state), text: station.state }),
    ]),
  },
  {
    header: "connectors",
    part: (station) => station.connectors,
    cell: (station) => connectorsCell(station.connectors),
  },
  {
    header: "heartbeat",
    part: (station) => station.last_heartbeat_at,
    cell: (station) => heartbeatCell(station.last_heartbeat_at),
  },
  {
    header: "place",
    part: (station) => station.location,
    cell: (station) => placeCell(station.location),
  },
  {
    // The button is off for a station that is stopping, so it follows the
    // state.
    header: "actions",
    part: (station) => station.state,
    cell: (station) => createElement("td", {}, [stopButton(station)]),
  },
];

// The table of the stations, made with the screen.
let table = null;

// The places last shown on the map, as JSON text.
let shownPlaces = "";

// The stations as places of the map: each at its point, with its name and
// its state in the colour of the state.
function showStationsOnMap()
{
  const places = [];
  for (const station of stations || [])
  {
    if (station.location)
    {
      places.push({
        latitude: station.location.latitude,
        longitude: station.location.longitude,
        title: station.name,
        detail: station.state,
        kind: stateClass(station.state),
      });
    }
  }
  // The marks are drawn again only when a place changed, so a label being
  // read on the map does not blink every 2 seconds.
  const text = JSON.stringify(places);
  if (text !== shownPlaces)
  {
    shownPlaces = text;
    showPlaces(places);
  }
}

// Shows the stations in the table and on the map.
function showStations()
{
  showStationsOnMap();
  if (stations === null)
  {
    table.showPlaceholder(t("stations.notRead"));
    return;
  }
  table.show(stations, t("stations.empty"));
}

// The text of the error of the poll that the notice shows, "" when it
// shows none, and the status of the last answer of the poll.
let pollErrorText = "";
let lastPollStatus = 0;

// Whether the cursor is in a field of the page: the poll then leaves it
// where it is.
function cursorInField()
{
  const element = document.activeElement;
  return element !== null && ["INPUT", "SELECT", "TEXTAREA"].includes(element.tagName);
}

// Shows the error of an answer of the poll. The same text is not written
// again, so it is read out once; the band of the page tells that the
// service does not answer, so that error is not repeated here.
function showPollError(reply)
{
  if (!isConnected())
  {
    return;
  }
  const error = reply.ok ? { code: "unexpected_reply", message: "" } : reply.error;
  const text = errorText(error);
  if (notice.textContent !== text)
  {
    showNotice(text, "error");
  }
  pollErrorText = text;
  if (reply.status === 401)
  {
    askForToken(lastPollStatus !== 401 && !cursorInField());
  }
}

// Takes the error of the poll away from the notice once the list is read;
// a notice of an action written meanwhile stays.
function clearPollError()
{
  if (pollErrorText !== "" && notice.textContent === pollErrorText)
  {
    showNotice("");
  }
  pollErrorText = "";
}

// Takes an answer of the poll of GET /v1/stations: shows the list, or the
// error, and reads the profiles once the service gives the list, in case
// they could not be read before.
function takeStations(reply)
{
  const listRead = reply.ok && reply.body !== null && Array.isArray(reply.body.stations);
  if (!listRead)
  {
    showPollError(reply);
    lastPollStatus = reply.status;
    return;
  }
  lastPollStatus = reply.status;
  clearPollError();
  stations = reply.body.stations;
  showStations();
  document.getElementById("token").classList.remove("needs-attention");
  if (!profilesRead)
  {
    readProfiles();
  }
}

// =============================================================================
// Form "Start a station"
// =============================================================================

// The rules of the fields, as the service checks them. The page shows them
// as hints and counts the length in characters, but sends what was typed:
// the service decides.
const NAME_LIMIT = 32;
const ADDRESS_LIMIT = 200;

// The profile the service takes when a request names none.
const DEFAULT_PROFILE = "ac-22-type2";

// The protocol a station can be started with now.
const STARTABLE_PROTOCOL = "ocpp1.6";

let startButton = null;
let profileField = null;
let profilesRead = false;
let profilesReading = false;

// The text fields of the form, { name, latitude, longitude, address }, each
// as made by textField(), and the element of its map.
let startFields = null;
let mapElement = null;

// A text field with its label and a hint under it:
//   { input, label, updateCounter }
// counterLimit, when it is given, adds the count of the characters typed
// and the limit after the hint; updateCounter() shows it again after the
// value was changed by the page.
function textField(id, labelKey, hintKey, counterLimit = 0)
{
  const input = createElement("input", { attributes: { id: id, type: "text", autocomplete: "off" } });
  const hint = createElement("span", { className: "muted", text: t(hintKey) });
  const parts = [createElement("span", { text: t(labelKey) }), input, hint];
  let update = () => {};

  if (counterLimit > 0)
  {
    const counter = createElement("span", { className: "muted" });
    update = () =>
    {
      const count = characterCount(input.value.trim());
      counter.textContent = t("start.length", { count: count, limit: counterLimit });
      counter.className = count > counterLimit ? "error" : "muted";
    };
    input.addEventListener("input", update);
    update();
    parts.push(counter);
  }
  return { input: input, label: createElement("label", { className: "start__field" }, parts), updateCounter: update };
}

// A latitude or a longitude as a JSON number. A text that is not a number
// is sent as text, so the service answers which field breaks its rule; a
// decimal comma is read as a point.
function coordinateValue(text)
{
  const trimmed = text.trim().replace(",", ".");
  return /^[-+]?(\d+\.?\d*|\.\d+)$/.test(trimmed) ? Number(trimmed) : trimmed;
}

// The body of POST /v1/stations from the fields of the form. An empty
// latitude or longitude is left out, and the service says it is required.
function startRequestBody(fields)
{
  const location = {};
  for (const name of ["latitude", "longitude"])
  {
    const text = fields[name].input.value;
    if (text.trim() !== "")
    {
      location[name] = coordinateValue(text);
    }
  }
  const address = fields.address.input.value.trim();
  if (address !== "")
  {
    location.address = address;
  }
  return { name: fields.name.input.value.trim(), profile: profileField.value, location: location };
}

// Reads the profiles into the list of the form: the title of each, and a
// note on the profiles whose protocol the service does not speak yet. The
// button "Start" is on only once the profiles are read, so a station is
// never started with a profile the administrator did not choose.
async function readProfiles()
{
  if (profilesReading)
  {
    return;
  }
  profilesReading = true;
  const reply = await request("GET", "/v1/station-profiles");
  profilesReading = false;
  if (!reply.ok || reply.body === null || !Array.isArray(reply.body.profiles))
  {
    showError(reply.ok ? { status: reply.status, error: { code: "unexpected_reply", message: "" } } : reply);
    return;
  }
  clearElement(profileField);
  for (const profile of reply.body.profiles)
  {
    const text = profile.protocol === STARTABLE_PROTOCOL
                     ? profile.title
                     : t("start.profileNotYet", { title: profile.title, protocol: profile.protocol });
    const option = createElement("option", { text: text, attributes: { value: profile.id } });
    option.selected = profile.id === DEFAULT_PROFILE;
    profileField.append(option);
  }
  profilesRead = true;
  startButton.disabled = false;
}

// Sends POST /v1/stations. The button is off while the request runs, so a
// double click or a second Enter sends one request.
async function startStation(fields)
{
  if (startButton.disabled)
  {
    return;
  }
  startButton.disabled = true;
  const body = startRequestBody(fields);
  const reply = await request("POST", "/v1/stations", body);
  startButton.disabled = false;

  if (!reply.ok)
  {
    showError(reply);
    return;
  }
  const name = reply.body !== null && typeof reply.body.name === "string" ? reply.body.name : body.name;
  const id = reply.body !== null && typeof reply.body.id === "string" ? reply.body.id : "";
  fields.name.input.value = "";
  fields.name.updateCounter();
  pollStationsNow();
  showNotice(t("start.accepted", { name: name, id: id }), "ok");
}

function buildStartForm()
{
  const name = textField("start-name", "start.name", "start.nameHint", NAME_LIMIT);
  const latitude = textField("start-latitude", "start.latitude", "start.latitudeHint");
  const longitude = textField("start-longitude", "start.longitude", "start.longitudeHint");
  const address = textField("start-address", "start.address", "start.addressHint", ADDRESS_LIMIT);
  for (const field of [latitude, longitude])
  {
    field.input.setAttribute("inputmode", "decimal");
  }

  profileField = createElement("select", { attributes: { id: "start-profile" } }, [
    createElement("option", { text: t("start.profilesNotRead"), attributes: { value: "" } }),
  ]);
  const profile = createElement("label", { className: "start__field" }, [
    createElement("span", { text: t("start.profile") }),
    profileField,
  ]);

  startButton = createElement("button", { text: t("start.submit"), attributes: { type: "submit" } });
  startButton.disabled = true;

  mapElement = createElement("div", { className: "start__map", attributes: { id: "start-map" } });
  const mapHint = createElement("p", { className: "start__map-hint muted", text: t("start.mapHint") });

  // novalidate: the browser does not stop the form; the service checks it.
  const startForm = createElement("form", { className: "start", attributes: { novalidate: "" } }, [
    createElement("h2", { text: t("start.title") }),
    createElement("div", { className: "start__fields" },
                  [name.label, profile, latitude.label, longitude.label, address.label]),
    mapHint,
    mapElement,
    startButton,
  ]);
  startFields = { name: name, latitude: latitude, longitude: longitude, address: address };
  startForm.addEventListener("submit", (event) =>
  {
    event.preventDefault();
    startStation(startFields);
  });
  return startForm;
}

// =============================================================================
// Map of the form
// =============================================================================

// A point picked on the map goes into the latitude and the longitude
// fields, as if it was typed, and the pin moves there.
function pickPoint(point)
{
  startFields.latitude.input.value = String(point.latitude);
  startFields.longitude.input.value = String(point.longitude);
  showPickedPoint(point);
}

// The point typed into the two fields, or null while one of them holds no
// number; map.js also leaves out a point beyond the ranges.
function typedPoint()
{
  const latitude = coordinateValue(startFields.latitude.input.value);
  const longitude = coordinateValue(startFields.longitude.input.value);
  if (typeof latitude !== "number" || typeof longitude !== "number")
  {
    return null;
  }
  return { latitude: latitude, longitude: longitude };
}

// Draws the map of the form once the form is on the page, where the map
// can measure its size. A point typed by hand moves the pin. Without the
// map library the place of the map says the point is typed.
function setUpMap()
{
  if (!showMap(mapElement, pickPoint))
  {
    mapElement.className = "start__map start__map--unavailable muted";
    mapElement.textContent = t("start.mapUnavailable");
    return;
  }
  for (const field of [startFields.latitude, startFields.longitude])
  {
    field.input.addEventListener("input", () => showPickedPoint(typedPoint()));
  }
}

// =============================================================================
// Screen
// =============================================================================

// Reads what the screen shows: the profiles, until they are read once, and
// the stations, at once.
function refreshScreen()
{
  if (!profilesRead)
  {
    readProfiles();
  }
  pollStationsNow();
}

// Fills the element of the screen with the form and the stations, reads
// the profiles and watches the stations. Answers the function that leaves
// the screen: it stops the watch and takes the map away, and the next
// showStationsScreen() builds the screen anew.
export function showStationsScreen(screen)
{
  const seconds = STATIONS_POLL_INTERVAL_MS / 1000;
  // The marks and the profiles belong to the elements of the screen built
  // before, if any; the new ones start empty.
  table = new StationTable(COLUMNS);
  shownPlaces = "";
  profilesRead = false;
  pollErrorText = "";
  lastPollStatus = 0;
  notice = createElement("p", { className: "stations__notice muted", attributes: { role: "status" } });

  screen.append(
    buildStartForm(),
    createElement("div", { className: "stations__bar" }, [
      createElement("h2", { text: t("stations.title") }),
      createElement("span", { className: "muted", text: t("stations.live", { seconds: seconds }) }),
    ]),
    notice,
    table.element);
  setUpMap();
  showStations();

  // A token typed after a 401 is used at once: when the field is left, or
  // Enter is pressed in it, the screen is read again.
  const tokenField = document.getElementById("token");
  tokenField.addEventListener("change", refreshScreen);
  readProfiles();
  const stopWatching = watchStations(takeStations);

  return () =>
  {
    stopWatching();
    tokenField.removeEventListener("change", refreshScreen);
    removeMap();
  };
}
