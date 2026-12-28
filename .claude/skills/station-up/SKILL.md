---
name: station-up
description: Start one charging station in the running EV Charging Lab service through its API - check /health, send POST /v1/stations with the name, the profile and the point on the map (the centre of Kyiv when the owner names no point), wait up to 30 seconds for the station to be online, show the table of the stations and keep the requests and the status codes, without the token, in out/runs/<date>_station-up/. The token is read only from the environment variable EVC_ADMIN_TOKEN. Use when the owner asks to start or to add a station, for example "start the station station-01 with the profile dc-50-multi", "add a station", "подними станцию station-01", "запусти станцию". Not for starting the service itself (the skill run) and not for stopping a station (the skill station-down).
---

# Station up: start one station from the conversation

The skill starts one station in a service that already runs, by the same
API the web page uses, so the request passes the same checks. It waits
until the station is online and answers with the table of all stations.
It changes no code and no settings.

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
- The fields of the request:
  - `name`: the name the owner gave, as it is. The service allows 1-32
    Latin letters, digits and `-`. Do not change the name, not even its
    case: a wrong name is sent as it is, and the answer shows the error of
    the service;
  - `profile`: the profile the owner named; when none, leave the field
    out, and the service takes `ac-22-type2`;
  - `location`: the point the owner named. Numbers go as they are. A place
    named by words ("in Lviv", "near the railway station of Kyiv") gets
    the coordinates of that place, with the words in `address`, and the
    answer says which numbers were used. No point named: the centre of
    Kyiv, latitude `50.4501` and longitude `30.5234`, without `address`.
- Several stations in one request ("start station-01 and station-02"):
  step 2 once for each, in the same folder of the run, then one answer.
- The shell keeps no variables between two calls: every call names the
  folder of the run in full.

## Steps

### 1. Check the token and the service

```bash
umask 077
if [ -z "${EVC_ADMIN_TOKEN:-}" ]; then
  echo "EVC_ADMIN_TOKEN is not set"
  exit 1
fi
RUN="out/runs/$(date +%Y-%m-%d_%H%M%S)_station-up"
mkdir -p "$RUN"
PORT=${EVC_PORT:-8080}
code=$(curl -s --max-time 5 -o "$RUN/health.json" -w '%{http_code}' \
  "http://127.0.0.1:$PORT/health")
echo "GET /health -> $code $(cat "$RUN/health.json" 2>/dev/null)" \
  | tee "$RUN/requests.txt"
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

- The code is not `200`, or the body has no `"status":"ok"` (`000` means
  nothing listens on the port): the service does not run there. Write the
  summary (step 4) with `Result: not done (the service does not answer on
  port <port>)` and answer that the service must be started first, for
  example with `bash tools/service-start.sh` with the same
  `EVC_ADMIN_TOKEN` in the environment. The skill `run` stops the service
  at its end, so it does not leave one running.
- `200` with `"status":"ok"`: go on. The last line is the folder of the
  run; put it into the next calls.

### 2. Start the station and wait until it is online

Put the folder of the run in the first line, and the body of the request
between the two `EOF` lines: one JSON object, with `"` and `\` inside a
text escaped as `\"` and `\\`. The example is the request "start
station-01 with the profile dc-50-multi" without a point:

