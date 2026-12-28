"use strict";

/*
 * The operator screen: the table of all stations, with a filter that
 * shows only the stations with a problem.
 *
 * The operator looks for the stations that need attention. A station has
 * a problem when it is offline (its heartbeats stopped), when it failed
 * (it never booted), or when one of its connectors is faulted.
 *
 * The table comes from GET /v1/stations, through the poll of service.js,
 * which asks for the list every 2 seconds while the tab is seen:
 *
 *   {"stations":[{"id":"st-7f3a","name":"station-01","profile":"ac-22-type2",
 *     "state":"online","last_heartbeat_at":"2026-12-20T10:25:00Z",
 *     "connectors":[{"id":1,"type":"type2","state":"available",...}],...}]}
 *
 * Each row shows the name, the profile, the state, the time of the last
 * heartbeat and the connectors. The table keeps its rows from one answer
 * to the next and makes again only the cells that changed; with the
 * filter on, a station leaves the table once its problem is gone, and
 * comes back when it has one again.
 *
 * The name of a station is a button that opens its card: the profile, the
 * state, the last heartbeat, the connectors, and the event log of the
 * station from GET /v1/stations/{id}/events, newest first:
 *
 *   {"station_id":"st-7f3a","events":[{"time":"2026-12-20T10:26:00Z",
 *     "kind":"heartbeat_lost","connector":null,"from":"online","to":"offline"}]}
 *
 * Only the open card asks for its log, once at each answer of the list,
 * so the log follows the station without a reload, and the service is
 * not asked for the logs of all the stations.
 *
 * The screen is a view of the page only: its requests carry the
 * administrator token of the top bar, as every request of the page does,
 * and the service checks each one. A reply 401 is written in the line of
 * the notice and marks the token field; once a new token is typed, the
 * list is read again.
 */

import { errorText, hasText, t } from "./i18n.js";
import { STATIONS_POLL_INTERVAL_MS, isConnected, pollStationsNow, request, watchStations } from "./service.js";
import { StationTable, connectorsCell, heartbeatCell, stateClass } from "./stationTable.js";
import { clearElement, createElement, formatTime } from "./ui.js";

// The stations of the last answer of GET /v1/stations, or null while the
// list has not been read.
let stations = null;

// Which stations the table shows: FILTER_ALL or FILTER_PROBLEM.
const FILTER_ALL = "all";
const FILTER_PROBLEM = "problem";
let filter = FILTER_ALL;

// The parts of the screen that change, made with the screen.
let table = null;
let notice = null;
let countLine = null;

// =============================================================================
// Problems
// =============================================================================

// The states of a station that are a problem in themselves.
const PROBLEM_STATES = new Set(["offline", "failed"]);

// The state of a connector that is a problem.
const FAULTED = "faulted";

// Whether a station needs the operator: it is offline or failed, or one of
// its connectors is faulted.
function hasProblem(station)
{
  return PROBLEM_STATES.has(station.state) ||
         (station.connectors || []).some((connector) => connector.state === FAULTED);
}

// =============================================================================
// Table of stations
// =============================================================================

// The columns of the table, in order: the key of the heading, the part of
// a station the cell shows, and how the cell is made from the station.
const COLUMNS = [
  {
    header: "name",
    part: (station) => [station.name, station.id],
    cell: (station) => nameCell(station),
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
    header: "heartbeat",
    part: (station) => station.last_heartbeat_at,
    cell: (station) => heartbeatCell(station.last_heartbeat_at),
  },
  {
    header: "connectors",
    part: (station) => station.connectors,
    cell: (station) => connectorsCell(station.connectors),
  },
];

// Changes the text of an element only when it is another text, so a line
// that does not change is not read out again by a screen reader.
function setText(element, text)
{
  if (element.textContent !== text)
  {
    element.textContent = text;
  }
}

