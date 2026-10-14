# Linux arm64 clean-profile VS Code verification image.
# This image is for the real-editor GA gate, not for release packaging.
FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive
ARG NODE_VERSION=20.19.3

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential ca-certificates clang cmake curl git gnupg \
        software-properties-common \
        libc++-dev libc++abi-dev xvfb \
        libasound2 libatk-bridge2.0-0 libatk1.0-0 libc6 libcairo2 \
        libcups2 libdbus-1-3 libdrm2 libgbm1 libglib2.0-0 \
        libgtk-3-0 libnss3 libpango-1.0-0 libx11-6 libx11-xcb1 \
        libxcb1 libxcomposite1 libxdamage1 libxext6 libxfixes3 \
        libxkbcommon0 libxrandr2 wget xz-utils \
    && install -d -m 0755 /etc/apt/keyrings \
    && curl --fail --location https://packages.microsoft.com/keys/microsoft.asc \
        | gpg --dearmor --output /etc/apt/keyrings/microsoft.gpg \
    && chmod a+r /etc/apt/keyrings/microsoft.gpg \
    && printf '%s\n' \
        'deb [arch=arm64 signed-by=/etc/apt/keyrings/microsoft.gpg] https://packages.microsoft.com/repos/code stable main' \
        > /etc/apt/sources.list.d/vscode.list \
    && apt-get update \
    && apt-get install -y --no-install-recommends code \
    && rm -rf /var/lib/apt/lists/*

RUN case "$(dpkg --print-architecture)" in \
        amd64) node_arch=x64 ;; \
        arm64) node_arch=arm64 ;; \
        *) echo "unsupported Linux architecture: $(dpkg --print-architecture)" >&2; exit 1 ;; \
    esac \
    && curl --fail --location --retry 3 \
        --output /tmp/node.tar.xz \
        "https://nodejs.org/dist/v${NODE_VERSION}/node-v${NODE_VERSION}-linux-${node_arch}.tar.xz" \
    && tar -C /usr/local --strip-components=1 -xf /tmp/node.tar.xz \
    && rm -f /tmp/node.tar.xz \
    && node --version \
    && npm --version

RUN curl --fail --location --retry 3 --output /tmp/llvm.sh https://apt.llvm.org/llvm.sh \
    && chmod 755 /tmp/llvm.sh \
    && /tmp/llvm.sh 18 \
    && apt-get install -y --no-install-recommends \
        clang-18 lld-18 llvm-18-dev libc++-18-dev libc++abi-18-dev libunwind-18-dev \
    && rm -rf /var/lib/apt/lists/* /tmp/llvm.sh

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        libgl1-mesa-dev libx11-dev libxcursor-dev libxinerama-dev libxi-dev libxrandr-dev \
    && rm -rf /var/lib/apt/lists/*

ARG ZIG_VERSION=0.16.0

RUN case "$(dpkg --print-architecture)" in \
        amd64) zig_arch=x86_64 ;; \
        arm64) zig_arch=aarch64 ;; \
        *) echo "unsupported Linux architecture: $(dpkg --print-architecture)" >&2; exit 1 ;; \
    esac \
    && curl --fail --location --retry 3 \
        --output /tmp/zig.tar.xz \
        "https://ziglang.org/download/${ZIG_VERSION}/zig-${zig_arch}-linux-${ZIG_VERSION}.tar.xz" \
    && tar -C /opt -xf /tmp/zig.tar.xz \
    && mv "/opt/zig-${zig_arch}-linux-${ZIG_VERSION}" /opt/zig \
    && rm -f /tmp/zig.tar.xz

ENV PATH=/opt/zig:${PATH}
ENV VJ_ZIG=/opt/zig/zig

WORKDIR /workspace
