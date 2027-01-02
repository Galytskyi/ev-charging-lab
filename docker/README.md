# docker

Dockerfiles of the images of the project. Each image is built from the
repository root, with the build context limited by `.dockerignore` there,
and carries the label `ev-charging=1`.

| File | Image | What is in it |
|---|---|---|
| `station.Dockerfile` | `ev-charging-station:dev` | The station program `ev-charging-station` alone |

## The Station Image

```bash
umask 077
cmake --preset linux-release
cmake --build --preset linux-release --target ev-charging-station
podman build -f docker/station.Dockerfile -t ev-charging-station:dev .
```

`docker build` takes the same arguments.

- **One stage.** The image copies the program the Linux build made,
  `out/build/linux-release/station/ev-charging-station`; another path is given
  with `--build-arg STATION_PROGRAM=<path in the repository>` and added to
  `.dockerignore`.
- **Base:** `docker.io/library/rockylinux:8-minimal`, written in full, so
  podman does not ask which registry a short name means. The program links
  the C and C++ libraries of the system, so it is built against glibc 2.28
  or older; the package of GitHub Actions is built in Rocky Linux 8
  ([docs/build-and-run.md](../docs/build-and-run.md), "Linux Package of
  GitHub Actions").
- **User.** The minimal image has no `useradd`, so the user `station`
  (uid 10001) and its group are written to `/etc/passwd` and `/etc/group`
  directly.
- **No root.** The program is owned by root with mode `0555`, whatever the
  umask of the build host, and runs as the user `station` (uid 10001).
- **No setting and no secret in the image.** The service gives each
  container the settings of its station as environment variables
  (`EVC_STATION_ID`, `EVC_SERVICE_URL`, `EVC_STATION_TOKEN`,
  `EVC_STATION_PROFILE`, see [docs/station-simulator.md](../docs/station-simulator.md)).
- **Stop.** `podman stop` sends SIGTERM; the station closes its connection
  and ends.

The service starts the containers itself
([docs/architecture.md](../docs/architecture.md), "The container runtime");
by hand, for a look at the image:

```bash
podman run --rm ev-charging-station:dev --version
```
