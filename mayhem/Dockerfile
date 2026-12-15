# syntax=docker/dockerfile:1.7
# Commit image for valhalla: the org base + valhalla's apt build dependencies; mayhem/build.sh
# builds the sanitized library + fuzz harnesses and a normal-flags self-test.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# valhalla's library dependencies (scripts/install-linux-deps.sh, minus the service/HTTP
# ones this build turns off). The third_party/ submodules come with the checkout.
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
      cmake pkgconf protobuf-compiler libprotobuf-dev libboost-dev zlib1g-dev liblz4-dev \
      libsqlite3-dev libspatialite-dev spatialite-bin libluajit-5.1-dev libgeos-dev libssl-dev libexpat1-dev \
 && rm -rf /var/lib/apt/lists/*

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