// Shows the stations the filter lets through, and how many they are.
function showStations()
{
  if (stations === null)
  {
    table.showPlaceholder(t("stations.notRead"));
    setText(countLine, "");
    return;
  }
  const shown = filter === FILTER_PROBLEM ? stations.filter(hasProblem) : stations;
  table.show(shown, filter === FILTER_PROBLEM ? t("operator.noProblem") : t("stations.empty"));
  setText(countLine, t("operator.count", { shown: shown.length, total: stations.length }));
}

// The filter: two choices, all the stations or those with a problem. A new
// choice changes the table at once, from the list read last.
function buildFilter()
{
  const fieldset = createElement("fieldset", { className: "operator__filter" }, [
    createElement("legend", { text: t("operator.filter") }),
  ]);
  for (const [value, key] of [[FILTER_ALL, "operator.filter.all"], [FILTER_PROBLEM, "operator.filter.problem"]])
  {
    const input = createElement("input", {
      attributes: { type: "radio", name: "operator-filter", value: value, id: "operator-filter-" + value },
    });
    input.checked = value === filter;
    input.addEventListener("change", () =>
    {
      if (input.checked)
      {
        filter = value;
        showStations();
      }
    });
    fieldset.append(createElement("label", {}, [input, " " + t(key)]));
  }
  return fieldset;
}

// =============================================================================
// Station card
// =============================================================================

// The id of the element of the card, which the buttons of the names open.
const CARD_ID = "station-card";

// A request of the log that has no whole answer after this long counts as
// one without an answer, as a request of the list does.
const EVENTS_TIMEOUT_MS = 5000;

// The id of the station whose card is open, or null.
let openId = null;

// The buttons of the names in the table, by the id of their station, so
// each can say whether its card is open.
const nameButtons = new Map();

// The elements of the card, made with the screen:
//   { element, title, details, connectors, notice, events }
let card = null;

// What the card shows now, as JSON text, so a part that did not change is
// not made again; and whether a request of the log runs.
let shownDetails = "";
let shownEvents = "";
let eventsRunning = false;

// The name of a station in the table: a button that opens its card, or
// closes it when it is open.
function nameCell(station)
{
  const button = createElement("button", {
    className: "operator__open",
    text: station.name,
    attributes: { type: "button", title: station.id, "aria-controls": CARD_ID,
                  "aria-expanded": String(station.id === openId) },
  });
  button.addEventListener("click", () => (openId === station.id ? closeCard() : openCard(station.id)));
  nameButtons.set(station.id, button);
  return createElement("td", {}, [button]);
}

// Each button of a name says whether its card is open; the buttons of the
// rows gone are forgotten.
function markOpenButton()
{
  for (const [id, button] of nameButtons)
  {
    if (!document.contains(button))
    {
      nameButtons.delete(id);
      continue;
    }
    button.setAttribute("aria-expanded", String(id === openId));
  }
}

function openCard(id)
{
  openId = id;
  shownDetails = "";
  shownEvents = "";
  setText(card.notice, "");
  showEventsPlaceholder(t("card.eventsNotRead"));
  card.element.hidden = false;
  markOpenButton();
  showCard();
  // The cursor goes to the card, so a keyboard and a screen reader find
  // what opened.
  card.title.focus();
  readEvents();
}

// Closes the card; the cursor goes back to the name of its station.
function closeCard()
{
  const button = nameButtons.get(openId);
  openId = null;
  card.element.hidden = true;
  markOpenButton();
  if (button !== undefined && document.contains(button))
  {
    button.focus();
  }
}

// A time of the service, in UTC, as the time of day in the local time of
// the browser; a text that is not a time is shown as it came.
function timeText(time)
{
  const date = new Date(time);
  return Number.isNaN(date.getTime()) ? String(time) : formatTime(date);
}

// One line of the details of the card: a term and its value.
function detail(key, value)
{
  return [createElement("dt", { text: t(key) }), createElement("dd", {}, [value])];
}

