FROM ghcr.io/omnetpp/omnetpp:u26.04-6.4.0

USER root

RUN apt-get update \
    && apt-get install -y --no-install-recommends git ca-certificates \
    && rm -rf /var/lib/apt/lists/*

RUN git clone --depth 1 --branch v4.6.0 https://github.com/inet-framework/inet.git /opt/inet-4.6.0 \
    && cd /opt/inet-4.6.0 \
    && make makefiles \
    && make MODE=release -j2

WORKDIR /workspace/omnetpp

COPY . .

RUN cd src \
    && opp_makemake -f --deep -KINET_4_6_0_PROJ=/opt/inet-4.6.0 -DINET_IMPORT \
        -I/opt/inet-4.6.0/src -L/opt/inet-4.6.0/src -lINET \
    && make MODE=release -j2
