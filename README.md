# GARUDA – Geant4 + ROOT GUI for gamma-detector simulations

A ROOT GUI front end (`GARUDA.cpp`) that configures, launches and analyses a Geant4 simulation (`src/sim`) of gamma-ray sources and detectors: source/detector/material selection, batch scans, spectrum plotting, peak fitting and export.

Version: v34g

License: GPL-3.0 (see [LICENSE](LICENSE))

## Requirements
- [ROOT](https://root.cern) 6.x
- [Geant4](https://geant4.web.cern.ch) 11.0+ (with `ui_all`, `vis_all`; high-precision hadronic data via `src/envHadronic.sh`)
- CMake 3.13+, a C++ compiler

## Build the simulation
```bash
cd src
mkdir -p build && cd build
cmake ../sim
make -j
```

## Run the GUI
```bash
source src/envHadronic.sh   # Geant4 environment (edit paths for your install)
root GARUDA.cpp
```

## Layout
| Path | Contents |
|---|---|
| `GARUDA.cpp` | GUI entry point (includes the headers in `src/`) |
| `src/*.h` | GUI callbacks and helpers |
| `src/sim/` | Geant4 simulation source and `CMakeLists.txt` |
| `src/*.ascii`, `src/*.dat` | AmBe source energy distributions |
| `help/`, `help.html` | In-GUI help pages |
| `saved_parameters/`, `exported_spectra/` | Created at runtime (contents not tracked) |

Documentation for the GUI is in `help.html`.

## Acknowledgements
This work builds on [Geant4](https://geant4.web.cern.ch) (Geant4 Software License) for the Monte Carlo simulation and [ROOT](https://root.cern) (LGPL-2.1) for the GUI, histogramming and fitting. Many thanks to the Geant4 Collaboration and the ROOT team at CERN.