// Shows the station of the open card from the list read last: its name,
// details and connectors, made again only when they changed. A station
// that has left the list keeps what the card showed, and the card says so.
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
  const text = JSON.stringify([station.name, station.profile, station.state, station.last_heartbeat_at,
                               station.connectors]);
  if (text === shownDetails)
  {
    return;
  }
  shownDetails = text;
  card.title.textContent = station.name;
  const heartbeat = station.last_heartbeat_at ? timeText(station.last_heartbeat_at) : t("stations.noHeartbeat");
  card.details.replaceChildren(
    ...detail("stations.column.profile", station.profile),
    ...detail("stations.column.state", createElement("span", {
      className: "operator__card-state " + stateClass(station.state), text: station.state })),
    ...detail("stations.column.heartbeat", heartbeat));
  clearElement(card.connectors);
  for (const connector of station.connectors || [])
  {
    card.connectors.append(createElement("li", {}, [
      t("card.connector", { id: connector.id, type: connector.type }) + " ",
      createElement("span", { className: stateClass(connector.state), text: connector.state }),
    ]));
  }
}

// Asks for the log of the open card. A request that runs already is not
// doubled: the next answer of the list asks again. When the card has
// changed meanwhile, the log of the new card is asked for at once.
async function readEvents()
{
  if (eventsRunning || openId === null)
  {
    return;
  }
  eventsRunning = true;
  const id = openId;
  const reply = await request("GET", "/v1/stations/" + encodeURIComponent(id) + "/events", undefined, undefined,
                              { poll: true, timeoutMs: EVENTS_TIMEOUT_MS });
  eventsRunning = false;
  if (id !== openId)
  {
    readEvents();
    return;
  }
  if (!reply.ok || reply.body === null || !Array.isArray(reply.body.events))
  {
    // While the service does not answer, the band of the page says so.
    if (isConnected())
    {
      setText(card.notice, errorText(reply.ok ? { code: "unexpected_reply", message: "" } : reply.error));
    }
    return;
  }
  setText(card.notice, "");
  showEvents(reply.body.events);
}

// The text of a kind of event, or the kind itself when it has no text.
function kindText(kind)
{
  return hasText("events.kind." + kind) ? t("events.kind." + kind) : String(kind);
}

// A state before or after an event, in the colour of the state; none
// before the first event.
function stateCell(state)
{
  if (state === null || state === undefined)
  {
    return createElement("td", { className: "muted", text: t("events.none") });
  }
  return createElement("td", {}, [createElement("span", { className: stateClass(state), text: state })]);
}

// The one row of the log while it has no events to show.
function showEventsPlaceholder(text)
{
  card.events.replaceChildren(createElement("tr", {}, [
    createElement("td", { className: "muted", text: text, attributes: { colspan: "5" } }),
  ]));
}

// Shows the events, newest first as the service gives them. The log is
// made again only when it changed, so a text selected in it stays while
// nothing happens to the station.
function showEvents(events)
{
  const text = JSON.stringify(events);
  if (text === shownEvents)
  {
    return;
  }
  shownEvents = text;
  if (events.length === 0)
  {
    showEventsPlaceholder(t("card.noEvents"));
    return;
  }
  card.events.replaceChildren(...events.map((event) =>
  {
    const connector = event.connector === null || event.connector === undefined
                          ? t("events.station")
                          : t("events.connector", { id: event.connector });
    return createElement("tr", {}, [
      createElement("td", { text: timeText(event.time), attributes: { title: String(event.time) } }),
      createElement("td", { text: kindText(event.kind) }),
      createElement("td", { text: connector }),
      stateCell(event.from),
      stateCell(event.to),
    ]);
  }));
}

