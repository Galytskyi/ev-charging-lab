"use strict";

/*
 * The developer menu of the top bar and the developer console.
 *
 * The console is a panel at the bottom of the window, like the developer
 * tools of a browser, with two tabs:
 *   Traffic  every request of the page, newest first: the time, the method,
 *            the path, the status and the start of the answer; opened, the
 *            bodies of the request and the answer and a curl command that
 *            repeats it, with $EVC_ADMIN_TOKEN in place of the token. The
 *            requests the page repeats by itself, the poll of the
 *            stations, share one row while their status stays the same:
 *            it shows the latest of them and how many there were;
 *   Servers  the servers the page can talk to (only its own service for
 *            now), with the health and the version from GET /health.
 * Both come from service.js, which records every request and the health
 * of every server; this module only shows them.
 *
 * Whether the console is open, and which tab, is kept in the
 * sessionStorage of the tab, so a reload keeps the console as it was.
 */

import { errorText, t } from "./i18n.js";
import { checkHealth, clearTraffic, isActiveServer, listServers, listTraffic, onServersChange, onTraffic }
  from "./service.js";
import { characterCount, clearElement, copyText, createElement, formatBody, formatTime } from "./ui.js";

const OPEN_STORAGE_KEY = "evc.consoleOpen";
const TAB_STORAGE_KEY = "evc.consoleTab";

const TAB_TRAFFIC = "traffic";
const TAB_SERVERS = "servers";

// How much of the answer a row of Traffic shows before it is opened, in
// characters.
const PREVIEW_CHARACTERS = 80;

let panel = null;
let trafficList = null;
let serverList = null;
let clearButton = null;
const tabButtons = {};

// =============================================================================
// Kept state
// =============================================================================

function readSetting(key, fallback)
{
  try
  {
    return sessionStorage.getItem(key) || fallback;
  }
  catch (error)
  {
    // Blocked storage: the console starts as it does in a new tab.
    return fallback;
  }
}

function storeSetting(key, value)
{
  try
  {
    sessionStorage.setItem(key, value);
  }
  catch (error)
  {
    // Blocked storage only means a reload does not keep the console open.
  }
}

// =============================================================================
// Developer menu
// =============================================================================

function setUpMenu()
{
  const button = document.getElementById("developer-button");
  const menu = document.getElementById("developer-menu");

  const setMenuOpen = (open) =>
  {
    menu.hidden = !open;
    button.setAttribute("aria-expanded", String(open));
  };

  button.addEventListener("click", () => setMenuOpen(menu.hidden));
  document.addEventListener("click", (event) =>
  {
    if (!button.contains(event.target) && !menu.contains(event.target))
    {
      setMenuOpen(false);
    }
  });
  document.addEventListener("keydown", (event) =>
  {
    if (event.key === "Escape")
    {
      setMenuOpen(false);
    }
  });

  document.getElementById("console-toggle").addEventListener("click", () =>
  {
    setMenuOpen(false);
    setConsoleOpen(panel.hidden);
  });
}

// =============================================================================
// Panel
// =============================================================================

function setConsoleOpen(open)
{
  panel.hidden = !open;
  storeSetting(OPEN_STORAGE_KEY, open ? "yes" : "no");
}

function showTab(tab)
{
  for (const [name, button] of Object.entries(tabButtons))
  {
    button.setAttribute("aria-selected", String(name === tab));
  }
  trafficList.hidden = tab !== TAB_TRAFFIC;
  clearButton.hidden = tab !== TAB_TRAFFIC;
  serverList.hidden = tab !== TAB_SERVERS;
  storeSetting(TAB_STORAGE_KEY, tab);
}

