FROM debian:trixie

ENV DEBIAN_FRONTEND=noninteractive \
    VCPKG_ROOT=/opt/vcpkg \
    PATH="/opt/vcpkg:${PATH}"

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    cmake \
    curl \
    git \
    ninja-build \
    pkg-config \
    python3 \
    python3-dev \
    python3-pip \
    python3-venv \
    tar \
    unzip \
    zip \
    # Common vcpkg port build tools (python3 / libxcrypt / etc.)
    autoconf \
    autoconf-archive \
    automake \
    bison \
    flex \
    libtool \
    && rm -rf /var/lib/apt/lists/*

# Bootstrap vcpkg
RUN git clone https://github.com/microsoft/vcpkg.git "${VCPKG_ROOT}" \
    && "${VCPKG_ROOT}/bootstrap-vcpkg.sh" -disableMetrics

WORKDIR /src/Polyglot
COPY . .

RUN --mount=type=cache,target=/root/.cache/vcpkg/archives \
    --mount=type=cache,target=/opt/vcpkg/downloads \
    cmake -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" \
    -DCMAKE_CXX_SCAN_FOR_MODULES=OFF \
    -DBUILD_TESTS=ON \
    && cmake --build build --target PolyglotTest --parallel "$(nproc)"

CMD ["./build/PolyglotTest"]
