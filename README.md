# Sentinela Installer

[![Release](https://img.shields.io/github/v/release/teizinh/sentinela-installer)](https://github.com/teizinh/sentinela-installer/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-orange)
![Qt6](https://img.shields.io/badge/Qt-6-green)

Cross-platform graphical installer & updater for the **Sentinela** security suite (`Sentinela`, `Sentinela Hub`, `Sentinela Lite`) built in **C++17 / Qt6**.

## Features

- **Bilingual UI:** English & Português switcher.
- **Auto-detects OS & architecture:** Linux (`x86_64`, `arm64`), macOS, and Windows (`x64`).
- **One-click Install, Update & Uninstall:** fetches official releases directly from GitHub (`teizinh/sentinela`, `teizinh/sentinela-hub`, `teizinh/sentinela-lite`).
- **Details & GitHub links:** built-in `?` info dialog and direct links for every edition.

## Downloads

Grab the latest release from [GitHub Releases](https://github.com/teizinh/sentinela-installer/releases/latest):
- **Windows:** `sentinela-installer-windows-x64-setup.exe` (NSIS), `sentinela-installer-windows-x64.msi` (MSI), or portable `.zip`.
- **Linux:** `sentinela-installer-linux-x86_64.tar.gz`.

## Build from Source

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/sentinela-installer-gui
```

## License

MIT — Copyright (c) 2026 Salvador Teixeira Pontes ([@teizinh](https://github.com/teizinh)).