function buildPanel()
{
  panel = document.getElementById("console");

  const tabs = createElement("div", { className: "console__tabs", attributes: { role: "tablist" } });
  for (const [tab, key] of [[TAB_TRAFFIC, "console.traffic"], [TAB_SERVERS, "console.servers"]])
  {
    const button = createElement("button", { text: t(key), attributes: { type: "button", role: "tab" } });
    button.addEventListener("click", () => showTab(tab));
    tabButtons[tab] = button;
    tabs.append(button);
  }

  clearButton = createElement("button", { text: t("console.clear"), attributes: { type: "button" } });
  clearButton.addEventListener("click", () => clearTraffic());

  const closeButton = createElement("button", { text: t("console.close"), attributes: { type: "button" } });
  closeButton.addEventListener("click", () => setConsoleOpen(false));

  trafficList = createElement("div", { className: "console__list" });
  serverList = createElement("div", { className: "console__list" });

  panel.append(
    createElement("div", { className: "console__bar" }, [tabs, clearButton, closeButton]),
    createElement("div", { className: "console__body" }, [trafficList, serverList]));
}

// =============================================================================
// Traffic
// =============================================================================

// The start of a body for the closed row, cut at a whole character.
function preview(text)
{
  const flat = text.replace(/\s+/g, " ");
  if (characterCount(flat) <= PREVIEW_CHARACTERS)
  {
    return flat;
  }
  return [...flat].slice(0, PREVIEW_CHARACTERS).join("") + "…";
}

function bodyBlock(titleKey, text)
{
  return createElement("div", { className: "traffic__block" }, [
    createElement("div", { className: "muted", text: t(titleKey) }),
    createElement("pre", { text: text === "" ? t("traffic.emptyBody") : formatBody(text) }),
  ]);
}

function curlBlock(command)
{
  const note = createElement("span", { className: "muted" });
  const copyButton = createElement("button", { text: t("traffic.copy"), attributes: { type: "button" } });
  copyButton.addEventListener("click", async () =>
  {
    const copied = await copyText(command);
    note.textContent = copied ? t("traffic.copied") : t("traffic.copyFailed");
  });

  return createElement("div", { className: "traffic__block" }, [
    createElement("div", { className: "muted" }, [t("traffic.curl"), " ", copyButton, " ", note]),
    createElement("pre", { text: command }),
  ]);
}

// What the closed row shows: the time, the method, the path, for folded
// requests of the poll how many there were, the status and the start of
// the answer.
function summaryParts(record)
{
  const answered = record.status !== 0;
  const failed = !answered || record.status >= 400;
  const parts = [
    createElement("span", { className: "muted", text: formatTime(record.time) }),
    createElement("span", { className: "traffic__method", text: record.method }),
    createElement("span", { className: "traffic__path", text: record.path }),
  ];
  if (record.repeats > 1)
  {
    const text = t("traffic.repeats", { count: record.repeats, time: formatTime(record.firstTime) });
    parts.push(createElement("span", { className: "traffic__repeats muted", text: text }));
  }
  parts.push(
    createElement("span", {
      className: failed ? "error" : "ok",
      text: answered ? String(record.status) : t("traffic.noAnswer"),
    }),
    createElement("span", { className: "traffic__preview muted", text: preview(record.responseBody) }));
  return parts;
}

// What the opened row shows: the bodies and the curl command.
function detailParts(record)
{
  const parts = [];
  if (record.requestBody !== "")
  {
    parts.push(bodyBlock("traffic.request", record.requestBody));
  }
  parts.push(bodyBlock("traffic.response", record.responseBody), curlBlock(record.curl));
  return parts;
}

function trafficRow(record)
{
  const summary = createElement("summary", { className: "traffic__summary" }, summaryParts(record));
  return createElement("details", { className: "traffic__row" }, [summary, ...detailParts(record)]);
}

