ROOT_DIR         := $(abspath ..)
PUBLIC_BUILD_DIR := $(abspath .)
APP_CMAKE_BUILD_DIR  := $(PUBLIC_BUILD_DIR)/.cmake-build
TEST_CMAKE_BUILD_DIR := $(PUBLIC_BUILD_DIR)/.cmake-build-tests
UNAME_S          := $(shell uname -s)

CMAKE      ?= cmake
BUILD_TYPE ?= Debug

DEFAULT_PARALLEL ?= 2

ifneq ($(strip $(PARALLEL)),)
BUILD_PARALLEL := --parallel $(PARALLEL)
else
BUILD_PARALLEL := --parallel $(DEFAULT_PARALLEL)
endif

APP_CMAKE_CONFIGURE_ARGS := \
	-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
	-DBUILD_TESTS=OFF \
	-DBUILD_TESTING=OFF \
	-DPROJECT_OUTPUT_DIR=$(PUBLIC_BUILD_DIR)

TEST_CMAKE_CONFIGURE_ARGS := \
	-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
	-DBUILD_TESTS=ON \
	-DBUILD_TESTING=ON \
	-DPROJECT_OUTPUT_DIR=$(PUBLIC_BUILD_DIR)

.PHONY: all configure configure-tests server client tests test unit_test integration_test deps clean help

# ── Manuel de commandes ──────────────────────────────────────────
help:
	@echo "Targets available:"
	@echo "  make all               Build server and client"
	@echo "  make server            Build only the server"
	@echo "  make client            Build only the client"
	@echo "  make test              Run all tests with CTest"
	@echo "  make deps              Install Ubuntu dependencies"
	@echo "  make clean             Remove generated files and keep only build/Makefile"

# Excluded from the list:
#	@echo "  make configure         Configure the app project with CMake"
#	@echo "  make configure-tests   Configure the test project with CMake"
#	@echo "  make compile_tests     Build all test executables"

# ── Installe les dépendances Ubuntu ──────────────────────────────────────────
deps:
ifeq ($(UNAME_S),Linux)
	@echo "==> Installation des dépendances..."
	sudo apt-get update -qq
	sudo apt-get install -y \
	 	build-essential \
	    cmake \
	    ninja-build \
		libboost-system-dev \
		libboost-random-dev \
	    libsqlite3-dev \
	    nlohmann-json3-dev \
	    qt6-base-dev \
	    qt6-websockets-dev 
	@echo "==> Dependencies installed."
else
	@echo "==> Windows: use Qt Creator + vcpkg in lib/vcpkg"
endif

# ── Configure le projet applicatif à partir de la racine du projet ───────────
configure:
	@echo "==> Configuring app project..."
	$(CMAKE) -S $(ROOT_DIR) -B $(APP_CMAKE_BUILD_DIR) $(APP_CMAKE_CONFIGURE_ARGS)

# ── Configure le projet de tests dans un dossier CMake séparé ────────────────
configure-tests:
	@echo "==> Configuring test project..."
	$(CMAKE) -S $(ROOT_DIR) -B $(TEST_CMAKE_BUILD_DIR) $(TEST_CMAKE_CONFIGURE_ARGS)

# ── Compile le serveur ────────────────────────────────────────────────────────
server: configure
	@echo "==> Building server..."
	$(CMAKE) --build $(APP_CMAKE_BUILD_DIR) --target server $(BUILD_PARALLEL)
	@echo "==> Server built: build/server/ws_server"

# ── Compile le client Qt ─────────────────────────────────────────────────────
client: configure
	@echo "==> Building client..."
	$(CMAKE) --build $(APP_CMAKE_BUILD_DIR) --target client $(BUILD_PARALLEL)
	@echo "==> Client built: build/client/main"

# ── Compile les tests ────────────────────────────────────────────────────────
compile_tests: configure-tests
	@echo "==> Building tests..."
	$(CMAKE) --build $(TEST_CMAKE_BUILD_DIR) --target tests $(BUILD_PARALLEL)
	@echo "==> Test binaries built under build/test"

# ── Exécute les tests avec CTest ─────────────────────────────────────────────
test: configure-tests compile_tests
	ctest --test-dir $(TEST_CMAKE_BUILD_DIR) --output-on-failure

# ── Compile client et serveur ────────────────────────────────────────────────
all: configure
	@echo "==> Building server and client..."
	$(CMAKE) --build $(APP_CMAKE_BUILD_DIR) --target server client $(BUILD_PARALLEL)
	@echo "==> Server built: build/server/ws_server"
	@echo "==> Client built: build/client/main"

# ── Nettoie les fichiers générés ─────────────────────────────────────────────
clean:
	@rm -rf $(APP_CMAKE_BUILD_DIR) $(TEST_CMAKE_BUILD_DIR)
	@find $(PUBLIC_BUILD_DIR) -mindepth 1 ! -name 'Makefile' -exec rm -rf {} +
	@echo "==> Nettoyé."
