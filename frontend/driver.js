"use strict";

/*
 * The driver screen: the map of the stations, where a driver sees which
 * stations have a free connector, and the card of a station.
 *
 * The stations come from GET /v1/stations, through the poll of service.js,
 * which asks for the list every 2 seconds while the tab is seen:
 *
 *   {"stations":[{"id":"st-7f3a","name":"station-01","profile":"ac-22-type2",
 *     "location":{"latitude":50.4501,"longitude":30.5234,"address":"..."},
 *     "state":"online","connectors":[{"id":1,"type":"type2",
 *     "state":"available","session":null}],...}]}
 *
 * Each station is a mark on the map of one of three kinds:
 *
 *   free     the station is online and a connector is available; the mark
 *            is a green circle with the number of the free connectors
 *   busy     the station is online, and every connector charges or is
 *            faulted; a red square with 0
 *   offline  the station is not online: it lost its connection, failed,
 *            or is starting or stopping; a grey diamond with a cross
 *
 * The shape and the symbol tell the kind without the colour, and a legend
 * under the map says what each one means. The marks change with each
 * answer of the list, and the map keeps its place and its zoom: only the
 * first stations read move the view, so that all of them are seen.
 *
 * Under the map, the same stations are a list of buttons, for a keyboard,
 * a screen reader, or a page whose map library did not load.
 *
 * A mark, or a button of the list, opens the card of its station: the
 * title of its profile, its address, whether it is online, and each
 * connector with its type, its power and its state. The titles and the
 * powers come from GET /v1/station-profiles, read once:
 *
 *   {"profiles":[{"id":"ac-22-type2","title":"AC charger, 2 x Type 2, 22 kW",
 *     "connectors":[{"id":1,"type":"type2","max_power_kw":22}],...}]}
 *
 * The screen is a view of the page only: its requests carry the
 * administrator token of the top bar, as every request of the page does.
 */

import { errorText, t } from "./i18n.js";
import { fitStationMarks, focusStationMark, removeMap, showMap, showStationMarks } from "./map.js";
import { STATIONS_POLL_INTERVAL_MS, isConnected, pollStationsNow, request, watchStations } from "./service.js";
import { stateClass } from "./stationTable.js";
import { clearElement, createElement } from "./ui.js";

// The stations of the last answer of GET /v1/stations, or null while the
// list has not been read.
let stations = null;

// The profiles by their id, or null while they have not been read; and
// whether a request of them runs.
let profiles = null;
let profilesReading = false;

// Whether the view of the map has been fitted to the first stations.
let fitted = false;

// The parts of the screen that change, made with the screen.
let notice = null;
let countLine = null;
let list = null;

// What the list shows now, as JSON text, so it is made again only when a
// station changed; and its buttons by the id of their station.
let shownList = "";
const listButtons = new Map();

// =============================================================================
// Kinds of stations
// =============================================================================

const FREE = "free";
const BUSY = "busy";
const OFFLINE = "offline";

// The state of a station that has its connection, and of a free connector.
const ONLINE = "online";
const AVAILABLE = "available";

// The symbol inside the mark of the kind offline.
const OFFLINE_SYMBOL = "\u00d7";

// What a station is for a driver: its kind, and how many of its
// connectors are free of how many.
function stationStatus(station)
{
  const connectors = station.connectors || [];
  const free = station.state === ONLINE ? connectors.filter((connector) => connector.state === AVAILABLE).length : 0;
  let kind = OFFLINE;
  if (station.state === ONLINE)
  {
    kind = free > 0 ? FREE : BUSY;
  }
  return { kind: kind, free: free, total: connectors.length };
}

// The short symbol inside the mark of a station.
function statusSymbol(status)
{
  return status.kind === OFFLINE ? OFFLINE_SYMBOL : String(status.free);
}

// What the state of a station means for a driver, in words.
function statusText(status)
{
  return t("driver.status." + status.kind, { free: status.free, total: status.total });
}

