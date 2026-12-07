# syntax=docker/dockerfile:1.7
#
# nzbget commit image. Builds on the org C/C++ base; the upstream CMake build would download
# Boost, rapidyenc and par2cmdline-turbo with FetchContent at configure time, so those are fetched
# once here from pinned sources into /opt/toolchains/deps/<name>-<version>/src and build.sh points
# FETCHCONTENT_SOURCE_DIR_<NAME> at them with FETCHCONTENT_FULLY_DISCONNECTED=ON (offline re-run).
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

USER root
# unrar (Debian non-free) and 7zip are what upstream's CI installs for its tests: the
# DupeMatcher/DirectUnpack (unrar) and ArchiveProcessor (7z) cases silently "pass" without them.
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    for f in /etc/apt/sources.list /etc/apt/sources.list.d/debian.sources; do \
      [ -f "$f" ] && sed -i -E 's/^(deb .* main|Components: main)$/\1 non-free/' "$f"; \
    done ; \
    apt-get update && apt-get install -yq --no-install-recommends \
        libxml2-dev libssl-dev zlib1g-dev pkg-config ninja-build cmake git ca-certificates curl \
        unrar 7zip \
 && rm -rf /var/lib/apt/lists/*

# Pinned to the versions upstream's cmake/{boost,rapidyenc,par2-turbo}.cmake declare.
ARG BOOST_VER=1.92.0
ARG BOOST_SHA256=e2a814b3a158ab482c7a3d330f8bf5a7a8423d258a4e2fb396996e00fcee2111
ARG RAPIDYENC_TAG=v1.1.1-20261021
ARG RAPIDYENC_SHA=1b87fcde18a544fe44b694d6ffcfe6f1a82e962b
ARG PAR2_TAG=v1.5.0-20261005
ARG PAR2_SHA=4aa390514d0236c00810f2a74f4435b6fff5df37
RUN d=/opt/toolchains/deps/boost-${BOOST_VER} && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/boost.tgz \
      https://github.com/boostorg/boost/releases/download/boost-${BOOST_VER}/boost-${BOOST_VER}-b2-nodocs.tar.gz \
 && echo "${BOOST_SHA256}  /tmp/boost.tgz" | sha256sum -c - \
 && tar -xzf /tmp/boost.tgz --strip-components=1 -C "$d/src" && rm /tmp/boost.tgz \
 && for spec in "rapidyenc-${RAPIDYENC_TAG} https://github.com/nzbgetcom/rapidyenc.git ${RAPIDYENC_SHA}" \
                "par2-turbo-${PAR2_TAG} https://github.com/nzbgetcom/par2cmdline-turbo.git ${PAR2_SHA}"; do \
      set -- $spec; s=/opt/toolchains/deps/$1/src; \
      git init -q "$s" && git -C "$s" fetch -q --depth 1 "$2" "$3" && git -C "$s" checkout -q FETCH_HEAD \
      && test "$(git -C "$s" rev-parse HEAD)" = "$3" && rm -rf "$s/.git"; \
    done \
 && chmod -R a+rX,go-w /opt/toolchains/deps

# rapidyenc is a dependency, not the target: prebuild it UNinstrumented (same options as upstream's
# cmake/rapidyenc.cmake, -g -gdwarf-3) so build.sh links this lib instead of the sanitized copy the
# nzbget build would make (its bundled crcutil does deliberate misaligned placement-new at init).
RUN d=/opt/toolchains/deps/rapidyenc-${RAPIDYENC_TAG} && mkdir -p "$d/lib" /tmp/ry \
 && cmake -S "$d/src" -B /tmp/ry -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_FLAGS="-g -gdwarf-3" -DCMAKE_CXX_FLAGS="-g -gdwarf-3" \
      -DDISABLE_SHARED=ON -DDISABLE_TOOL=ON -DDISABLE_ENCODE=ON -DDISABLE_DECODE=OFF -DDISABLE_CRC=OFF \
      -DDISABLE_AVX256=OFF -DDISABLE_CRCUTIL=OFF \
 && cmake --build /tmp/ry --target rapidyenc_static -j"$(nproc)" \
 && cp "$(find /tmp/ry -name librapidyenc.a)" "$d/lib/" && rm -rf /tmp/ry && chmod -R a+rX,go-w "$d"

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