// The card, hidden until a station is opened: its title, a button that
// closes it, the details, the connectors and the table of the log.
function buildCard()
{
  const title = createElement("h2", { attributes: { id: CARD_ID + "-title", tabindex: "-1" } });
  const close = createElement("button", { text: t("card.close"), attributes: { type: "button" } });
  close.addEventListener("click", closeCard);
  const headRow = createElement("tr");
  for (const column of ["time", "kind", "connector", "from", "to"])
  {
    headRow.append(createElement("th", { text: t("events.column." + column) }));
  }
  card = {
    title: title,
    details: createElement("dl", { className: "operator__details" }),
    connectors: createElement("ul", { className: "operator__connectors" }),
    notice: createElement("p", { className: "stations__notice error", attributes: { role: "status" } }),
    events: createElement("tbody"),
  };
  card.element = createElement("section", {
    className: "operator__card",
    attributes: { id: CARD_ID, "aria-labelledby": CARD_ID + "-title" },
  }, [
    createElement("div", { className: "operator__card-bar" }, [title, close]),
    card.details,
    createElement("h3", { text: t("card.connectors") }),
    card.connectors,
    createElement("h3", { text: t("card.events") }),
    createElement("p", { className: "muted", text: t("card.eventsHint") }),
    card.notice,
    createElement("div", { className: "table-scroll" }, [
      createElement("table", { className: "stations" }, [createElement("thead", {}, [headRow]), card.events]),
    ]),
  ]);
  card.element.hidden = true;
  return card.element;
}

// =============================================================================
// Answers of the poll
// =============================================================================

// The status of the last answer of the poll: a 401 marks the token field
// once, and moves the cursor there only when it is new.
let lastPollStatus = 0;

// Whether the cursor is in a field of the page: the poll then leaves it
// where it is.
function cursorInField()
{
  const element = document.activeElement;
  return element !== null && ["INPUT", "SELECT", "TEXTAREA"].includes(element.tagName);
}

// Shows the error of an answer of the poll in the notice, once. While the
// service does not answer, the band of the page says so instead, and the
// table keeps what it showed.
function showPollError(reply)
{
  if (!isConnected())
  {
    return;
  }
  setText(notice, errorText(reply.ok ? { code: "unexpected_reply", message: "" } : reply.error));
  notice.className = "stations__notice error";
  if (reply.status === 401)
  {
    const tokenField = document.getElementById("token");
    tokenField.classList.add("needs-attention");
    if (lastPollStatus !== 401 && !cursorInField())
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
  markOpenButton();
  showCard();
  if (openId !== null && stations.some((station) => station.id === openId))
  {
    readEvents();
  }
}

// =============================================================================
// Screen
// =============================================================================

// Fills the element of the screen with the filter, the table and the
// card, and watches the stations. Answers the function that leaves the
// screen. The screen opens with no card.
export function showOperatorStations(screen)
{
  const seconds = STATIONS_POLL_INTERVAL_MS / 1000;
  openId = null;
  nameButtons.clear();
  table = new StationTable(COLUMNS);
  notice = createElement("p", { className: "stations__notice muted", attributes: { role: "status" } });
  countLine = createElement("span", { className: "muted" });
  lastPollStatus = 0;

  // The list and the card side by side on a wide window, the card under
  // the list on a narrow one.
  screen.append(createElement("div", { className: "operator" }, [
    createElement("div", { className: "operator__list" }, [
      createElement("div", { className: "stations__bar" }, [
        createElement("h2", { text: t("stations.title") }),
        createElement("span", { className: "muted", text: t("stations.live", { seconds: seconds }) }),
      ]),
      createElement("div", { className: "operator__tools" }, [buildFilter(), countLine]),
      notice,
      createElement("div", { className: "table-scroll" }, [table.element]),
    ]),
    buildCard(),
  ]));
  showStations();

  // A token typed after a 401 is used at once: when the field is left, or
  // Enter is pressed in it, the list is read again.
  const tokenField = document.getElementById("token");
  tokenField.addEventListener("change", pollStationsNow);
  const stopWatching = watchStations(takeStations);

  return () =>
  {
    stopWatching();
    tokenField.removeEventListener("change", pollStationsNow);
  };
}