```bash
RUN=out/runs/<folder printed by step 1>
PORT=${EVC_PORT:-8080}
cat > "$RUN/request.json" <<'EOF'
{"name": "station-01", "profile": "dc-50-multi", "location": {"latitude": 50.4501, "longitude": 30.5234}}
EOF
url="http://127.0.0.1:$PORT"
auth="Authorization: Bearer $EVC_ADMIN_TOKEN"
code=$(curl -s --max-time 10 -o "$RUN/reply.json" -w '%{http_code}' \
  -H "$auth" -H "Content-Type: application/json; charset=utf-8" \
  --data-binary @"$RUN/request.json" "$url/v1/stations")
echo "POST /v1/stations $(cat "$RUN/request.json") -> $code $(cat "$RUN/reply.json")" \
  | tee -a "$RUN/requests.txt"
id=$(grep -o '"id":"st-[0-9a-f]*"' "$RUN/reply.json" | head -n 1 | cut -d'"' -f4)
state=not-started
waited=0
if [ "$code" = 202 ] && [ -n "$id" ]; then
  # Ask for the station once a second, until it is online or failed, at
  # most 30 times. The first "state" of the body is the state of the
  # station; the states of its connectors come after it.
  while [ "$waited" -lt 30 ]; do
    c=$(curl -s --max-time 5 -o "$RUN/station.json" -w '%{http_code}' \
      -H "$auth" "$url/v1/stations/$id")
    state=$(grep -o '"state":"[a-z_]*"' "$RUN/station.json" | head -n 1 | cut -d'"' -f4)
    echo "GET /v1/stations/$id -> $c $state" >> "$RUN/requests.txt"
    case "$state" in online | failed) break ;; esac
    sleep 1
    waited=$((waited + 1))
  done
fi
echo "station $id: $state after $waited s"
code=$(curl -s --max-time 5 -o "$RUN/stations.json" -w '%{http_code}' \
  -H "$auth" "$url/v1/stations")
echo "GET /v1/stations -> $code" | tee -a "$RUN/requests.txt"
```

Give the call a timeout of 2 minutes (120000 ms). What the lines say:

| `POST` code | Meaning | What to do |
|---|---|---|
| 202 | Started; the line `station ...` gives the state | `online`: done. `failed`: the station did not sign in within 30 s. `starting` after 30 s: not online yet. Say which, and go on to step 3 |
| 400 `invalid_request` | A field breaks a rule: a wrong name, a point out of range, a profile of OCPP 2.0.1 | Step 3, and answer with the `message` of the reply as it is |
| 401 `unauthorized` | `EVC_ADMIN_TOKEN` is not the token of the running service | Skip step 3, it would be refused too; answer that the two tokens differ, without showing either |
| 404 `profile_not_found` | No profile has that id | Step 3, and answer with the ids of the profiles that exist (the command below the table) |
| 409 `station_name_taken` | A station has the name already | Step 3; the table shows it |
| 429 `station_limit_reached` | `EVC_MAX_STATIONS` stations run already | Step 3; a station must be stopped first (the skill `station-down`) |
| 503 `station_runtime_unavailable` | The station program did not start | Step 3; the reason is only in the log of the service, `service.log` of its folder of the run |
| 000 | The service stopped answering | Step 4 with that result |

The ids of the profiles that exist, for the answer to 404
`profile_not_found`:

```bash
curl -s --max-time 5 -H "Authorization: Bearer $EVC_ADMIN_TOKEN" \
  "http://127.0.0.1:${EVC_PORT:-8080}/v1/station-profiles" \
  | grep -o '"id":"[^"]*"' | cut -d'"' -f4
```

### 3. Show the table of the stations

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

### 4. Write the summary

Write `summary.md` in the folder of the run with the Write tool; leave out
what did not happen:

```markdown
# Station up <date and time of the folder>

Result: online | failed | starting after 30 s | refused (<code> <error>, <message>) | not done (<why>)
Service: http://127.0.0.1:<port>, <body of /health>
Request: <body of request.json>
Station: <id>, <state>, <seconds waited> s

<the table of stations.md>

Files: requests.txt (every request and its status code), request.json,
reply.json, station.json, stations.json, stations.md.
```

### 5. Answer the owner

A few lines: the result in one line, the table of the stations, the point
used when the owner named none ("the centre of Kyiv, 50.4501, 30.5234"),
and the folder of the run. For example:
`Station station-01 (st-7f3a, dc-50-multi) is online after 2 s.`, the
table, `Folder: out/runs/2026-12-24_101500_station-up/.`
