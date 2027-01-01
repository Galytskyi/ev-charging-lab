---
name: station-down
description: Stop charging stations in the running EV Charging Lab service through its API - check /health, find the station by its name in GET /v1/stations, send DELETE /v1/stations/{id}, wait until it is gone from the list, show the table of the stations and keep the requests and the status codes, without the token, in out/runs/<date>_station-down/. Stopping all stations happens only after the owner confirms it. The token is read only from the environment variable EVC_ADMIN_TOKEN. Use when the owner asks to stop or to remove a station, for example "stop station-01", "remove all stations", "опусти station-01", "опусти все станции". Not for stopping the service itself (the skill run) and not for starting a station (the skill station-up).
---

# Station down: stop stations from the conversation

The skill stops stations of a service that already runs, by the same API
the web page uses, so the requests pass the same checks. A station is
named by its name; the skill finds its id in the list, stops it, waits
until it leaves the list and answers with the table of the stations that
are left. It changes no code and no settings.

## Rules

- The service must run already, on `http://127.0.0.1:$EVC_PORT` (port 8080
  when `EVC_PORT` is not set). The skill never starts or stops the service:
  when `/health` does not answer, it says so and stops.
- The token is read only from the environment variable `EVC_ADMIN_TOKEN`,
  and only inside the header of `curl`:
  `-H "Authorization: Bearer $EVC_ADMIN_TOKEN"`. The value is never
  printed, never written to a file, never shown in an answer, and the
  owner is never asked to paste it into the conversation. No `curl -v`, no
  `set -x`, no `echo` of the variable or of the header.
- The variable is empty or not set: stop before any request (step 1) and
  tell the owner how to set it.
- Only a station whose name is exactly the name the owner gave is stopped
  without a question. Names that only look alike are offered, never
  stopped: the owner picks.
- All stations ("stop all", «опусти все») are stopped only after the owner
  confirms the list in the conversation. Ask, end the turn, and go on only
  after a clear yes ("yes", "да"); anything else stops nothing.
- The shell keeps no variables between two calls: every call names the
  folder of the run in full.

## Steps

### 1. Check the token and the service, read the list

```bash
umask 077
if [ -z "${EVC_ADMIN_TOKEN:-}" ]; then
  echo "EVC_ADMIN_TOKEN is not set"
  exit 1
fi
RUN="out/runs/$(date +%Y-%m-%d_%H%M%S)_station-down"
mkdir -p "$RUN"
PORT=${EVC_PORT:-8080}
url="http://127.0.0.1:$PORT"
code=$(curl -s --max-time 5 -o "$RUN/health.json" -w '%{http_code}' "$url/health")
echo "GET /health -> $code $(cat "$RUN/health.json" 2>/dev/null)" \
  | tee "$RUN/requests.txt"
if [ "$code" = 200 ]; then
  code=$(curl -s --max-time 5 -o "$RUN/stations.json" -w '%{http_code}' \
    -H "Authorization: Bearer $EVC_ADMIN_TOKEN" "$url/v1/stations")
  echo "GET /v1/stations -> $code" | tee -a "$RUN/requests.txt"
fi
echo "$RUN"
```

- `EVC_ADMIN_TOKEN is not set`: nothing was sent and no folder was made.
  Answer the owner with what to do, and stop:

  > The skill needs the administrator token of the running service in the
  > environment variable `EVC_ADMIN_TOKEN`. Set it in the shell before
  > the assistant starts (`export EVC_ADMIN_TOKEN=...` in Git Bash, then
  > start the assistant from that shell), or in the section `env` of
  > `.claude/settings.local.json`, which is not in git, and open a new
  > session. The service must be started with the same value. Do not
  > paste the token into the conversation.

- `/health` is not `200` with `"status":"ok"` (`000` means nothing
  listens on the port): write the summary (step 5) with `Result: not done
  (the service does not answer on port <port>)` and answer that the
  service must be started first, for example with
  `bash tools/service-start.sh` with the same `EVC_ADMIN_TOKEN` in the
  environment.
- `GET /v1/stations -> 401`: `EVC_ADMIN_TOKEN` is not the token of the
  running service. Write the summary with that result and answer that the
  two tokens differ, without showing either.
- `GET /v1/stations -> 200`: go on. The last line is the folder of the
  run; put it into the next calls.

### 2. Find the stations to stop

Put the folder of the run in the first line and the name the owner gave
in the second, as it is; for "all stations" put `*`:

```bash
RUN=out/runs/<folder printed by step 1>
NAME='station-01'
python -X utf8 -c '
import json, sys
stations = json.load(open(sys.argv[1], encoding="utf-8"))["stations"]
name = sys.argv[2]
def line(kind, s):
    print(kind, s["id"], s["name"], s["state"])
if name == "*":
    for s in stations:
        line("all", s)
else:
    exact = [s for s in stations if s["name"] == name]
    for s in exact:
        line("exact", s)
    if not exact:
        # Alike: one name holds the other, letters compared without case.
        n = name.lower()
        for s in stations:
            if n in s["name"].lower() or s["name"].lower() in n:
                line("alike", s)
print("stations in the list:", len(stations))
' "$RUN/stations.json" "$NAME" | tee "$RUN/match.txt"
```

