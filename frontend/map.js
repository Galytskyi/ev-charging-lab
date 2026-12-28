"use strict";

/*
 * The map of the page: the one file that knows the map library.
 *
 * The map is drawn by Leaflet, whose copy lives in vendor/leaflet/ and is
 * served by the service with the page; index.html loads it as a plain
 * script, before the modules, and it puts itself into window.L. Only this
 * file uses it: the screens call the functions below, so another map
 * library can replace Leaflet without a change of the screens.
 *
 * The map images (tiles) come from the servers of OpenStreetMap,
 * https://tile.openstreetmap.org/, the only address outside the service
 * the page reads. The rules of their use require the line "OpenStreetMap
 * contributors" with a link on the map, so the map always shows it, in
 * the language of the page, after the name of the map library.
 * Without the network the map stays grey, but it still takes a click.
 *
 * A point here is {latitude, longitude}, in degrees, as in the API. Leaflet
 * names them lat and lng; the translation between the two is made only in
 * this file.
 *
 * What a screen calls:
 *
 *   showMap(element, onPick)  draws the map in the element; a click on the
 *                             map, or a drag of its pin, calls onPick(point);
 *                             without onPick the map picks no point
 *   showPickedPoint(point)    puts the pin at the point, or takes it away
 *                             when the point is null or not a valid point
 *   showPlaces(places)        marks the places, each a point with a title,
 *                             a detail and a kind: "ok", "error" or "muted"
 *   showStationMarks(marks, onOpen)
 *                             marks the stations by their state, each mark
 *                             a button that calls onOpen(id)
 *   fitStationMarks()         moves the view so that every mark is seen
 *   focusStationMark(id)      puts the cursor on the mark of a station
 *   removeMap()               takes the map away when its screen is left
 *
 * Every title and detail is put on the map as text, never as HTML.
 */

import { t } from "./i18n.js";
import { createElement } from "./ui.js";

// The tiles of OpenStreetMap and the link of the line its rules require on
// the map. The link, the name of OpenStreetMap, is the same in every
// language; the words around it are translated.
const TILE_URL = "https://tile.openstreetmap.org/{z}/{x}/{y}.png";
const OPEN_STREET_MAP_LINK = "<a href=\"https://www.openstreetmap.org/copyright\">OpenStreetMap</a>";
const TILE_MAX_ZOOM = 19;

// The site of the map library, which the corner of the map names.
const LIBRARY_URL = "https://leafletjs.com";

// The map opens on Kyiv, close enough to see the streets of the city.
const DEFAULT_CENTER = { latitude: 50.4501, longitude: 30.5234 };
const DEFAULT_ZOOM = 12;

// A picked point is rounded to 6 digits after the point: about 0.1 m,
// finer than a click can aim.
const COORDINATE_DIGITS = 6;

// The size of the mark of a place, in pixels.
const PLACE_RADIUS = 8;

// The size of the mark of a station, in pixels: large enough for a finger.
const STATION_MARK_SIZE = 36;

// The closest zoom fitStationMarks() comes to, so that a single station
// is shown with the streets around it.
const FIT_MAX_ZOOM = 15;

// The Leaflet map, the pin of the picked point and the group of the marks
// of the places; null until showMap() draws the map.
let map = null;
let pin = null;
let placeLayer = null;

// The marks of the stations by the id of their station:
// { marker, shown }, where shown is what the mark shows, as JSON text.
const stationMarks = new Map();

// =============================================================================
// Points
// =============================================================================

// Whether a value is a point the map can show: two finite numbers within
// the ranges of a latitude and a longitude.
function isPoint(point)
{
  return point !== null && typeof point === "object" && Number.isFinite(point.latitude) &&
         Number.isFinite(point.longitude) && Math.abs(point.latitude) <= 90 && Math.abs(point.longitude) <= 180;
}

function toLeaflet(point)
{
  return window.L.latLng(point.latitude, point.longitude);
}

// A point of Leaflet as a point of the API. A map dragged around the world
// gives longitudes beyond 180 degrees; wrap() brings them back to -180..180.
function fromLeaflet(latLng)
{
  const wrapped = latLng.wrap();
  const round = (value) => Number(value.toFixed(COORDINATE_DIGITS));
  return { latitude: round(wrapped.lat), longitude: round(wrapped.lng) };
}

// =============================================================================
// Attribution
// =============================================================================