// =============================================================================
// Map and list
// =============================================================================

// The id of the element of the card, which the buttons of the list open.
const CARD_ID = "driver-card";

// A small mark of a kind, as on the map, for the legend and the list.
function sampleMark(kind, symbol)
{
  return createElement("span", { className: "map__station map__station--" + kind + " driver__sample",
                                 attributes: { "aria-hidden": "true" } }, [
    createElement("span", { className: "map__station-symbol", text: symbol }),
  ]);
}

// The legend under the map: what each kind of mark means.
function buildLegend()
{
  const legend = createElement("ul", { className: "driver__legend", attributes: { "aria-label": t("driver.legend") } });
  for (const [kind, symbol] of [[FREE, "2"], [BUSY, "0"], [OFFLINE, OFFLINE_SYMBOL]])
  {
    legend.append(createElement("li", {}, [sampleMark(kind, symbol), " " + t("driver.legend." + kind)]));
  }
  return legend;
}

// The stations as marks of the map.
function stationMarks()
{
  const marks = [];
  for (const station of stations || [])
  {
    if (!station.location)
    {
      continue;
    }
    const status = stationStatus(station);
    marks.push({
      id: station.id,
      latitude: station.location.latitude,
      longitude: station.location.longitude,
      kind: status.kind,
      symbol: statusSymbol(status),
      title: station.name,
      description: station.name + ": " + statusText(status),
      selected: station.id === openId,
    });
  }
  return marks;
}

// The list under the map: a button for each station, with its mark and
// what it means. It is made again only when a station changed.
function showList()
{
  const text = JSON.stringify([stations, openId]);
  if (text === shownList)
  {
    return;
  }
  shownList = text;
  const focused = [...listButtons].find(([, button]) => button === document.activeElement);
  const focusedId = focused === undefined ? null : focused[0];
  clearElement(list);
  listButtons.clear();
  if (stations === null || stations.length === 0)
  {
    list.append(createElement("li", { className: "muted",
                                      text: stations === null ? t("stations.notRead") : t("stations.empty") }));
    return;
  }
  for (const station of stations)
  {
    const status = stationStatus(station);
    const button = createElement("button", {
      className: "driver__station",
      attributes: { type: "button", "data-station-id": station.id, "aria-controls": CARD_ID,
                    "aria-expanded": String(station.id === openId) },
    }, [sampleMark(status.kind, statusSymbol(status)), " ", createElement("strong", { text: station.name }),
        " " + statusText(status)]);
    button.addEventListener("click", () => toggleCard(station.id, "list"));
    listButtons.set(station.id, button);
    list.append(createElement("li", {}, [button]));
    // The list is made again, so the cursor goes to the new button of the
    // station it was on.
    if (station.id === focusedId)
    {
      button.focus();
    }
  }
}

// Shows the stations on the map, in the list, and in the count line; and
// the open card.
function showStations()
{
  showStationMarks(stationMarks(), (id) => toggleCard(id, "map"));
  if (!fitted && stations !== null && stations.length > 0)
  {
    fitted = true;
    fitStationMarks();
  }
  showList();
  if (stations === null)
  {
    setText(countLine, "");
  }
  else
  {
    const free = stations.filter((station) => stationStatus(station).kind === FREE).length;
    setText(countLine, t("driver.count", { total: stations.length, free: free }));
  }
  showCard();
}

// Changes the text of an element only when it is another text, so a line
// that does not change is not read out again by a screen reader.
function setText(element, text)
{
  if (element.textContent !== text)
  {
    element.textContent = text;
  }
}

// =============================================================================
// Station card
// =============================================================================

// The id of the station whose card is open, or null; and where it was
// opened from, "map" or "list", where the cursor goes when it closes.
let openId = null;
let openedFrom = "list";

// The elements of the card, made with the screen:
//   { element, title, details, connectors, notice }
let card = null;

// What the card shows now, as JSON text.
let shownCard = "";

