# Web Interface

> **Status:** the frame of the page and the administrator screen are
> built: `/ui/` shows the top bar with the name and the version of the
> service, the field of the administrator token and the developer menu,
> whose console has the tabs Traffic and Servers; under it, the form
> "Start a station" with its map, where a click picks the point of the
> station, and the table of stations with "Stop"; the map also shows the
> stations ("Administrator Screen" below). The table and the map follow
> the stations by themselves, and a band says when the service does not
> answer ("Live Refresh" below). A switch in the top bar picks the screen
> of a role; the operator screen has the table of stations with a filter
> for problems and the station card with its event log ("Operator
> Screen" below); the driver screen has the map of the stations by
> whether they have a free connector, and the station card with the
> connectors ("Driver Map" below). The texts come by key from
> `locales/en.json` and `locales/uk.json` ("Files" below); the language
> switch in the top bar lists the languages the administrator allows,
> and the administrator screen ends with the section "Languages" that
> sets them ("Languages" below).

## One Application, Screens by Role

The service serves one web application at `/ui/`. Everyone signs in at the
same place; the screens a user sees depend on the role. The page only hides
what a role may not use: every request is still checked by the server
([security.md](security.md)).

| Role | Main screen | Other screens |
|---|---|---|
| Driver | **Map of stations**: free or busy, connector types, power; later the price | Station card with "Start charging"; "My charging": kW, kWh, time, later the cost |
| Mechanic / operator | **Table of all stations** with a filter for faults and `offline` | Station card: connectors, event log, "Finish session" |
| Administrator | Table and map | **Start a station**: choose a profile and a point on the map. **Stop a station.** List of station profiles; later users and settings |

## Map

The map uses **Leaflet** with **OpenStreetMap** tiles: free, no key, plain
JavaScript, fits the page without frameworks. Leaflet 1.9.4 is pinned in
`frontend/vendor/leaflet/`: the script, its style sheet, its images and its
license, unchanged, as they came in the release. The service serves it with
the page (`/ui/vendor/leaflet/leaflet.js`); nothing is fetched from a CDN
at run time. A new version replaces the whole copy.

The page reads only from its own service, with one exception: the map
images (tiles) come from `https://tile.openstreetmap.org/`. Their usage
policy requires the attribution "OpenStreetMap contributors" with a link
to their copyright page, which the map always shows in its corner, in
the language of the page, after the name of Leaflet; the link itself
is the same in every language. The titles of the zoom buttons are in
the language of the page too. Without the network the map stays grey,
but it still takes a click, and the latitude and the longitude can be
typed.

`frontend/map.js` is the only file that uses Leaflet. It gives the screens
functions to draw the map and report a picked point, put the pin at a
point, mark places with a label, mark stations by their state as buttons
that open a card, fit the view to those marks once, and take the map away
when its screen is left. Its points are `latitude` and
`longitude`, as in the API; Leaflet's `lat` and `lng` stay inside the
module. Another map provider can replace Leaflet there without a change of
the screens.

A station gets its place when it is started: `location` with latitude,
longitude and an optional address ([api.md](api.md)).

## Administrator Screen

The first screen that is built, in `frontend/stations.js`. Everything on
it goes through the API with the administrator token; the page repeats the
rules of the fields as hints, and the service decides.

```text
+-------------------------------------------------------------------+
| EV Charging Lab 0.5.0 View [Administrator v] Language [English v] |  top bar
|                                  Token [ *** ]  [Developer]       |
+-------------------------------------------------------------------+
| Start a station                                                   |
|   name [station-01]  profile [AC charger, 2 x Type 2 v]           |
|   latitude [50.4501] longitude [30.5234] address [...]            |
|   A click on the map sets the latitude and the longitude ...      |
|   +-----------------------------------------------------------+   |
|   |  (o) station-01        [pin]                          [+] |   |  map
|   |      online                                           [-] |   |
|   |                                OpenStreetMap contributors |   |
|   +-----------------------------------------------------------+   |
|   [Start]                                                         |
+-------------------------------------------------------------------+
| name        profile      state    connectors       heartbeat      |  table of stations
| station-01  ac-22-type2  online   1 type2 avail.   10:25:00  Stop |
+-------------------------------------------------------------------+
| Traffic | Servers                                                 |  developer console
+-------------------------------------------------------------------+
```

- **Table of stations**: the name (the id in its tooltip), the profile,
  the state of the station, each connector with its number, type and
  state, the time of the last heartbeat in the local time of the browser
  (the UTC time in its tooltip, "none yet" before the first one) and the
  place: the latitude, the longitude and the address under them. Working
  states are green, `offline`, `failed`, `faulted` and `unavailable` red.
  The table follows the stations by itself ("Live Refresh" below); there
  is no button to read it. A line under the form says what the last
  action did, or the error.
- **Start a station**: the name, the profile from the titles of
  `GET /v1/station-profiles` (`ac-22-type2` chosen first, a profile of
  `ocpp2.0.1` marked "cannot be started yet"), the latitude, the
  longitude and the address. The hints give the rules of the fields; the
  name and the address count their length in characters, red over the
  limit. The page sends what was typed: a decimal comma is read as a
  point, an empty latitude or longitude is left out and a text that is
  not a number is sent as text, so the reply of the service names the
  field. "Start" sends `POST /v1/stations`; it is off until the profiles
  are read and while its request runs, so a double click sends one
  request. After `202` the name field is emptied, the table is read again
  and the line says the station is starting, with its id.
- **Map** of the form, under the fields; it opens on Kyiv (50.4501,
  30.5234). A click on the map puts a pin there and fills the latitude and
  the longitude, rounded to 6 digits after the point; the pin can be
  dragged to correct the point, and a screen reader names it "the point
  of the new station", in the language of the page. The fields can still be typed: a typed
  point moves the pin, and a text that is not a point within the ranges
  takes it away. The request is made from the fields, so the form works
  without the map. Every station of the table is a circle on the map in
  the colour of its state, green or red as in the table, grey for the
  rest, with its name and state next to it; the circles are drawn again
  when a station of the table changes its place, name or state. A click
  on a circle does not move the pin. When the map library did not load, the
  place of the map says so, and the point is typed.
- **Stop**: in the row of a station, after a confirmation that names it;
  it sends `DELETE /v1/stations/{id}`, and on `202` the row shows
  `stopping` and its button stays off. The row goes away by itself once
  the program of the station has ended. A row whose station has left the
  list already answers `station_not_found`, and the table is read again.
- **Errors**: the page shows the text of the `code` of the reply
  (`station_name_taken`, `station_limit_reached` ...); without a text for
  the code it shows the `message` of the reply. The text of
  `invalid_request` holds the `message`, which names the field and its
  rule. A 401 shows its text, marks the field of the token and puts the
  cursor there; the table keeps what it showed, and once a token is typed
  (Enter, or leaving the field) the screen is read again. A 401 of the
  poll is written once, and moves the cursor only when it is new and the
  cursor is in no other field.
- Names and addresses from the service are put on the page as text, never
  as HTML; their lengths are counted in characters, not in UTF-16 units.

## Live Refresh

The page learns about the changes of the stations by asking for the
list again; the service sends nothing by itself ([api.md](api.md)).
`frontend/service.js` holds the poll, and the screens watch it.

```text
┌──────────────────┐      answer           ┌────────────────────────────────────┐
│                  │──────────────────────▶│ draw again the cells that changed  │──┐
│                  │                       └────────────────────────────────────┘  │
│                  │                                                               │
│                  │      no answer        ┌────────────────────────────────────┐  │
│                  │──────────────────────▶│ band: No connection to the service │  │
│                  │                       └────────────────────────────────────┘  │
│                  │                                         │                     │
│ GET /v1/stations │                                         ▼                     │
│                  │      tab seen         ┌────────────────────────────────────┐  │
│                  │◀──────────────────────│              wait 2 s              │◀─┘
│                  │                       └────────────────────────────────────┘
│                  │                                         │ tab in the background
│                  │                                         ▼
│                  │   seen again: at once ┌────────────────────────────────────┐
│                  │◀──────────────────────│     wait until the tab is seen     │
└──────────────────┘                       └────────────────────────────────────┘
```

- **Every 2 seconds**, counted from the answer to the previous request,
  so a slow service never gets two requests of the poll at once. A
  request without a whole answer in 5 seconds counts as no answer. A
  start, a stop or a new token asks at once.
- **Background tab**: while the tab is not seen, the poll waits; when it
  is seen again, the list is asked for at once.
- **Only what changed is drawn again**: a new station adds its row, a
  station gone takes its row away, and in the other rows only the cells
  whose part of the station changed are made again. The cursor, a
  selected text and what is typed in the form stay where they are, and
  the marks of the map are drawn again only when a place, name or state
  changed. A list read without an error writes nothing in the line under
  the form, so a screen reader does not read it every 2 seconds; an error
  of the poll is written once and goes away with the next good answer.
- **No connection**: when the service does not answer, or a gateway in
  front of it answers 502, 503 or 504 with a page of its own, a red band
  at the top of the page says so; the table keeps what it showed, and
  the poll goes on. With the first answer the band goes away, and the
  version in the top bar is read again.
- **Traffic**: the requests of the poll with the same path and status
  share one row of the console, with how many there were and since when,
  as long as only requests of the poll came after the first of them. So
  the list and the log of an open station card, which take turns, keep
  one row each. Another request, or another status, starts a new row.

The interval is the one constant `STATIONS_POLL_INTERVAL_MS` of
`frontend/service.js`.

## Operator Screen

Built, in `frontend/operator.js`.

**Role switch.** A switch "View" in the top bar picks the screen:
administrator, operator or driver. It is a view of the page only: it
opens nothing, and the service checks every request with the token of
the top bar ([security.md](security.md)). The choice is kept in the
`sessionStorage` of the tab, so a reload shows the same screen; a new
tab starts with the administrator. Leaving a screen stops what it
watches, and the screen shown next asks for the list at once.

```text
+-------------------------------------------------------------------+
| EV Charging Lab 0.5.0  View [Operator v] Language [English v]     |  top bar
|                                  Token [ *** ]  [Developer]       |
+-------------------------------------------------------------------+
| Operator                                                          |
| Stations   The table follows the stations by itself ...           |
| Show: (o) All stations  ( ) With a problem       1 of 2 shown.    |
| +------------------------------+  +-----------------------------+ |
| | name        state    ...     |  | station-02           Close  | |
| | station-01  online   ...     |  | Profile  ac-22-type2        | |
| | station-02  offline  ...     |  | State    offline            | |
| +------------------------------+  | Connectors                  | |
|                                   |   1 type2 available         | |
|                                   | Event log                   | |
|                                   |   10:26:00 heartbeat lost   | |
|                                   |     online -> offline       | |
|                                   +-----------------------------+ |
+-------------------------------------------------------------------+
```

- **Table of all stations**: the name, the profile, the state, the last
  heartbeat and the connectors, in the colours of the administrator
  table. It follows the poll of the list; only the cells that changed
  are made again.
- **Filter**: all stations, or those with a problem: `offline`,
  `failed`, or a connector `faulted`. A choice changes the table at
  once; with the filter on, a station leaves the table when its problem
  is gone and comes back when it has one. A line next to the filter says
  how many stations are shown of how many, and an empty result says no
  station has a problem.
- **Station card**: the name of a station is a button that opens its
  card, or closes it; it carries `aria-expanded`. The card shows the
  profile, the state, the last heartbeat, each connector with its number,
  type and state, and the event log from `GET /v1/stations/{id}/events`,
  newest first: the time in the local time of the browser (UTC in its
  tooltip), what happened, whether it is about the station or a
  connector, and the state before and after. The cursor goes to the
  title of the card when it opens, and back to the name when "Close"
  closes it.
- **The log follows the station**: only the open card asks for its log,
  once when it opens and then once at each answer of the list, never two
  requests at once; nothing is asked with the card closed. The log is
  drawn again only when it changed. A station that has left the list
  is not asked for: its card keeps the log read last and says the
  station is not in the list any more.
- **Errors**: an error of the poll is written once under the filter; a
  401 marks the token field, and a new token reads the list again. An
  error of the log is written once in the card. While the service does
  not answer, the band of the page says so and the screen keeps what it
  showed.
- **Layout**: from a width of 900 px the card stands next to the table;
  narrower, as on a phone, it comes under it, and a wide table scrolls
  on its own.

## Driver Map

Built, in `frontend/driver.js`; the marks are drawn by `frontend/map.js`.
The main screen of the driver is the map over the whole width.

```text
+-------------------------------------------------------------------+
| EV Charging Lab 0.5.0  View [Driver v] Language [English v]       |  top bar
|                                  Token [ *** ]  [Developer]       |
+-------------------------------------------------------------------+
| Driver                                                            |
| +---------------------------------------------------------------+ |
| |  (2) station-01                  +---------------------------+ | |  map
| |                                  | station-01          Close | | |
| |          [0] station-02          | Station  AC charger, 22 kW| | |  card
| |                                  | Address  Khreshchatyk, 1  | | |
| |   <x> station-03                 | Now      free: 2 of 2     | | |
| |                                  | 1 type2, 22 kW  available | | |
| |                                  +---------------------------+ | |
| +---------------------------------------------------------------+ |
| (2) a free connector  [0] all busy or faulted  <x> no connection  |  legend
| Stations: 3; with a free connector: 1.                            |
| Stations                                                          |
| [ (2) station-01  free connectors: 2 of 2 ]                       |  list
+-------------------------------------------------------------------+
```

- **Marks**: every station of `GET /v1/stations` is a mark of one of
  three kinds. *Free*: the station is `online` and a connector is
  `available`; a green circle with the number of the free connectors.
  *Busy*: the station is `online` and every connector charges or is
  `faulted`; a red square with 0. *No connection*: the station is not
  `online` (it is `offline`, `failed`, `starting` or `stopping`); a grey
  dashed diamond with a cross. The shape and the symbol tell the kind
  without the colour, the name of the station stands next to its mark,
  and a legend under the map says what each mark means. A mark is a
  button that the Tab key reaches; a screen reader reads the name and
  what the mark means.
- **The marks follow the list**: at each answer of the poll a new
  station adds its mark, a station gone takes it away, and a changed
  station changes its mark in place. The view moves once, when the
  first stations are read, so that all of them are seen, but not closer
  than the streets around a single station; after that the map keeps
  the place and the zoom the driver chose. A line under the legend
  counts the stations and those with a free connector.
- **List**: under the map the same stations are buttons with their mark
  and what it means, for a keyboard, a screen reader, or a page whose
  map library did not load; the place of the map then says so.
- **Station card**: a click on a mark, Enter or the space bar on it, or
  a button of the list opens the card of the station; a second press
  closes it, as do "Close" and Escape. The card shows the name, the
  title of the profile, the address as it was sent (any language, emoji
  too; "no address given" without one), what the station means now, and
  each connector with its number, type, power and state. The titles and
  the powers come from `GET /v1/station-profiles`, read once when the
  screen opens; until then the card shows the id of the profile and no
  power. A station without a connection gives the states of its
  connectors as last known. The card follows the list; a station that
  has left the list keeps what its card showed, and the card says so.
  The cursor goes to the title of the card when it opens, and back to
  the mark or the button when it closes.
- **Errors**: an error of the poll is written once under the map; a 401
  marks the token field, and a new token reads the screen again. While
  the service does not answer, the band of the page says so and the map
  keeps what it showed.
- **Layout**: from a width of 900 px the card stands over the top right
  corner of the map. Narrower, as on a phone from 360 px: one column,
  and the open card stays at the bottom of the window over the map and
  the list and scrolls on its own. The buttons of the list and of the
  card are at least 44 px, as are the zoom buttons of the map on a
  narrow window; nothing needs a hover.

## Administrator Token

The administrator types the token in the field of the top bar. The page
keeps it in the `sessionStorage` of the browser tab: it stays after a
reload of the tab, a new tab starts without it, and it is gone when the tab
is closed. The token goes only into the header `Authorization` of the
requests of the page to paths under `/v1/`; it never appears in the
address of the page, in the console or in the log of the service. An empty
field removes the token from the tab.

## Languages

The page is translated into several languages; the administrator decides
which of them users may choose.

```text
 translations in frontend/locales/     en  uk  ru  fr  de     what exists
                                         │   │
 administrator: allowed languages      [en, uk]               what users may pick
                default language        en
                                         │
 driver: language switch               en │ uk                 only the allowed ones
```

- **Translations** are one JSON file per language in `frontend/locales/`:
  `en.json`, `uk.json`, and later `ru.json`, `fr.json`, `de.json`. A new
  language is a new file; the code does not change. English is complete
  first; a missing text in another language falls back to English. The
  name of a file is the ISO 639-1 code of its language, and the file holds
  `"schema_version": 1`; the service lists such files as `available` in
  `GET /v1/languages`, and leaves out, with a line in its log, a file of
  another version, one that is not UTF-8 JSON or one with another name.
- **Allowed languages and the default language** are a setting of the
  service that only the administrator changes (`PUT /v1/languages`,
  [api.md](api.md)); the page reads them with `GET /v1/languages`. The
  first version applies them to all users; a rule per user or per role
  comes with the user list. The service keeps the setting in memory: after
  a restart users may pick `en` and `uk`, and the default is `en`.
- **The language switch** in the top bar shows only the allowed languages,
  each by its own name ("English", "Українська"). The choice of a user is
  kept in the `localStorage` of the browser, for every tab. A language the
  administrator removes from the allowed list falls back to the default
  language, also when it was the choice of the user; the choice is kept,
  and comes back if the language is allowed again. The page reads the
  setting at the start, when the token is typed, when the tab is visible
  again and when the service is back. A new language puts the new texts
  on the whole page at once; the screen is built anew, as on a change of
  the role, so a form half typed starts empty. While the setting cannot be
  read, such as without the token, the page shows the choice of the user,
  or English, and the switch lists only that language.
- **The service answers in English.** An error reply carries a `code`
  ([api.md](api.md)); the page shows the text of that code in the chosen
  language, and the English `message` of the reply when no translation
  exists.
- **The section "Languages"** ends the administrator screen
  (`frontend/languages.js`). It reads `GET /v1/languages` when it is shown
  and when the token is typed, and lists every language that has a file,
  by its name in the language of the page and its code ("Ukrainian
  (uk)"), with a box "allowed for users" next to each and the choice of
  the default language. "Save" sends `PUT /v1/languages`: the languages
  allowed before keep their order, and a language allowed now goes after
  them. The page does not check the setting itself; a setting the service
  refuses, such as a default that is not allowed, shows the text of the
  `invalid_request` of its reply with the message of the service, and
  nothing changes. A saved setting is named under the button, and the
  language switch of the top bar follows it at once:

  ```text
  Languages
  | Language       | Allowed for users | Default |
  | English (en)   |       [x]         |   (o)   |
  | Ukrainian (uk) |       [x]         |   ( )   |
  [Save]
  Saved. Users may pick: English (en), Ukrainian (uk); the default is English (en).
  ```

## Phone

The driver screens work on a phone from the start: one column, large
buttons, no hover-only controls. They grow into a PWA later.

## Developer Menu and Console

A developer menu in the top bar. Its console is a
panel at the bottom of the window, like the developer tools of a browser.

| Item | What it shows |
|---|---|
| Developer console → Traffic | Every request of this page, newest first, the last 200: the time, the method, the path, the status, the bodies of the request and the answer, and a `curl` command to repeat it, with `$EVC_ADMIN_TOKEN` in place of the token; the requests of the poll share one row with their count |
| Developer console → Servers | The service of the page, its health and version from `GET /health`, and a button that asks again; more servers come later |
| Developer console → Stations | Every station connection: messages in and out (boot notification, heartbeats, status, meter values) |
| Station runtime test | Starts one test station with the configured runtime and stops it: shows that `process` or `container` works |
| Service health | `GET /health` of the active server |

Built: the menu with the console and its tabs Traffic and Servers. The
tab Stations, the station runtime test and the health item are planned.

## Order of Work

The screens were built in this order, and all four are built:

1. Administrator: table of stations with "start" and "stop"; the developer
   menu and console.
2. State of every station refreshed without reloading.
3. Map and the driver screens.
4. Operator screens with the event log.

"Start charging" and "My charging" on the driver screens, and "Finish
session" on the operator card, come with the charging sessions.

## Files

The page files live in `frontend/`. The build copies the folder to the
folder `ui` next to the program, at every build; on Windows that is
`out\build\windows-vs2019-release\src\Release\ui`. The service serves
the files from there: `/ui/` is `ui/index.html`, `/ui/app.js` is
`ui/app.js`, and `/ui` is sent to `/ui/` with 301. A file that is not
there, and a path that could leave the folder (`..`, also as `%2e%2e`), is
404; no file outside `ui` is read. The types of the files and the replies
are in [api.md](api.md).

Built now:

```text
frontend/
+-- index.html        the band "no connection", the top bar, the place of
|                     the screen, the console
+-- app.js            start: texts, top bar, console, the band "no
|                     connection", the role switch and the screen of
|                     the role, the language switch
+-- languages.js      the languages users may pick, the choice of the
|                     user, the names of the languages, the section
|                     "Languages" of the administrator screen
+-- driver.js         the driver screen: the map of the stations by
|                     whether they have a free connector, the list of
|                     them, the station card with the connectors
+-- service.js        every HTTP request, the token, the record for Traffic,
|                     the server list with its health, whether the service
|                     answers, the poll of the stations
+-- stations.js       the administrator screen: the form "Start a
|                     station" with its map, the table of stations that
|                     follows the poll, Stop
+-- operator.js       the operator screen: the table of stations with
|                     the filter for problems, the station card with its
|                     event log
+-- stationTable.js   the table of stations whose rows follow the list,
|                     and the cells both screens show
+-- map.js            the map, the only user of Leaflet: draw the map,
|                     pick a point, mark the stations, mark them by
|                     their state as buttons that open a card
+-- ui.js             shared helpers: elements made with text, length in
|                     characters, time of day, clipboard
+-- i18n.js           texts by key, English fallback
+-- console.js        developer menu and console: Traffic and Servers
+-- locales/en.json   the English texts, "schema_version": 1
+-- locales/uk.json   the Ukrainian texts, "schema_version": 1; every key
|                     of en.json, which tools/check.sh checks
+-- styles.css        theme variables and the layout
+-- vendor/leaflet/   unchanged copy of Leaflet 1.9.4: leaflet.js,
                      leaflet.css, images/, LICENSE
```

Whether the console is open, and its tab, are kept in the
`sessionStorage` of the tab, like the token.
