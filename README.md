# RPG creator



## Description

- **Serveur** : C++ (Boost.Beast WebSocket + SQLite3)
- **Client** : Qt (application de dessin)
- Communication via WebSocket sur `ws://127.0.0.1:9002`

---

## Prérequis

- **Ubuntu 23.10** (ou plus récent) — installation vierge supportée
- **cmake** >= 3.20
- **g++** avec support C++17
- **Qt6** (client)
- **Boost** (serveur)
- **SQLite3** (serveur)
- **nlohmann-json** (serveur)

## Installation des dépendances (Ubuntu)

Depuis le dossier `build/` :

```bash
cd build
make deps
```
Cela installe automatiquement tous les paquets nécessaires via apt

## Compilation
Tout compiler (client + serveur)
```bash
cd build
make all
```

Compiler uniquement le serveur :
```bash
cd build
make server 
```

Compiler uniquement le client :
```bash
cd build 
make client
```

Les binaires générés se trouvent dans :

build/server/ws_server — serveur WebSocket

build/client/main — application client Qt

## Lancer le serveur
Ouvrez un premier terminal (on le nommera "terminal A") et lancez la commande suivante:
```bash
./server/ws_server
```

Le serveur démarre sur ws://127.0.0.1:9002
Un fichier project_data.db (base SQLite) est créé automatiquement

## Lancer le client
Ouvrez un deuxième terminal (on le nommera "terminal B") et lancez la commande suivante:
```bash
./client/main
```

Nettoyer les fichiers de compilation
```bash
cd build
make clean
```

Pour la phase 3 :
    Nous avons decider de ne pas implementer le mode spectateur.