# frontend

Web pages served by the service at `/ui/`: HTML, CSS and JavaScript ES
modules without frameworks. The pages call only the documented HTTP API,
and every file a page needs lives here, the libraries in `vendor/` too.
The one thing read from another server is the map images (tiles) of
OpenStreetMap, `https://tile.openstreetmap.org/`.

The build copies this folder to the folder `ui` next to the program, and
the service serves the files from there.

| File | What it does |
|---|---|
| `index.html` | The page: the band "no connection", the top bar with the role switch, the place of the screen of the role, the developer console |
| `app.js` | The start: loads the texts, fills the top bar, builds the console, shows the band while the service does not answer, shows the screen of the role chosen in the switch, puts the language chosen in the language switch on the whole page |
| `languages.js` | The languages users may pick (`GET /v1/languages`), the choice of the user kept in the browser, the language the page shows, the names of the languages, and the section "Languages" of the administrator screen that sets them (`PUT /v1/languages`) |
| `service.js` | The only place of HTTP requests: the token for `/v1/`, the API errors, the record of every request, the server list, whether the service answers, the poll of `GET /v1/stations` every 2 seconds |
| `stations.js` | The stations of the administrator screen: the table that follows the poll, the start and the stop of a station, the map of the start form |
| `driver.js` | The driver screen: the map of the stations by whether they have a free connector, the list of them, the station card with the connectors, their power and state |
| `operator.js` | The operator screen: the table of all stations with the filter for problems, the station card with its connectors and event log |
| `stationTable.js` | A table of stations whose rows follow the list and change only what changed, and the cells of the state, the heartbeat and the connectors |
| `map.js` | The map: the only file that uses Leaflet; draws the map, picks a point, marks the stations, marks them by their state as buttons that open a card, takes the map away with its screen |
| `ui.js` | Shared helpers: elements made with text, length in characters, time of day, clipboard |
| `i18n.js` | The texts of the page by key, with English as the fallback |
| `console.js` | The developer menu and console with the tabs Traffic and Servers |
| `locales/en.json` | The English texts, `"schema_version": 1` |
| `locales/uk.json` | The Ukrainian texts: every key of `en.json`, which `tools/check.sh` checks |
| `styles.css` | The theme variables and the layout |
| `vendor/leaflet/` | An unchanged copy of Leaflet 1.9.4 with its license; a new version replaces the whole copy |
