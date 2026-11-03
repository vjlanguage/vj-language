FROM ubuntu:24.04@sha256:68ee22004a9109b44973313b02ff7b1de250f1de0f5ecb628d73f579aaff33ac

ARG TARGETPLATFORM
ARG ZIG_VERSION=0.16.0
ENV DEBIAN_FRONTEND=noninteractive

RUN test "$TARGETPLATFORM" = "linux/amd64"

RUN apt-get update \
    && apt-get install --no-install-recommends -y \
        ca-certificates \
        clang-18=1:18.1.3-1ubuntu1 \
        cmake \
        curl \
        git \
        libc++-18-dev=1:18.1.3-1ubuntu1 \
        libc++abi-18-dev=1:18.1.3-1ubuntu1 \
        make \
        minisign \
        python3 \
        xz-utils \
    && rm -rf /var/lib/apt/lists/*

RUN curl --fail --location --silent --show-error \
        "https://ziglang.org/download/${ZIG_VERSION}/zig-x86_64-linux-${ZIG_VERSION}.tar.xz" \
        --output /tmp/zig.tar.xz \
    && curl --fail --location --silent --show-error \
        "https://ziglang.org/download/${ZIG_VERSION}/zig-x86_64-linux-${ZIG_VERSION}.tar.xz.minisig" \
        --output /tmp/zig.tar.xz.minisig \
    && minisign -Vm /tmp/zig.tar.xz -P 'RWSGOq2NVecA2UPNdBUZykf1CCb147pkmdtYxgb3Ti+JO/wCYvhbAb/U' \
        -x /tmp/zig.tar.xz.minisig \
    && mkdir -p /opt/zig \
    && tar -xJf /tmp/zig.tar.xz --strip-components=1 -C /opt/zig \
    && rm /tmp/zig.tar.xz /tmp/zig.tar.xz.minisig

ENV PATH="/opt/zig:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
ENV VJ_DIRECT_CXX_COMPILER=clang++-18

RUN command -v ldconfig >/dev/null
