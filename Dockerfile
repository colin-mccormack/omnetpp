FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

ARG OMNETPP_VERSION=6.4.0
ARG OMNETPP_CORE_SHA256=db8de41f2503772aa627fbd99901078fd7a9db9942df9f284de40f7704053bbb

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates curl git \
    && curl -fsSL "https://github.com/omnetpp/omnetpp/releases/download/omnetpp-${OMNETPP_VERSION}/omnetpp-${OMNETPP_VERSION}-core.tgz" -o /tmp/omnetpp-core.tgz \
    && echo "${OMNETPP_CORE_SHA256}  /tmp/omnetpp-core.tgz" | sha256sum -c - \
    && mkdir -p /opt/omnetpp \
    && tar -xzf /tmp/omnetpp-core.tgz --strip-components=1 -C /opt/omnetpp \
    && rm /tmp/omnetpp-core.tgz \
    && cd /opt/omnetpp \
    && ./install.sh --no-gui --no-build -y \
    && rm -rf /var/lib/apt/lists/*

RUN bash -lc 'source /opt/omnetpp/setenv && cd /opt/omnetpp && ./configure WITH_QTENV=no WITH_OSG=no && make -j2'

RUN git clone --depth 1 --branch v4.6.0 https://github.com/inet-framework/inet.git /opt/inet-4.6.0 \
    && bash -lc 'source /opt/omnetpp/setenv && cd /opt/inet-4.6.0 && make makefiles && make MODE=release -j2'

WORKDIR /workspace/omnetpp

# scripts/run-docker.sh mounts the project read-only and builds a scratch copy
# at runtime, so source, NED, and INI changes do not require an image rebuild.
