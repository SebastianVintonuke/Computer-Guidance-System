# Entry points of every system. Usage: make help, make flash BOARD=<env>
BOARD ?= pico2
PORT ?= /dev/ttyACM0
PIO ?= $(shell command -v pio 2>/dev/null || echo $(HOME)/.platformio/penv/bin/pio)
PIO_RUN = $(PIO) run -d firmware -e $(BOARD)
CGS = node --disable-warning=ExperimentalWarning tools/src/cli.ts
SIM = firmware/.pio/build/sim/program
SEED ?= 1

.PHONY: help build flash monitor dev sim viewer size test clean

help:
	@echo "make build    compile firmware for BOARD (default: $(BOARD))"
	@echo "make flash    compile and upload"
	@echo "make monitor  show the board's log, decoded (PORT=$(PORT))"
	@echo "make dev      flash, then monitor"
	@echo "make sim      simulate a flight on the PC and show its log, decoded (SEED=$(SEED))"
	@echo "make viewer   start the web viewer"
	@echo "make size     show RAM and flash usage"
	@echo "make test     run the tests of the firmware, the decoder and the viewer"
	@echo "make clean    remove build output for BOARD"

build:
	$(PIO_RUN)

flash:
	$(PIO_RUN) -t upload

# The port carries the binary log. It must be in raw mode before the header arrives, so stty and cat
# share one open of the port.
monitor:
	@until [ -e $(PORT) ]; do sleep 0.1; done
	@(stty raw -echo; exec cat) < $(PORT) | $(CGS) decode -

# The port disappears for a moment while the board restarts after the upload.
dev: flash
	@sleep 1
	@$(MAKE) --no-print-directory monitor

# The build's output goes to stderr, so that stdout can be filtered with a pipe.
sim:
	@$(PIO) run -d firmware -e sim -s >&2
	@$(SIM) $(SEED) | $(CGS) decode -

viewer: viewer/node_modules
	npm --prefix viewer run dev

viewer/node_modules: viewer/package.json viewer/package-lock.json
	npm --prefix viewer install
	@touch $@

size:
	$(PIO_RUN) -t size

test: viewer/node_modules
	python3 shared/generate_constants.py --check
	$(PIO) test -d firmware -e native
	$(PIO) run -d firmware -e sim -s
	npm --prefix tools test --silent
	npm --prefix viewer test --silent

clean:
	$(PIO_RUN) -t clean