// The corner of the map is HTML for Leaflet. A text of a translation goes
// into it as text: the characters HTML reads as markup become entities.
function escapeHtml(text)
{
  return text.replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

// The line of OpenStreetMap in the language of the page: the sign of
// copyright, then the words of the translation, "{openStreetMap}
// contributors" in English, where {openStreetMap} is the place of the
// link. A translation without that place still gets the link, as the
// rules of the tiles require it.
function tileAttribution()
{
  const words = escapeHtml(t("map.attribution"));
  if (!words.includes("{openStreetMap}"))
  {
    return "&copy; " + OPEN_STREET_MAP_LINK;
  }
  return "&copy; " + words.replace("{openStreetMap}", OPEN_STREET_MAP_LINK);
}

// The name of the map library before the line of OpenStreetMap, a link to
// its site with a title in the language of the page; the prefix Leaflet
// puts there by itself has an English title.
function libraryAttribution()
{
  return "<a href=\"" + LIBRARY_URL + "\" title=\"" + escapeHtml(t("map.libraryTitle")) + "\">Leaflet</a>";
}

// =============================================================================
// Map
// =============================================================================

// Draws the map in the element and answers true, or answers false when the
// map library did not load; the screen then works without the map. The
// element must be on the page and have its size already: Leaflet measures
// it here.
export function showMap(element, onPick)
{
  if (window.L === undefined)
  {
    return false;
  }
  const L = window.L;
  map = L.map(element, { center: toLeaflet(DEFAULT_CENTER), zoom: DEFAULT_ZOOM, zoomControl: false });

  // The buttons + and - of the zoom, whose titles, which a screen reader
  // also reads, are in the language of the page: Leaflet's own are in
  // English. A new language draws the screen, and so the map, anew.
  L.control.zoom({ zoomInTitle: t("map.zoomIn"), zoomOutTitle: t("map.zoomOut") }).addTo(map);
  map.attributionControl.setPrefix(libraryAttribution());
  L.tileLayer(TILE_URL, { maxZoom: TILE_MAX_ZOOM, attribution: tileAttribution() }).addTo(map);
  placeLayer = L.layerGroup().addTo(map);

  // The pin of the picked point, off the map until the first point. It can
  // be dragged to correct the point. Its alt is what a screen reader says
  // of it, its title the tooltip; Leaflet's own alt is the English "Marker".
  pin = L.marker(toLeaflet(DEFAULT_CENTER), {
    draggable: true,
    keyboard: true,
    alt: t("map.pin"),
    title: t("map.pinTitle"),
  });
  if (typeof onPick === "function")
  {
    pin.on("dragend", () => onPick(fromLeaflet(pin.getLatLng())));
    map.on("click", (event) => onPick(fromLeaflet(event.latlng)));
  }
  return true;
}

// Takes the map away, with its pin and its marks, when the screen that
// shows it is left. The functions below then do nothing until showMap()
// draws a map again.
export function removeMap()
{
  if (map === null)
  {
    return;
  }
  map.remove();
  map = null;
  pin = null;
  placeLayer = null;
  stationMarks.clear();
}

// Puts the pin at the point; a point that is null, or not a valid point,
// takes the pin away. The view does not move, so a typed point outside it
// does not pull the map away from where the administrator looks.
export function showPickedPoint(point)
{
  if (map === null)
  {
    return;
  }
  if (!isPoint(point))
  {
    pin.remove();
    return;
  }
  pin.setLatLng(toLeaflet(point));
  if (!map.hasLayer(pin))
  {
    pin.addTo(map);
  }
}

// =============================================================================
// Places
// =============================================================================

// The label of a place: the title on the first line, the detail on the
// second in the colour of its kind. Elements made with text, so a name
// from a service cannot add HTML to the page.
function placeLabel(place)
{
  return createElement("div", { className: "map__label" }, [
    createElement("div", { className: "map__title", text: String(place.title) }),
    createElement("div", { className: place.kind, text: String(place.detail) }),
  ]);
}

// Marks the places on the map in place of the marks shown before. A place
// without a valid point is left out. Each mark is a circle in the colour of
// its kind, with its label shown next to it. A click on a mark is not a
// click on the map: it does not move the pin.
export function showPlaces(places)
{
  if (map === null)
  {
    return;
  }
  placeLayer.clearLayers();
  for (const place of places)
  {
    if (!isPoint(place))
    {
      continue;
    }
    const mark = window.L.circleMarker(toLeaflet(place), {
      radius: PLACE_RADIUS,
      className: "map__place map__place--" + place.kind,
      bubblingMouseEvents: false,
    });
    mark.bindTooltip(placeLabel(place), { permanent: true, direction: "right", offset: [PLACE_RADIUS, 0] });
    mark.addTo(placeLayer);
  }
}

// =============================================================================
// Stations
// =============================================================================

// The icon of a station: a box that Leaflet places on the map, and in it
// the shape of the mark's kind, which CSS draws, with the short symbol
// inside. The shape is an element of its own, as Leaflet moves the box
// with a transform of its own. Made of elements with text, so nothing
// from a service is read as HTML.
function stationIcon(mark)
{
  const selected = mark.selected ? " map__station--selected" : "";
  const shape = createElement("span", { className: "map__station map__station--" + mark.kind + selected }, [
    createElement("span", { className: "map__station-symbol", text: String(mark.symbol) }),
  ]);
  return window.L.divIcon({
    html: shape,
    className: "map__station-icon",
    iconSize: [STATION_MARK_SIZE, STATION_MARK_SIZE],
    iconAnchor: [STATION_MARK_SIZE / 2, STATION_MARK_SIZE / 2],
  });
}

// The label next to a mark: the name of the station.
function stationLabel(mark)
{
  return createElement("div", { className: "map__title", text: String(mark.title) });
}

// Gives the element of a mark what a screen reader says of it. Leaflet
// makes the element of a mark a button that the Tab key reaches.
function describeMark(marker, mark)
{
  const element = marker.getElement();
  if (element)
  {
    element.setAttribute("aria-label", String(mark.description));
    element.setAttribute("aria-pressed", String(Boolean(mark.selected)));
  }
}

// A new mark of a station, which a click, Enter or the space bar opens.
function addStationMark(mark, onOpen)
{
  const marker = window.L.marker(toLeaflet(mark), { icon: stationIcon(mark), keyboard: true });
  marker.bindTooltip(stationLabel(mark), {
    permanent: true,
    direction: "right",
    offset: [STATION_MARK_SIZE / 2, 0],
  });
  marker.on("click", () => onOpen(mark.id));
  marker.addTo(placeLayer);
  marker.getElement().addEventListener("keydown", (event) =>
  {
    if (event.key === "Enter" || event.key === " ")
    {
      event.preventDefault();
      onOpen(mark.id);
    }
  });
  describeMark(marker, mark);
  return marker;
}

// Shows the stations on the map, each a mark by its state. A mark is
//   { id, latitude, longitude, kind, symbol, title, description, selected }
// kind is "free", "busy" or "offline" and gives the shape and the colour
// of the mark; symbol is the short text inside it, title the label next
// to it, description what a screen reader says of it; selected marks the
// station whose card is open. A mark without a valid point is left out.
//
// The marks follow the list from one call to the next: a new station adds
// its mark, a station gone takes its mark away, and a mark whose station
// changed is changed in place, so the cursor on a mark stays there. The
// view of the map does not move: its place and its zoom are the user's.
export function showStationMarks(marks, onOpen)
{
  if (map === null)
  {
    return;
  }
  const listed = new Set();
  for (const mark of marks)
  {
    if (!isPoint(mark))
    {
      continue;
    }
    listed.add(mark.id);
    const shown = JSON.stringify(mark);
    const known = stationMarks.get(mark.id);
    if (known === undefined)
    {
      stationMarks.set(mark.id, { marker: addStationMark(mark, onOpen), shown: shown });
      continue;
    }
    if (known.shown === shown)
    {
      continue;
    }
    // The icon of Leaflet keeps its element when the new icon is of the
    // same kind, so the cursor on it is not lost.
    known.marker.setLatLng(toLeaflet(mark));
    known.marker.setIcon(stationIcon(mark));
    known.marker.setTooltipContent(stationLabel(mark));
    describeMark(known.marker, mark);
    known.shown = shown;
  }
  for (const [id, known] of stationMarks)
  {
    if (!listed.has(id))
    {
      known.marker.remove();
      stationMarks.delete(id);
    }
  }
}

// Moves the view so that every mark of a station is seen, but not closer
// than a street. A screen calls it once, when its first stations come, and
// never as the list follows them, so the user's view stays.
export function fitStationMarks()
{
  if (map === null || stationMarks.size === 0)
  {
    return;
  }
  const points = [...stationMarks.values()].map((known) => known.marker.getLatLng());
  map.fitBounds(window.L.latLngBounds(points),
                { maxZoom: FIT_MAX_ZOOM, padding: [STATION_MARK_SIZE, STATION_MARK_SIZE] });
}

// Puts the cursor on the mark of a station, when it is on the map: the
// card of a station opened from its mark gives the cursor back there.
// Answers whether it did.
export function focusStationMark(id)
{
  const known = stationMarks.get(id);
  const element = known === undefined ? null : known.marker.getElement();
  if (!element)
  {
    return false;
  }
  element.focus();
  return true;
}
