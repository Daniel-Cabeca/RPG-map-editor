#!/bin/bash
echo "Installation des dépendances pour Ubuntu..."

sudo apt-get update
sudo apt-get install -y \
    cmake \
    ninja-build \
    g++ \
    libboost-all-dev \
    libsqlite3-dev \
    nlohmann-json3-dev

echo "Dépendances installées !"
