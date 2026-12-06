# Build environment for this repo. `make` runs every command in this image,
# locally and in CI, so both use the exact same toolchain. Dependabot bumps the
# pinned digests; move the zmk-build-arm tag together with the Zephyr pin in
# config/west.yml.
FROM astral/uv:0.13.13@sha256:b22461f453ec935bce4a4c3f81f6a0b108868936a28d19ba268187a561bb27af AS uv

FROM zmkfirmware/zmk-build-arm:4.1@sha256:edb1c953438c6f720ddb79c3762f3972013b7fbbaf4fff3592fc869983e7afc5

# Python tools via uv: pin-west needs Python >= 3.13 but the ZMK image ships
# 3.12, so uv provides one (each tool gets its own isolated venv).
ARG PIN_WEST_VERSION=0.4.0
ARG KEYMAP_DRAWER_VERSION=0.23.0
ENV UV_PYTHON_INSTALL_DIR=/opt/uv/python \
    UV_TOOL_DIR=/opt/uv/tools \
    UV_TOOL_BIN_DIR=/usr/local/bin
COPY --from=uv /uv /usr/local/bin/uv
RUN uv tool install --python 3.13 "pin-west==${PIN_WEST_VERSION}" \
 && uv tool install --python 3.13 "keymap-drawer==${KEYMAP_DRAWER_VERSION}"
