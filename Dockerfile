FROM omnetpp/omnetpp-gui:u18.04-5.5.1

RUN apt-get update && apt-get install -y --no-install-recommends \
	make build-essential diffutils pkg-config ccache clang lld gdb lldb

RUN useradd -m -u 1000 omnet-user

WORKDIR /root/models

ENV PATH="/root/omnetpp/bin:$PATH"

USER omnet-user

