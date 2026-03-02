# ws_server — Serveur WebSocket de synchronisation

## Prérequis

### Ubuntu (vierge)
```bash
./install_deps.sh
Windows
Avoir vcpkg dans ./lib/vcpkg et les paquets installés :

bash
vcpkg install boost:x64-mingw-dynamic
vcpkg install nlohmann-json:x64-mingw-dynamic
vcpkg install sqlite3:x64-mingw-dynamic
Compilation
Ubuntu
bash
cmake --preset linux-debug
cmake --build out/build/linux-debug
Windows
bash
cmake --preset x64-debug
cmake --build out/build/x64-debug
Lancer le serveur
Ubuntu
bash
./out/build/linux-debug/ws_server
Windows
bash
.\out\build\x64-debug\ws_server.exe
Le serveur écoute sur ws://127.0.0.1:9002