// A mark or a button opens the card of its station, or closes it when it
// is the open one.
function toggleCard(id, from)
{
  if (openId === id)
  {
    closeCard();
    return;
  }
  openId = id;
  openedFrom = from;
  shownCard = "";
  card.element.hidden = false;
  showStations();
  // The cursor goes to the card, so a keyboard and a screen reader find
  // what opened.
  card.title.focus();
}

// Closes the card; the cursor goes back to where the card was opened.
function closeCard()
{
  const id = openId;
  openId = null;
  card.element.hidden = true;
  showStations();
  if (openedFrom === "map" && focusStationMark(id))
  {
    return;
  }
  const button = listButtons.get(id);
  if (button !== undefined)
  {
    button.focus();
  }
}

// One line of the details of the card: a term and its value.
function detail(key, value)
{
  return [createElement("dt", { text: t(key) }), createElement("dd", {}, [value])];
}

// The power of a connector of a profile, in kW, or null when it is not
// known: the profiles are not read, or the profile has no such connector.
function connectorPower(profile, connectorId)
{
  const connector = profile ? (profile.connectors || []).find((known) => known.id === connectorId) : undefined;
  return connector === undefined || !Number.isFinite(connector.max_power_kw) ? null : connector.max_power_kw;
}

// Shows the station of the open card from the list read last, made again
// only when it changed. A station that has left the list keeps what the
// card showed, and the card says so.
function showCard()
{
  if (openId === null)
  {
    return;
  }
  const station = (stations || []).find((known) => known.id === openId);
  if (station === undefined)
  {
    setText(card.notice, stations === null ? "" : t("error.station_not_found"));
    return;
  }
  setText(card.notice, "");
  const profile = profiles === null ? undefined : profiles.get(station.profile);
  const text = JSON.stringify([station, profile]);
  if (text === shownCard)
  {
    return;
  }
  shownCard = text;
  const status = stationStatus(station);
  const address = station.location && station.location.address;
  const addressValue = address ? createElement("span", { text: String(address) })
                               : createElement("span", { className: "muted", text: t("driver.card.noAddress") });
  card.title.textContent = station.name;
  card.details.replaceChildren(
    ...detail("driver.card.profile", profile ? String(profile.title) : String(station.profile)),
    ...detail("driver.card.address", addressValue),
    ...detail("driver.card.state", createElement("span", { className: "driver__state driver__state--" + status.kind,
                                                           text: statusText(status) })));
  clearElement(card.connectors);
  for (const connector of station.connectors || [])
  {
    const power = connectorPower(profile, connector.id);
    const what = power === null ? t("driver.connector", { id: connector.id, type: connector.type })
                                : t("driver.connectorPower", { id: connector.id, type: connector.type, power: power });
    // Without its connection the station tells nothing of its connectors:
    // their state is the one it gave last.
    const online = station.state === ONLINE;
    const state = online ? connector.state : t("driver.connectorUnknown", { state: connector.state });
    card.connectors.append(createElement("li", {}, [
      createElement("span", { text: what }),
      createElement("span", { className: online ? stateClass(connector.state) : "muted", text: state }),
    ]));
  }
}

// The card, hidden until a station is opened: its title, a button that
// closes it, the details and the connectors. Escape closes it too.
function buildCard()
{
  const title = createElement("h2", { attributes: { id: CARD_ID + "-title", tabindex: "-1" } });
  const close = createElement("button", { className: "driver__close", text: t("card.close"),
                                          attributes: { type: "button" } });
  close.addEventListener("click", closeCard);
  card = {
    title: title,
    details: createElement("dl", { className: "operator__details" }),
    connectors: createElement("ul", { className: "driver__connectors" }),
    notice: createElement("p", { className: "stations__notice error", attributes: { role: "status" } }),
  };
  card.element = createElement("section", {
    className: "driver__card",
    attributes: { id: CARD_ID, "aria-labelledby": CARD_ID + "-title" },
  }, [
    createElement("div", { className: "operator__card-bar" }, [title, close]),
    card.notice,
    card.details,
    createElement("h3", { text: t("card.connectors") }),
    card.connectors,
  ]);
  card.element.addEventListener("keydown", (event) =>
  {
    if (event.key === "Escape")
    {
      closeCard();
    }
  });
  card.element.hidden = true;
  return card.element;
}

