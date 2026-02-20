# RPG creator



## Description

- **Serveur** : C++ (Boost.Beast WebSocket + SQLite3)
- **Client** : Qt (application de dessin)
- Communication via WebSocket sur `ws://127.0.0.1:9002`

---

## Prérequis : Ubuntu 22.04 (installation vierge)

### 1. Installer les dépendances

Depuis le dossier **build/** :

```bash
cd build
make deps
