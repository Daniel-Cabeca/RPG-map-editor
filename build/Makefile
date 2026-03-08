ROOT_DIR   := $(abspath ..)
SERVER_DIR := $(ROOT_DIR)/src/server
CLIENT_DIR := $(ROOT_DIR)/src/client
BUILD_DIR  := $(abspath .)
UNAME_S    := $(shell uname -s)

.PHONY: all server client deps clean test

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
	sudo apt-get install -y qt6-base-dev qt6-tools-dev \
	qt6-tools-dev-tools libqt6widgets6
	@echo "==> Dépendances installées."
else
	@echo "==> Windows : utilisez Qt Creator + vcpkg dans lib/vcpkg"
endif

# ── Exécute les tests ─────────────────────────────────────────────────────────
test:
	@bash $(ROOT_DIR)/test/run_tests.sh

# ── Compile le serveur ────────────────────────────────────────────────────────
server:
	@echo "==> Compilation du serveur..."
	cmake -S $(SERVER_DIR) -B $(BUILD_DIR)/server -DCMAKE_BUILD_TYPE=Debug
	cmake --build $(BUILD_DIR)/server
	@echo "==> Serveur compilé : build/server/ws_server"

# ── Compile le client Qt ──────────────────────────────────────────────────────
client:
	@echo "==> Compilation du client Qt..."
	cmake -S $(CLIENT_DIR) -B $(BUILD_DIR)/client -DCMAKE_BUILD_TYPE=Debug
	cmake --build $(BUILD_DIR)/client
	@echo "==> Client compilé : build/client/"

# ── Compile tout ──────────────────────────────────────────────────────────────
all: server client

# ── Nettoie les fichiers générés ──────────────────────────────────────────────
clean:
	@rm -rf \
		$(BUILD_DIR)/server \
		$(BUILD_DIR)/client \
		$(BUILD_DIR)/test \
		$(BUILD_DIR)/CMakeCache.txt \
		$(BUILD_DIR)/CMakeFiles \
		$(BUILD_DIR)/.cmake
	@echo "==> Nettoyé."
