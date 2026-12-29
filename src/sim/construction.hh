//
// ********************************************************************
// * License and Disclaimer                                           *
// *                                                                  *
// * The  Geant4 software  is  copyright of the Copyright Holders  of *
// * the Geant4 Collaboration.  It is provided  under  the terms  and *
// * conditions of the Geant4 Software License,  included in the file *
// * LICENSE and available at  http://cern.ch/geant4/license .  These *
// * include a list of copyright holders.                             *
// *                                                                  *
// * Neither the authors of this software system, nor their employing *
// * institutes,nor the agencies providing financial support for this *
// * work  make  any representation or  warranty, express or implied, *
// * regarding  this  software system or assume any liability for its *
// * use.  Please see the license in the file  LICENSE  and URL above *
// * for the full disclaimer and the limitation of liability.         *
// *                                                                  *
// * This  code  implementation is the result of  the  scientific and *
// * technical work of the GEANT4 collaboration.                      *
// * By using,  copying,  modifying or  distributing the software (or *
// * any work based  on the software)  you  agree  to acknowledge its *
// * use  in  resulting  scientific  publications,  and indicate your *
// * acceptance of all terms of the Geant4 Software license.          *
// ********************************************************************
//

#ifndef CONSTRUCTION_HH
#define CONSTRUCTION_HH

#include "G4VUserDetectorConstruction.hh"
#include "G4VPhysicalVolume.hh"
#include "G4LogicalVolume.hh"
#include "G4Box.hh"
#include "G4Tubs.hh"
#include "G4Sphere.hh"
#include "G4Polyhedra.hh"
#include "G4SubtractionSolid.hh"
#include "G4PVPlacement.hh"
#include "G4NistManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4GenericMessenger.hh"
#include "G4Transform3D.hh"
#include "G4RotationMatrix.hh"
#include "G4ThreeVector.hh"

#include "vGlobalVariables.hh" // DetectorSpec, gDetectors

#include <vector>

class MyDetectorConstruction : public G4VUserDetectorConstruction
{
public:
    MyDetectorConstruction();
    ~MyDetectorConstruction();

    // One crystal logical volume per detector, in gDetectors order - this is
    // what MySteppingAction matches a step against to find out which detector
    // it happened in.
    const std::vector<G4LogicalVolume*>& GetScoringVolumes() const { return fScoringVolumes; }
    // Detector 1's crystal. Kept for callers that only ever deal with a
    // single-detector setup.
    G4LogicalVolume *GetScoringVolume() const { return fScoringVolumes.empty() ? nullptr : fScoringVolumes[0]; }

    virtual G4VPhysicalVolume *Construct();
    void ConstructCherenkov();
    void ConstructScintillator();
    void ConstructTOF();
    void ConstructAtmosphere();

    // Name every detector-side volume carries, suffixed with the detector's
    // 1-based number ("cylinder_det_logic_1"), so sim.cc's visualisation
    // commands and any /vis command typed by hand can address one detector of
    // several. Shared with sim.cc, hence public and static.
    static G4String DetectorVolumeName(const G4String& base, size_t detector_index)
    {
        return base + "_" + std::to_string(detector_index + 1);
    }

private:
    G4Box  *solidWorld, *boxSolid, *table_solid;
    G4Tubs *plastic_cover_solid, *solidSteelChamber, *front_solid_neutron_container, *wall_disc_solid, *target_ladder_hole_solid;
    G4Box *target_ladder_box_solid;
    G4SubtractionSolid *target_ladder_solid;
    G4LogicalVolume *logicWorld, *plastic_cover_logic, *logicSteelChamber , *boxLogic,
                     *front_logic_neutron_container, *wall_disc_logic, *target_ladder_logic,
                     *table_logic;
    G4VPhysicalVolume *physWorld, *plastic_cover_phys, *physSteelChamber,
                         *front_phys_neutron_container, *wall_disc_phys, *target_ladder_phys,
                         *table_phys;
    // The second placement of wall_disc_logic, on the far side of the source
    // (-x) from wall_disc_phys - the vessel's other wall.
    G4VPhysicalVolume *wall_disc_far_phys;

    //G4OpticalSurface *mirrorSurface;

    G4Material  *worldMat, *NaI_mat , *LaBr3_mat, *LaCl3_mat, *CeBr3_mat, *AlMat, *steel, *HPGe_mat, *BGO_mat, *water_mat, *Gd_mat, *B_mat, *Ta_mat, *CuMat, *PbMat, *wood_mat;
    G4Material  *plastic_mat;
    G4Element  *Na, *I, *Al,*Fe, *Cr, *Ni, *La, *Br, *Cl, *Ce, *Ge, *Bi, *O, *H, *C, *Gd, *B;

    void DefineMaterials();
    // The material one piece of a detector's casing is made of, from the token
    // the GUI wrote into the detector table: "Pb" is lead, anything else (and
    // an absent one) is the aluminium the casing has always been.
    G4Material* CoverMaterial(const G4String& token) const { return (token == "Pb") ? PbMat : AlMat; }
    virtual G4LogicalVolume *CreateLogicalVolume(G4VSolid* solid, const G4String& materialName, const G4String& volumeName);
    virtual void ConstructSDandField();

    // ---- Detector placement, all measured from the source at the origin ----
    // See the coordinate-convention block at the top of construction.cc.
    // Every one of these takes the index of the detector in gDetectors, so a
    // setup with several detectors is the same code run once per detector.

    // Unit vector from the source towards detector i; this is also that
    // detector's local +z, i.e. its symmetry/axis direction.
    G4ThreeVector DetectorAxis(size_t i) const;

    // Rotation mapping detector i's local frame onto the world frame (the
    // active/object rotation, as used by the G4Transform3D placements below).
    G4RotationMatrix DetectorRotation(size_t i) const;

    // Placement transform for a part of detector i's assembly, given its
    // offset along that detector's axis from its crystal centre (negative =
    // towards the source). Every detector-side volume goes through here, so
    // no offset ever has to be recomputed per angle.
    G4Transform3D DetectorTransform(size_t i, G4double axial_offset = 0.) const;

    // Sides of a shape's polygonal cross-section: 6 for "hexagon" and
    // "hexagon_taper", 5 for "pentagon" and "pentagon_taper", 0 for the shapes
    // that have no polygon (cylinder, box, sphere). Doubles as the "is this a
    // polygonal crystal" test the casing code asks.
    static G4int PolygonSides(const G4String& shape);

    // Builds detector i's crystal (and its aluminium casing, if it has one)
    // and returns the crystal's logical volume. Called once per detector by
    // Construct().
    G4LogicalVolume *ConstructDetector(size_t i);

    // Half-extent of detector i's crystal along its own axis: the outer radius
    // for a sphere, half the length for every other shape. Used both for the
    // world size and for the geometry summary.
    G4double CrystalAxialHalfExtent(size_t i) const;

    G4GenericMessenger *fMessenger;

    // One per detector, in gDetectors order.
    std::vector<G4LogicalVolume*> fScoringVolumes;

    G4double xWorld, yWorld, zWorld;

};

#endif
