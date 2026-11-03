# Native Linux release-verification image. It mirrors the GitHub release lane:
# Ubuntu 22.04, Zig 0.16, and LLVM/LLD 18. Zig is present only to build VJ;
# formal VJ release bundles must not contain the Zig executable.
FROM node:24.14.1-bookworm-slim AS node_runtime

FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive
ARG LLVM_VERSION=18
ARG ZIG_VERSION=0.16.0

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        autoconf automake build-essential ca-certificates clang cmake curl file git gnupg \
        libc++-dev libc++abi-dev libgl1-mesa-dev libsqlite3-dev libtool libx11-dev libxcursor-dev libxinerama-dev libxi-dev libxrandr-dev lsb-release patchelf pkg-config python3 software-properties-common \
        xz-utils zlib1g-dev \
    && curl --fail --location --retry 3 --output /tmp/llvm.sh https://apt.llvm.org/llvm.sh \
    && chmod 755 /tmp/llvm.sh \
    && /tmp/llvm.sh "${LLVM_VERSION}" \
    && apt-get install -y --no-install-recommends \
        clang-${LLVM_VERSION} lld-${LLVM_VERSION} llvm-${LLVM_VERSION}-dev \
        libc++-${LLVM_VERSION}-dev libc++abi-${LLVM_VERSION}-dev libunwind-${LLVM_VERSION}-dev \
    && rm -rf /var/lib/apt/lists/* /tmp/llvm.sh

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

# engine/cpp/direct-code requires CMake >= 3.25; Ubuntu 22.04 ships 3.22.
# Pin the upstream release by checksum, matching the newer CMake on the
# GitHub ubuntu-22.04 runners.
ARG CMAKE_VERSION=3.31.6
RUN case "$(dpkg --print-architecture)" in \
        amd64) cmake_arch=x86_64; cmake_sha256=5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf ;; \
        arm64) cmake_arch=aarch64; cmake_sha256=b4cc788d63112b2749b40627e719eb5d3b8ed8f00c36d77189f4019cfe64bc9e ;; \
        *) echo "unsupported Linux architecture: $(dpkg --print-architecture)" >&2; exit 1 ;; \
    esac \
    && curl --fail --location --retry 3 --output /tmp/cmake.tar.gz \
        "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-${cmake_arch}.tar.gz" \
    && echo "${cmake_sha256}  /tmp/cmake.tar.gz" | sha256sum -c - \
    && tar -C /opt -xzf /tmp/cmake.tar.gz \
    && mv "/opt/cmake-${CMAKE_VERSION}-linux-${cmake_arch}" /opt/cmake \
    && rm -f /tmp/cmake.tar.gz

# Repository acceptance scripts use ripgrep for exact contract assertions.
# Keep it explicit in the clean-machine image instead of relying on host tools.
RUN apt-get update \
    && apt-get install -y --no-install-recommends ripgrep \
    && rm -rf /var/lib/apt/lists/*

# Unversioned clang/clang++ must be LLVM 18: Ubuntu's default clang 14 cannot
# parse the LLVM 18 libc++ headers that /usr/include/c++/v1 resolves to.
ENV PATH=/usr/lib/llvm-18/bin:/opt/cmake/bin:/opt/zig:${PATH}
ENV LLVM_CONFIG=/usr/lib/llvm-18/bin/llvm-config
ENV VJ_ZIG=/opt/zig/zig

# B00 network baselines execute the same Node oracle and benchmark harness on
# macOS and Linux. Copy the pinned runtime instead of installing Ubuntu's
# distribution Node version, whose major version differs across mirrors.
COPY --from=node_runtime /usr/local/ /usr/local/

WORKDIR /workspace
