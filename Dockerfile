FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends clang lld libc6-dev ca-certificates curl \
    && ln -s /usr/bin/ld.lld /usr/local/bin/ld && rm -rf /var/lib/apt/lists/*
ENV PATH="/usr/local/bin:/opt/blood:${PATH}"
RUN curl -fsSL --retry 3 https://github.com/anomalyco/blood/releases/download/v0.0.19/blood-0.0.19-linux-x86_64.tar.gz -o /tmp/compiler.tgz \
    && echo "1ed9c1a22f26a5de04901a0cd2ac4e5dc86fc74dc1151231d30cc01f88a1b9c8  /tmp/compiler.tgz" | sha256sum -c - \
    && mkdir -p /opt/blood && tar -xzf /tmp/compiler.tgz -C /opt/blood && rm /tmp/compiler.tgz && blood --version
WORKDIR /work
ENTRYPOINT ["blood"]
