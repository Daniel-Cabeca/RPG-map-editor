ROOT_DIR   := $(abspath ..)
SERVER_DIR := $(ROOT_DIR)/src/server
CLIENT_DIR := $(ROOT_DIR)/src/client
BUILD_DIR  := $(abspath .)
UNAME_S    := $(shell uname -s)

.PHONY: all server client deps clean

# ── Installe les dépendances Ubuntu ──────────────────────────────────────────
deps:
ifeq ($(UNAME_S),Linux)
	@echo "==> Installation des dépendances..."
	sudo apt-get update -qq
	sudo apt-get install -y cmake ninja-build g++ \
	    libboost-all-dev libsqlite3-dev nlohmann-json3-dev
	@echo "==> Dépendances installées."
else
	@echo "==> Windows : utilisez vcpkg dans lib/vcpkg"
endif

# ── Compile le serveur ────────────────────────────────────────────────────────
server:
	@echo "==> Compilation du serveur..."
	cmake -S $(SERVER_DIR) -B $(BUILD_DIR)/server -DCMAKE_BUILD_TYPE=Debug
	cmake --build $(BUILD_DIR)/server
	@echo "==> Serveur compilé : build/server/ws_server"

# ── Compile le client ─────────────────────────────────────────────────────────
client:
	@echo "==> Compilation du client..."
	@if [ -f "$(CLIENT_DIR)/CMakeLists.txt" ]; then \
	    cmake -S $(CLIENT_DIR) -B $(BUILD_DIR)/client -DCMAKE_BUILD_TYPE=Debug && \
	    cmake --build $(BUILD_DIR)/client && \
	    echo "==> Client compilé : build/client/"; \
	else \
	    echo "==> (client pas encore prêt, CMakeLists.txt absent)"; \
	fi

# ── Compile tout ──────────────────────────────────────────────────────────────
all: server client

# ── Nettoie ───────────────────────────────────────────────────────────────────
clean:
	@rm -rf $(BUILD_DIR)/server $(BUILD_DIR)/client
	@echo "==> Nettoyé."