// A request of the poll folded into one of the newest records: the row
// of that record, at the place counted from the top, shows it in place,
// so the cursor on the row stays. An opened row keeps the bodies it
// shows, so a text being selected or copied is not replaced; closed, the
// row takes the bodies of the latest request.
function foldTraffic(record, place)
{
  const row = trafficList.children[place];
  if (row === undefined || !row.classList.contains("traffic__row"))
  {
    showAllTraffic();
    return;
  }
  const summary = row.firstElementChild;
  summary.replaceChildren(...summaryParts(record));
  if (!row.open)
  {
    while (row.lastElementChild !== summary)
    {
      row.lastElementChild.remove();
    }
    row.append(...detailParts(record));
  }
}

function showAllTraffic()
{
  clearElement(trafficList);
  const records = listTraffic();
  if (records.length === 0)
  {
    trafficList.append(createElement("p", { className: "muted", text: t("traffic.empty") }));
    return;
  }
  for (const record of [...records].reverse())
  {
    trafficList.append(trafficRow(record));
  }
}

// A new request goes on top; the rows beyond what service.js keeps go away
// from the bottom, so the rows already opened stay open. A folded request
// changes the row of its record instead, at its place from the top.
function addTraffic(record, place)
{
  if (record === null || trafficList.querySelector(".traffic__row") === null)
  {
    showAllTraffic();
    return;
  }
  if (place >= 0)
  {
    foldTraffic(record, place);
    return;
  }
  trafficList.prepend(trafficRow(record));
  while (trafficList.children.length > listTraffic().length)
  {
    trafficList.lastElementChild.remove();
  }
}

// =============================================================================
// Servers
// =============================================================================

function healthText(health)
{
  if (health === null)
  {
    return t("servers.notChecked");
  }
  if (health.ok)
  {
    return t("servers.healthOk");
  }
  const reason = health.error !== null ? errorText(health.error) : t("servers.answered", { status: health.status });
  return t("servers.healthBad", { reason: reason });
}

function serverRow(server)
{
  const health = server.health;
  const name = t("servers." + server.id) + (isActiveServer(server) ? " (" + t("servers.active") + ")" : "");
  const checkButton = createElement("button", { text: t("servers.check"), attributes: { type: "button" } });
  checkButton.addEventListener("click", () => checkHealth(server));

  const cell = (text, className = "") => createElement("td", { className: className, text: text });
  return createElement("tr", {}, [
    cell(name),
    cell(server.address),
    cell(healthText(health), health === null ? "muted" : health.ok ? "ok" : "error"),
    cell(health !== null && health.version !== "" ? health.version : "-"),
    cell(health !== null ? formatTime(health.checkedAt) : "-"),
    createElement("td", {}, [checkButton]),
  ]);
}

function showServers()
{
  clearElement(serverList);
  const headings = ["servers.name", "servers.address", "servers.health", "servers.version", "servers.checkedAt", ""];
  const head = createElement("tr", {}, headings.map((key) => createElement("th", { text: key === "" ? "" : t(key) })));
  const body = createElement("tbody", {}, listServers().map(serverRow));
  serverList.append(createElement("table", { className: "servers" }, [createElement("thead", {}, [head]), body]));
}

// =============================================================================
// Start
// =============================================================================

// Builds the console in the element "console" of the page and wires the
// developer menu. Called once, after the texts are loaded.
export function setUpConsole()
{
  buildPanel();
  setUpMenu();

  showAllTraffic();
  showServers();
  onTraffic(addTraffic);
  onServersChange(showServers);

  showKeptTab();
  setConsoleOpen(readSetting(OPEN_STORAGE_KEY, "no") === "yes");
}

// Builds the panel again with the texts of the language loaded now. The
// records stay in service.js, so every row comes back, closed; the tab
// and whether the console is open stay as they were.
export function translateConsole()
{
  panel.replaceChildren();
  buildPanel();
  showAllTraffic();
  showServers();
  showKeptTab();
}

function showKeptTab()
{
  const tab = readSetting(TAB_STORAGE_KEY, TAB_TRAFFIC);
  showTab(tab === TAB_SERVERS ? TAB_SERVERS : TAB_TRAFFIC);
}
