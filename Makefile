# Lily58 ZMK firmware. Every command runs inside the Docker image built from
# ./Dockerfile, so local builds and CI use the same toolchain. The repo root is
# the west workspace: zmk/, zephyr/ and modules/ are fetched per config/west.yml.

IMAGE := lily58-zmk-build
BOARD := nice_nano//zmk

# target -> shield and output file name
# nice_view_lite is this repo's own display layout (display/boards/shields).
SHIELD_left  := lily58_left nice_view_adapter nice_view_lite
SHIELD_right := lily58_right nice_view_adapter nice_view_lite
SHIELD_reset := settings_reset
OUT_left  := lily58_left
OUT_right := lily58_right
OUT_reset := settings_reset
TARGETS := left right reset

WS := /workspace
DOCKER_OPTS := --rm --user $(shell id -u):$(shell id -g) \
	-e HOME=$(WS)/.build/home -e GH_TOKEN \
	-e GIT_CONFIG_COUNT=1 -e GIT_CONFIG_KEY_0=safe.directory -e GIT_CONFIG_VALUE_0='*' \
	-v $(CURDIR):$(WS) -w $(WS)
RUN := mkdir -p .build/home && docker run $(DOCKER_OPTS) $(IMAGE)

.PHONY: all help image init sync bump draw shell clean $(TARGETS)

all: $(TARGETS) ## Build all firmware into firmware/ (PRISTINE=1 for a clean build)

help: ## List targets
	@grep -E '^[a-z][a-z ]*:.*## ' $(MAKEFILE_LIST) | sed 's/:.*## /\t/' | expand -t 14

image: ## Build the Docker build environment (cached; ~instant when unchanged)
	@docker build -q -t $(IMAGE) - < Dockerfile >/dev/null

.west/config: | image
	$(RUN) west init -l config

# Re-sync whenever the manifest changes (e.g. after `make bump`).
.build/west.stamp: config/west.yml | .west/config image
	$(RUN) sh -c 'west update --fetch-opt=--filter=blob:none && west zephyr-export'
	@touch $@

init: .build/west.stamp ## Set up the workspace (also runs automatically on first build)

sync: image .west/config ## Force re-sync of zmk/, zephyr/, modules/ to the pins
	@touch config/west.yml
	@$(MAKE) --no-print-directory .build/west.stamp

left: ## Build the left half
right: ## Build the right half
reset: ## Build settings_reset (wipes BLE bonds/split pairing when flashed)
$(TARGETS): image .build/west.stamp
	$(RUN) west build $(if $(PRISTINE),-p) -s zmk/app -d .build/$@ -b $(BOARD) -- \
		-DZMK_CONFIG=$(WS)/config -DZMK_EXTRA_MODULES=$(WS)/display -DSHIELD="$(SHIELD_$@)"
	@mkdir -p firmware && cp .build/$@/zephyr/zmk.uf2 firmware/$(OUT_$@).uf2
	@echo "-> firmware/$(OUT_$@).uf2"

draw: draw/lily58.svg ## Render the keymap to draw/lily58.svg (keymap-drawer)

# Physical layout comes from the pinned ZMK checkout, so drawing works offline.
draw/lily58.svg: config/lily58.keymap draw/config.yaml .build/west.stamp | image
	$(RUN) sh -c 'keymap -c draw/config.yaml parse -c 12 -z config/lily58.keymap > draw/lily58.yaml \
		&& keymap -c draw/config.yaml draw -d zmk/app/dts/layouts/kata0510/lily58.dtsi draw/lily58.yaml -o $@'

bump: image ## Move every pin in config/west.yml to the head of its tracked ref
	@token="$${GH_TOKEN:-$$(gh auth token 2>/dev/null)}"; \
	if [ -n "$$token" ]; then export GH_TOKEN="$$token"; fi; \
	$(RUN) pin-west bump --manifest config/west.yml

shell: image ## Interactive shell in the build environment
	mkdir -p .build/home && docker run -it $(DOCKER_OPTS) $(IMAGE) bash

clean: ## Remove build output and caches (keeps the fetched workspace)
	rm -rf .build firmware
