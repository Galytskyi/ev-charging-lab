"use strict";

/*
 * A table of stations whose rows follow the list of stations, and the
 * cells that more than one screen shows.
 *
 * The list comes from GET /v1/stations, which the screens watch through
 * the poll of service.js; each answer is the whole list:
 *
 *   {"stations":[{"id":"st-7f3a","name":"station-01","profile":"ac-22-type2",
 *     "state":"online","last_heartbeat_at":"2026-12-20T10:25:00Z",
 *     "connectors":[{"id":1,"type":"type2","state":"available",...}],...}]}
 *
 * A screen describes its columns, and StationTable shows a list in them.
 * Each list changes only the cells whose part of a station changed: a new
 * station adds its row, a station gone takes its row away, and the rest of
 * the table keeps its elements, so the cursor, a selected text and the
 * focus of a button stay where they are while the list is asked for every
 * 2 seconds.
 *
 * Every text from the service is put on the page as text, never as HTML.
 */

import { t } from "./i18n.js";
import { clearElement, createElement, formatTime } from "./ui.js";

// =============================================================================
// Cells
// =============================================================================

// The classes of a state: the words of a working station and connector
// are green, the words of a problem are red, the rest are grey.
const GOOD_STATES = new Set(["online", "available", "charging"]);
const BAD_STATES = new Set(["offline", "failed", "faulted", "unavailable"]);

export function stateClass(state)
{
  if (GOOD_STATES.has(state))
  {
    return "ok";
  }
  return BAD_STATES.has(state) ? "error" : "muted";
}

// The time of a heartbeat as the time of day in the local time of the
// browser; the exact UTC time is in the tooltip.
export function heartbeatCell(time)
{
  if (time === null || time === undefined)
  {
    return createElement("td", { className: "muted", text: t("stations.noHeartbeat") });
  }
  const date = new Date(time);
  const text = Number.isNaN(date.getTime()) ? String(time) : formatTime(date);
  return createElement("td", { text: text, attributes: { title: String(time) } });
}

// Every connector on a line of its own: its number, type and state.
export function connectorsCell(connectors)
{
  const cell = createElement("td");
  for (const connector of connectors || [])
  {
    cell.append(createElement("div", {}, [
      connector.id + " " + connector.type + " ",
      createElement("span", { className: stateClass(connector.state), text: connector.state }),
    ]));
  }
  return cell;
}

// =============================================================================
// Table
// =============================================================================

// A table of stations in the given columns, in order. A column is
//   { header, part, cell }
// header is the key of its heading under "stations.column."; part(station)
// is the part of a station the cell shows, and cell(station) makes the
// cell. A cell is made again only when its part has changed.
//
// element is the table, to be put on the page; show() puts a list in it.
export class StationTable
{
  constructor(columns)
  {
    this.columns = columns;

    // The rows by the id of their station: { element, parts }, where parts
    // are the parts of the station the cells show, as JSON text.
    this.rows = new Map();

    // The row that stands in for the stations while there are none, or null.
    this.placeholder = null;

    const headRow = createElement("tr");
    for (const column of columns)
    {
      headRow.append(createElement("th", { text: t("stations.column." + column.header) }));
    }
    this.body = createElement("tbody");
    this.element = createElement("table", { className: "stations" },
                                 [createElement("thead", {}, [headRow]), this.body]);
  }

  // Shows the stations of the list, in its order: a row is moved only when
  // it is out of its place, and the rows of the stations gone are taken
  // away. An empty list shows emptyText in the one row of the table.
  show(stations, emptyText)
  {
    if (stations.length === 0)
    {
      this.showPlaceholder(emptyText);
      return;
    }
    if (this.placeholder !== null)
    {
      this.placeholder.remove();
      this.placeholder = null;
    }

    const listed = new Set();
    let next = this.body.firstElementChild;
    for (const station of stations)
    {
      listed.add(station.id);
      const row = this.stationRow(station);
      if (row === next)
      {
        next = next.nextElementSibling;
      }
      else
      {
        this.body.insertBefore(row, next);
      }
    }
    for (const [id, known] of this.rows)
    {
      if (!listed.has(id))
      {
        known.element.remove();
        this.rows.delete(id);
      }
    }
  }

  // The one row of a table without stations: the list is not read yet, or
  // it is empty.
  showPlaceholder(text)
  {
    if (this.placeholder !== null && this.placeholder.textContent === text)
    {
      return;
    }
    this.rows.clear();
    clearElement(this.body);
    const cell = createElement("td", { className: "muted", text: text,
                                       attributes: { colspan: String(this.columns.length) } });
    this.placeholder = createElement("tr", {}, [cell]);
    this.body.append(this.placeholder);
  }

  // The row of a station: a new one for a new station, else its row with
  // the cells whose part changed made again.
  stationRow(station)
  {
    const parts = this.columns.map((column) => JSON.stringify(column.part(station)));
    const known = this.rows.get(station.id);
    if (known === undefined)
    {
      const element = createElement("tr", { attributes: { "data-station-id": station.id } },
                                    this.columns.map((column) => column.cell(station)));
      this.rows.set(station.id, { element: element, parts: parts });
      return element;
    }
    this.columns.forEach((column, index) =>
    {
      if (parts[index] !== known.parts[index])
      {
        known.element.children[index].replaceWith(column.cell(station));
      }
    });
    known.parts = parts;
    return known.element;
  }
}
