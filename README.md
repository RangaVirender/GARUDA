# GARUDA

**G**eant4 **A**nd **R**oot-based **U**tility for **D**etection and **A**nalysis

GARUDA is a ROOT GUI for simulating gamma-ray (and proton/neutron) detection with Geant4 and analysing the results. Everything is done from the GUI: you set up the source and detectors, build and run the Geant4 simulation, then plot, fit and export the spectra. You don't compile or run the simulation by hand.

Version: v34g · License: GPL-3.0 (see [LICENSE](LICENSE))

## Features
- **Sources:** mono-energetic beams (gamma, proton, neutron), 14 radioactive isotopes (Cs137, Co60, Na22, Na24, Ba133, Sc44, Sc46, O14, Nb94, Y88, Cl38, Cs134, Sb124, Hf181) or an imported energy-distribution file; the source can be moved in Y/Z and emission can be limited to 2π.
- **Detectors:** one or more detectors, each with its own position (polar angle and azimuth), shape (cylinder, box, sphere, hexagonal/pentagonal prism, tapered hexagon/pentagon), size, and material (NaI:Tl, LaBr3:Ce, CeBr3, HPGe, BGO, LaCl3:Ce). Optional Al and plastic covers.
- **Surroundings:** optional wall discs, target ladder and wooden table.
- **Batch mode:** sweep particle energy, source distance, detector length or source position, or run a selection of isotopes and materials, with a summary file of the efficiencies per step.
- **Analysis:** spectrum plotting with resolution broadening, peak fitting (centroid, FWHM, resolution, counts), absolute and intrinsic efficiencies, solid angle, and export to ASCII.
- **Settings:** save and load a complete configuration as a `.gset` file.
- **Visualisation:** optional Geant4 3D view of the geometry.
- **Built-in help:** the **Help** button opens the pages in `help/`.

## Requirements
- [ROOT](https://root.cern) 6.x
- [Geant4](https://geant4.web.cern.ch) 11.0 or later, with its environment sourced (`source geant4.sh`) so that `geant4-config` is on your path
- CMake 3.13+ and a C++ compiler. The GUI uses these to build the simulation for you.

## Usage
Start ROOT from the project folder:
```bash
root GARUDA.cpp
```
1. Choose the source, detector(s), materials and other options in the GUI.
2. Open the **Build & Run** tab and click **Build (CMAKE + MAKE)** (the GUI runs CMake and make on `src/sim` for you; needed only the first time and after changing the simulation code), then **Run Simulation**.
3. Click **Plot spectrum** to see the result and, optionally, fit a peak.
4. Click **Export to ASCII file** to write the spectrum and efficiencies to `exported_spectra/`.

Launch GARUDA from the project root folder; it looks for `src/` relative to the current directory. The help pages explain every control and the output file naming.

## Layout
| Path | Contents |
|---|---|
| `GARUDA.cpp` | GUI entry point |
| `src/*.h` | GUI code: callbacks, tables of isotopes, materials and shapes |
| `src/sim/` | Geant4 simulation source and `CMakeLists.txt` (built by the GUI) |
| `src/*.ascii`, `src/*.dat` | AmBe energy distributions |
| `help/`, `help.html` | Help pages |
| `saved_parameters/` | Saved `.gset` settings |
| `exported_spectra/` | Exported spectra and batch summaries |

## Acknowledgements
This work builds on [Geant4](https://geant4.web.cern.ch) (Geant4 Software License) for the Monte Carlo simulation and [ROOT](https://root.cern) (LGPL-2.1) for the GUI, histogramming and fitting. Many thanks to the Geant4 Collaboration and the ROOT team at CERN.
