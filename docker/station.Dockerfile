# The image of the station program, ev-charging-station: one simulated charging
# station in a container. The service starts one container of it for each
# station and gives the settings of the station as environment variables
# (EVC_STATION_ID, EVC_SERVICE_URL, EVC_STATION_TOKEN, EVC_STATION_PROFILE),
# so the image holds no setting and no secret.
#
# The image is built in one stage from the program that the Linux build of
# the project made, from the root of the repository:
#
#   podman build -f docker/station.Dockerfile -t ev-charging-station:dev .
#
# docker build takes the same arguments. The program is taken from
# out/build/linux-release/station/ev-charging-station, or from the path given
# with --build-arg STATION_PROGRAM=<path in the repository>; .dockerignore
# in the root keeps every other file out of the build, so another path is
# added there too. The program links the C and C++ libraries of the
# system, so it must be built against a C library no newer than that of
# the base image (glibc 2.28 of Rocky Linux 8); the workflow
# .github/workflows/package.yml builds it in Rocky Linux 8 itself.
#
# In the image: the program, owned by root and only readable and runnable
# by the others, and a user without the rights of root that runs it.

FROM docker.io/library/rockylinux:8-minimal

LABEL ev-charging=1
LABEL org.opencontainers.image.title="ev-charging-station"
LABEL org.opencontainers.image.description="One simulated charging station of EV Charging Lab"

# The user of the station and its group: no password, no home, no shell.
# The minimal image has no useradd, so the two lines are written to
# /etc/passwd and /etc/group directly.
RUN echo "station:x:10001:10001:station:/nonexistent:/sbin/nologin" >> /etc/passwd \
 && echo "station:x:10001:" >> /etc/group

# The build of the host may leave the program readable by its owner alone,
# so the mode is set here.
ARG STATION_PROGRAM=out/build/linux-release/station/ev-charging-station
COPY --chown=root:root --chmod=0555 ${STATION_PROGRAM} /usr/local/bin/ev-charging-station

USER station:station

# podman stop and docker stop send SIGTERM; the station closes its
# connection and ends.
STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/local/bin/ev-charging-station"]
