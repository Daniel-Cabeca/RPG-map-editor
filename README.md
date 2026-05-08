# RPG creator


## Description

RPG Creator est un éditeur collaboratif de cartes RPG développé en C++. L'application fonctionne en mode client-serveur : le serveur centralise les données, assure leur persistance avec SQLite et synchronise les modifications entre les clients Qt connectés.

- **Serveur** : C++ (Boost.Beast WebSocket + SQLite3)
- **Client** : Qt (application de dessin)
- **Communication** : WebSocket, connexion par défaut sur `ws://127.0.0.1:9002`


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
- build/server/ (-> serveur WebSocket: **ws_server**)
- build/client/ (-> application client Qt: **main**)

## Lancer le serveur
Ouvrez un premier terminal dans la racine du projet, puis lancez :
```bash
./build/server/ws_server
```

Par défaut, le serveur écoute sur le port `9002`. En local, l'adresse de connexion utilisée par défaut côté client est :

```text
ws://127.0.0.1:9002
```

Si le serveur est lancé sur une autre machine du réseau, il faudra utiliser l'adresse IP de cette machine dans le client. L'URL aura alors la forme :

```text
ws://<adresse-ip-du-serveur>:9002
```

Un fichier `project_data.db` (base SQLite) est créé automatiquement dans le dossier `build/server` depuis lequel le serveur est lancé.

## Lancer le client
Ouvrez un deuxième terminal dans la racine du projet, puis lancez :
```bash
./build/client/main
```

Au démarrage, le client utilise par défaut l'adresse `127.0.0.1` et le port `9002`. Pour se connecter à un serveur distant, désactivez l'option d'adresse par défaut dans l'écran d'authentification, puis saisissez l'adresse IP du serveur.

## Pour nettoyer les fichiers de compilation
Depuis la racine du projet :
```bash
cd build
make clean
```