Each line is `<kind> <id> <name> <state>`. What to do:

| Lines | What to do |
|---|---|
| One `exact` | Go on to step 3 with its id |
| No `exact`, one or more `alike` | Ask the owner which one, naming each with its id and state; stop nothing, end the turn. After the answer, step 3 with the id picked |
| Only `stations in the list` | No station has the name: step 4 to show the table, and answer that there is no such station |
| `all` lines | Ask: "Stop all <n> stations: <name> (<id>), ...? Answer yes to stop them." and end the turn. After a yes, step 3 with every id of those lines. Any other answer: stop nothing, and say so |
| No `all` line for `*` | The list is empty: nothing to stop; step 4 and answer so |

A station already `stopping` is stopped all the same: its `DELETE`
answers 409 `station_busy`, and step 3 waits for it like for the others.

### 3. Stop the stations and wait until they are gone

Put the folder of the run in the first line and the ids, separated by
spaces, in the second:

```bash
RUN=out/runs/<folder printed by step 1>
IDS='st-7f3a'
PORT=${EVC_PORT:-8080}
url="http://127.0.0.1:$PORT"
auth="Authorization: Bearer $EVC_ADMIN_TOKEN"
for id in $IDS; do
  code=$(curl -s --max-time 10 -o "$RUN/reply.json" -w '%{http_code}' \
    -X DELETE -H "$auth" "$url/v1/stations/$id")
  echo "DELETE /v1/stations/$id -> $code $(cat "$RUN/reply.json")" \
    | tee -a "$RUN/requests.txt"
done
# Ask for every station once a second until each answers 404, at most
# 30 times: a station leaves the list only once its program has ended,
# which takes about two seconds, at most about ten.
left=$IDS
waited=0
while [ -n "$left" ] && [ "$waited" -lt 30 ]; do
  sleep 1
  waited=$((waited + 1))
  still=
  for id in $left; do
    c=$(curl -s --max-time 5 -o /dev/null -w '%{http_code}' \
      -H "$auth" "$url/v1/stations/$id")
    echo "GET /v1/stations/$id -> $c" >> "$RUN/requests.txt"
    [ "$c" = 404 ] || still="$still $id"
  done
  left=${still# }
done
echo "after $waited s still in the list: ${left:-none}"
code=$(curl -s --max-time 5 -o "$RUN/stations.json" -w '%{http_code}' \
  -H "$auth" "$url/v1/stations")
echo "GET /v1/stations -> $code" | tee -a "$RUN/requests.txt"
tasklist //FI "IMAGENAME eq ev-charging-station.exe" //NH | tee "$RUN/processes.txt"
echo "station programs running: $(grep -c ev-charging-station.exe "$RUN/processes.txt")"
```

Give the call a timeout of 2 minutes (120000 ms). What the lines say:

- `DELETE ... -> 202` with `"state":"stopping"`: the stop has begun.
  `409` `station_busy`: it was stopping already. `404`
  `station_not_found`: it was gone already. Another code: say it with the
  `message` of the reply.
- `still in the list: none`: every station is gone. An id left after 30 s
  is still `stopping`; name it in the answer.
- The last lines are the station programs that still run on this machine
  (`INFO: No tasks are running ...` when none) and their number. When
  only this service runs stations, the number is the number of stations
  left in the list.

### 4. Show the table of the stations

```bash
RUN=out/runs/<folder printed by step 1>
python -X utf8 -c '
import json, sys
body = json.load(open(sys.argv[1], encoding="utf-8"))
rows = [["Name", "Id", "Profile", "State", "Latitude", "Longitude", "Address"],
        ["---"] * 7]
for s in body["stations"]:
    p = s["location"]
    rows.append([s["name"], s["id"], s["profile"], s["state"],
                 str(p["latitude"]), str(p["longitude"]), p["address"] or "-"])
for r in rows:
    print("| " + " | ".join(c.replace("|", "\\|") for c in r) + " |")
if len(rows) == 2:
    print("No stations.")
' "$RUN/stations.json" | tee "$RUN/stations.md"
```

The table is Markdown: put it into the answer as it is.

### 5. Write the summary

Write `summary.md` in the folder of the run with the Write tool; leave out
what did not happen:

```markdown
# Station down <date and time of the folder>

Result: stopped <names> | still stopping after 30 s (<ids>) | not found (<name>) | asked, nothing stopped yet | not confirmed, nothing stopped | not done (<why>)
Service: http://127.0.0.1:<port>, <body of /health>
Asked for: <the name, or all stations>
Stopped: <id> <name>, ... ; gone after <seconds> s
Station programs running: <the number of the last line of step 3>

<the table of stations.md>

Files: requests.txt (every request and its status code), stations.json,
match.txt, reply.json, processes.txt, stations.md.
```

When the skill asked the owner and ended the turn, write the summary with
`asked, nothing stopped yet`, and after the answer write it once more in
the same folder with the result.

### 6. Answer the owner

A few lines: the result in one line, the table of the stations that are
left, and the folder of the run. For example:
`Station station-01 (st-7f3a) is stopped and gone from the list after 2 s; no station program is left.`,
the table, `Folder: out/runs/2026-12-24_101800_station-down/.`
