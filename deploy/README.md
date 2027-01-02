# deploy

Deployment of the service to a Linux host.

## Target Host

| | |
|---|---|
| System | Linux (RHEL, Ubuntu or another) |
| Containers | Podman 4+ or Docker; Podman's `docker` emulation works too |
| Project folder | `~/ev-charging`, mode `700` |

## Rules

- **Everything of the project lives in `~/ev-charging`.** Nothing is written
  to other folders of the host, so the whole project is removed with one
  command:

  ```bash
  rm -rf ~/ev-charging
  ```

  Containers, images and networks of the project carry the label
  `ev-charging=1`, so they are removed with it:

  ```bash
  podman ps -aq --filter label=ev-charging=1 | xargs -r podman rm -f
  podman images -q --filter label=ev-charging=1 | xargs -r podman rmi -f
  podman network ls -q --filter label=ev-charging=1 | xargs -r podman network rm
  ```

- **Every script sets `umask 077` first**, and the project folder stays
  `700`, so new files are never open to other users.
- **Other services of the host are not touched.**
- **Scripts work on any Linux**: RHEL, Ubuntu and others. They use only POSIX
  shell features and check for `podman` or `docker`, whichever exists.

## Planned Layout of the Project Folder

```text
~/ev-charging/
+-- README.txt        what the folder is and how to remove it
+-- bin/              the service binary
+-- ui/               the web pages
+-- config/           settings (tokens are readable only by the owner)
+-- logs/             service logs
```

## Stations as Containers

On the host the service runs every station as a container of the image
`ev-charging-station`, through `podman` or `docker` (`EVC_CONTAINER_COMMAND`,
`podman` by default). What it puts on the host:

| What | Name | Label |
|---|---|---|
| Image of the station, built on the host | `ev-charging-station:dev` (`EVC_STATION_IMAGE`) | `ev-charging=1` |
| Network of the stations, made at the first start | `evc-stations` | `ev-charging=1` |
| One container for each station | `evc-<id of the station>` | `ev-charging=1` |

The image is built from the project folder after the Linux build, and is
never pulled from a registry:

```bash
umask 077
cd ~/ev-charging/<folder of the repository>
podman build -f docker/station.Dockerfile -t ev-charging-station:dev .
```

The containers publish no port to the host: a station connects to the
service at `host.containers.internal`, the name podman gives a container
for its host; the service names it in every run with
`--add-host host.containers.internal:host-gateway`, so it works with docker
too. Each container has at most 64 MB of memory and half a
processor. When the service stops, it stops and removes its containers;
the image and the network stay until the cleanup of "Rules" above.

The host may have a system GCC older than the project needs (GCC 11 or
newer). The service and the station program are then built in a build
container or with `gcc-toolset`, and against a C library no newer than
glibc 2.28 of the base image of the station. The package of GitHub
Actions is built that way, in Rocky Linux 8, and holds the image already
built ([docs/build-and-run.md](../docs/build-and-run.md), "Linux Package of
GitHub Actions").

The first run of the containers on a host is checked by hand, with the
owner's permission: build the image and the service, start the service,
`POST /v1/stations`, see the station `online` in `GET /v1/stations` within
10 seconds, stop the service, and remove everything with the label
`ev-charging=1`.