// =============================================================================
// Requests
// =============================================================================

// Reads the profiles once, for their titles and the powers of their
// connectors. Until they are read the card shows the id of the profile
// and no power, and each answer of the list asks for them again.
async function readProfiles()
{
  if (profilesReading || profiles !== null)
  {
    return;
  }
  profilesReading = true;
  const reply = await request("GET", "/v1/station-profiles");
  profilesReading = false;
  if (!reply.ok || reply.body === null || !Array.isArray(reply.body.profiles))
  {
    return;
  }
  profiles = new Map(reply.body.profiles.map((profile) => [profile.id, profile]));
  showCard();
}

// The status of the last answer of the poll: a 401 marks the token field
// once, and moves the cursor there only when it is new.
let lastPollStatus = 0;

// Shows the error of an answer of the poll in the notice, once. While the
// service does not answer, the band of the page says so instead, and the
// map keeps what it showed.
function showPollError(reply)
{
  if (!isConnected())
  {
    return;
  }
  setText(notice, errorText(reply.ok ? { code: "unexpected_reply", message: "" } : reply.error));
  if (reply.status === 401)
  {
    const tokenField = document.getElementById("token");
    tokenField.classList.add("needs-attention");
    const element = document.activeElement;
    const inField = element !== null && ["INPUT", "SELECT", "TEXTAREA"].includes(element.tagName);
    if (lastPollStatus !== 401 && !inField)
    {
      tokenField.focus();
    }
  }
}

// Takes an answer of the poll of GET /v1/stations: shows the list, or the
// error.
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
  setText(notice, "");
  document.getElementById("token").classList.remove("needs-attention");
  stations = reply.body.stations;
  showStations();
  readProfiles();
}

// =============================================================================
// Screen
// =============================================================================

// Fills the element of the screen with the map, the legend, the list and
// the card, and watches the stations. Answers the function that leaves
// the screen: it stops the watch and takes the map away. The screen opens
// with no card.
export function showDriverMap(screen)
{
  stations = null;
  profiles = null;
  fitted = false;
  openId = null;
  shownList = "";
  listButtons.clear();
  shownCard = "";
  lastPollStatus = 0;
  notice = createElement("p", { className: "stations__notice error", attributes: { role: "status" } });
  countLine = createElement("p", { className: "muted" });
  list = createElement("ul", { className: "driver__list" });
  const mapElement = createElement("div", { className: "driver__map" });

  // The card comes last: on a wide window it stands over the corner of the
  // map, on a narrow one it stays at the bottom of the window.
  screen.append(createElement("div", { className: "driver" }, [
    mapElement,
    notice,
    buildLegend(),
    countLine,
    createElement("h2", { text: t("stations.title") }),
    createElement("p", { className: "muted",
                         text: t("driver.live", { seconds: STATIONS_POLL_INTERVAL_MS / 1000 }) }),
    list,
    buildCard(),
  ]));
  if (!showMap(mapElement))
  {
    mapElement.className = "driver__map driver__map--unavailable muted";
    mapElement.textContent = t("driver.mapUnavailable");
  }
  showStations();

  // A token typed after a 401 is used at once: when the field is left, or
  // Enter is pressed in it, the screen is read again.
  const refresh = () =>
  {
    readProfiles();
    pollStationsNow();
  };
  const tokenField = document.getElementById("token");
  tokenField.addEventListener("change", refresh);
  readProfiles();
  const stopWatching = watchStations(takeStations);

  return () =>
  {
    stopWatching();
    tokenField.removeEventListener("change", refresh);
    removeMap();
  };
}
