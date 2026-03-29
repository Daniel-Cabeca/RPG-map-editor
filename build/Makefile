ROOT_DIR   := $(abspath ..)
BUILD_DIR  := $(abspath .)
SERVER_DIR := $(ROOT_DIR)/src/server
CLIENT_DIR := $(ROOT_DIR)/src/client
TEST_DIR   := $(ROOT_DIR)/test
UNAME_S    := $(shell uname -s)

CMAKE      ?= cmake
BUILD_TYPE ?= Debug

SERVER_BUILD_DIR := $(BUILD_DIR)/server
CLIENT_BUILD_DIR := $(BUILD_DIR)/client
TEST_BUILD_DIR   := $(BUILD_DIR)/test

ifneq ($(strip $(PARALLEL)),)
BUILD_PARALLEL := --parallel $(PARALLEL)
else
BUILD_PARALLEL := --parallel
endif

.PHONY: all server client tests test integration_test deps clean help

# ── Manuel de commandes ──────────────────────────────────────────
help:
	@echo "Targets available:"
	@echo "  make all               Build server and client"
	@echo "  make server            Build only the server"
	@echo "  make client            Build only the client"
	@echo "  make tests             Build only the test binary"
	@echo "  make test              Run the integration test script"
	@echo "  make integration_test  Run the integration test script"
	@echo "  make deps              Install Ubuntu dependencies"
	@echo "  make clean             Remove generated files and keep only build/Makefile"

# ── Installe les dépendances Ubuntu ──────────────────────────────────────────
deps:
ifeq ($(UNAME_S),Linux)
	@echo "==> Installation des dépendances..."
	sudo apt-get update -qq
	sudo apt-get install -y \
	    cmake \
	    ninja-build \
	    g++ \
	    libboost-all-dev \
	    libsqlite3-dev \
	    nlohmann-json3-dev \
	    qt6-base-dev \
	    qt6-websockets-dev \
	    libqt6websockets6-dev
	sudo apt-get install -y \
	    qt6-base-dev \
	    qt6-tools-dev \
	    qt6-tools-dev-tools \
	    libqt6widgets6
	@echo "==> Dependencies installed."
else
	@echo "==> Windows: use Qt Creator + vcpkg in lib/vcpkg"
endif

# ── Compile le serveur ─────────────────────────────────────────────────────────
server:
	@echo "==> Building server..."
	$(CMAKE) -S $(SERVER_DIR) -B $(SERVER_BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)
	$(CMAKE) --build $(SERVER_BUILD_DIR) $(BUILD_PARALLEL)
	@echo "==> Server built: build/server/ws_server"

# ── Compile le client Qt ──────────────────────────────────────────────────────
client:
	@echo "==> Building client..."
	$(CMAKE) -S $(CLIENT_DIR) -B $(CLIENT_BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)
	$(CMAKE) --build $(CLIENT_BUILD_DIR) $(BUILD_PARALLEL)
	@echo "==> Client built: build/client/main"

# ── Compile les tests ───────────────────────────────────────────
tests:
	@echo "==> Building tests..."
	$(CMAKE) -S $(TEST_DIR) -B $(TEST_BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)
	$(CMAKE) --build $(TEST_BUILD_DIR) $(BUILD_PARALLEL)
	@echo "==> Test binary built: build/test/ws_protocol_tests"

# ── Exécute les tests ──────────────────────────────────────────
integration_test:
	@bash $(ROOT_DIR)/test/run_tests.sh

test: integration_test

# ── Compile client et serveur ──────────────────────────────
all: server client

# ── Nettoie les fichiers générés ──────────────────────────────────────────────
clean:
	@find $(BUILD_DIR) -mindepth 1 ! -name 'Makefile' -exec rm -rf {} +
	@echo "==> Nettoyé."
