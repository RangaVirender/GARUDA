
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

#include "stepping.hh"
#include "G4RunManager.hh"

MySteppingAction::MySteppingAction(MyEventAction *eventAction)
{
    fEventAction = eventAction;
}

MySteppingAction::~MySteppingAction()
{}

void MySteppingAction::UserSteppingAction(const G4Step *step)
{
    G4LogicalVolume *volume = step->GetPreStepPoint()->GetTouchableHandle()->GetVolume()->GetLogicalVolume();

    const MyDetectorConstruction *detectorConstruction = static_cast<const MyDetectorConstruction*> (G4RunManager::GetRunManager()->GetUserDetectorConstruction());

    // Which detector this step happened in: the crystals are handed back in
    // gDetectors order, so the position in that vector IS the detector index
    // the energy is booked against. A step anywhere else (casing, wall,
    // ladder, world) matches nothing and is dropped, exactly as the single
    // scoring-volume comparison used to do.
    const std::vector<G4LogicalVolume*>& scoring_volumes = detectorConstruction->GetScoringVolumes();
    for (size_t i = 0; i < scoring_volumes.size(); ++i)
    {
        if (volume != scoring_volumes[i]) continue;

        // The photon just crossed into the crystal from outside it (casing,
        // gap, world, ...): GetStepStatus() on the pre-step point is only
        // fGeomBoundary for the first step a track takes after a boundary
        // crossing, so this fires once per physical entry. Booked by track
        // id (not just once per event) so a cascade source whose two
        // simultaneous gammas both reach this detector counts two incident
        // photons, and a single photon that Compton-scatters back out and
        // re-enters is still only one.
        //
        // This is what makes the intrinsic efficiency correct for ANY
        // crystal shape - annular, tapered, off-axis, whatever - instead of
        // the on-axis solid-disc solid-angle formula the GUI used to divide
        // by (detector_geom_frac() in export_spec_button_clicked.h): a
        // photon aimed through an annular crystal's centre bore never takes
        // a step inside it, so it is correctly never counted here, exactly
        // as it should not be for the intrinsic efficiency denominator.
        if (step->GetTrack()->GetDefinition() == G4Gamma::GammaDefinition()
            && step->GetPreStepPoint()->GetStepStatus() == fGeomBoundary)
            fEventAction->AddHit(i, step->GetTrack()->GetTrackID());

        G4double edep = step->GetTotalEnergyDeposit();
        //G4cout << "EnergyDeposited:" << edep << G4endl;
        fEventAction->AddEdep(i, edep);
        return;
    }
}
