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


#include "run.hh"
#include "vGlobalVariables.hh"
#include "G4SystemOfUnits.hh" // deg - the angles are recorded in degrees

MyRunAction::MyRunAction()
{
    G4AnalysisManager *man = G4AnalysisManager::Instance();

    // One row per event, one energy column per detector. Detector 1's column
    // keeps the bare name "fEdep" it has always had, so an existing analysis
    // (and the GUI's own plotting) reads a multi-detector file exactly as it
    // read a single-detector one; the rest are "fEdep_2", "fEdep_3", ...
    // Because the detectors share a row, an analysis can correlate them
    // event by event - coincidences, add-back - without re-running.
    man->CreateNtuple("Scoring", "Scoring");
    for (size_t i = 0; i < gDetectors.size(); ++i)
        man->CreateNtupleDColumn(EdepColumnName(i));
    // Right after every detector's fEdep column, in the same order - see
    // MyEventAction::EndOfEventAction(), which fills these two blocks in
    // exactly this order (no_of_edep_columns + i). Holds how many distinct
    // gammas geometrically entered that detector's crystal this event: the
    // GUI sums this over the run to get the fraction of decays that actually
    // reach the crystal (export_spec_button_clicked.h), replacing the old
    // on-axis solid-disc solid-angle formula, which was wrong for any
    // annular, tapered or off-axis crystal.
    for (size_t i = 0; i < gDetectors.size(); ++i)
        man->CreateNtupleDColumn(HitColumnName(i));
    man->FinishNtuple(0);

    // Geometry summary of the run; the lengths are in cm and are filled by
    // MyDetectorConstruction::Construct() from the geometry actually built.
    // The per-detector columns follow the same naming rule as the energies
    // above: detector 1 keeps the original unsuffixed names, so the columns
    // an existing reader looks for are still there and still describe
    // detector 1.
    man->CreateNtuple("simulationInfo", "simulationInfo");
    man->CreateNtupleIColumn("fnoOfEvents");//column 0
    man->CreateNtupleDColumn("fdetDistance");//column 1 - source (origin) to crystal centre
    man->CreateNtupleDColumn("fdetHalfLengthZ");//column 2
    man->CreateNtupleDColumn("fdetDiameterCm");//column 3
    man->CreateNtupleDColumn("fparticleEnergy");//column 4
    man->CreateNtupleSColumn("fradSource");//column 5
    man->CreateNtupleIColumn("fnoOfDetectors");//column 6
    // Detector 1's shape/material/angle, which the ntuple never carried
    // before, then everything about detectors 2..N.
    man->CreateNtupleDColumn("fdetAngle");
    man->CreateNtupleDColumn("fdetAzimuth");
    man->CreateNtupleSColumn("fdetShape");
    man->CreateNtupleSColumn("fdetMaterial");
    for (size_t i = 1; i < gDetectors.size(); ++i)
    {
        man->CreateNtupleDColumn(DetectorColumnName("fdetDistance", i));
        man->CreateNtupleDColumn(DetectorColumnName("fdetHalfLengthZ", i));
        man->CreateNtupleDColumn(DetectorColumnName("fdetDiameterCm", i));
        man->CreateNtupleDColumn(DetectorColumnName("fdetAngle", i));
        man->CreateNtupleDColumn(DetectorColumnName("fdetAzimuth", i));
        man->CreateNtupleSColumn(DetectorColumnName("fdetShape", i));
        man->CreateNtupleSColumn(DetectorColumnName("fdetMaterial", i));
    }
    man->FinishNtuple(1);


}

MyRunAction::~MyRunAction()
{}

void MyRunAction::BeginOfRunAction(const G4Run* run)
{
    G4AnalysisManager *man = G4AnalysisManager::Instance();
    // Set output file name with thread index
    man->SetFileName("output.root");

    // Set compression consistently across threads
    //auto* rootManager = dynamic_cast<G4RootAnalysisManager*>(man);
    //if (rootManager) {
      //  rootManager->SetCompressionLevel(4);  // ZLIB level 1 (default)
        // SetCompressionAlgorithm() might not be available, so stick with default ZLIB
    //}

    man->OpenFile();  // Creates output_t#.root per thread

   // G4int runID = run->GetRunID();

   // std::stringstream strRunID, strNoOfEvents, strParticleEnergy, strDetDistance, strRootFileName;
   // strRunID << runID;
   // strNoOfEvents << noOfEvents_int; 
   // strParticleEnergy << particleEnergy;
   // strDetDistance << detDistance;
  //  
//    strRootFileName << "output" + strRunID.str() +"_" + strNoOfEvents.str()+"events_"+ strParticleEnergy.str()+"MeV_"
  //                              + strDetDistance.str()+"cm.root";

    //man->OpenFile("output"+strRunID.str()+"_"+strNoOfEvents.str()+"events_"+strParticleEnergy.str()+"MeV_"+strDetDistance.str()+"cm.root");
  //   man->OpenFile(strRootFileName.str());
    //   man->OpenFile("output.root");
}

void MyRunAction::EndOfRunAction(const G4Run*)
{
    G4AnalysisManager *man = G4AnalysisManager::Instance();
    
    man->FillNtupleIColumn(1, 0, noOfEvents_int); // fill no 3 tuple in the 0th column with integer noOfEvents
    man->FillNtupleDColumn(1, 1, detDistance[0]);
    man->FillNtupleDColumn(1, 2, detHalfLengthZ[0]);
    man->FillNtupleDColumn(1, 3, detDiameterCm[0]);
    man->FillNtupleDColumn(1, 4, particleEnergy);
    man->FillNtupleSColumn(1, 5, rad_source_string);
    man->FillNtupleIColumn(1, 6, (G4int)gDetectors.size());
    man->FillNtupleDColumn(1, 7, gDetectors[0].angle/deg);
    man->FillNtupleDColumn(1, 8, gDetectors[0].azimuth/deg);
    man->FillNtupleSColumn(1, 9, gDetectors[0].shape);
    man->FillNtupleSColumn(1, 10, gDetectors[0].material);
    // Detectors 2..N, in the same seven-column order they were booked in.
    for (size_t i = 1; i < gDetectors.size(); ++i)
    {
        const G4int base = 11 + 7*(G4int)(i - 1);
        man->FillNtupleDColumn(1, base + 0, detDistance[i]);
        man->FillNtupleDColumn(1, base + 1, detHalfLengthZ[i]);
        man->FillNtupleDColumn(1, base + 2, detDiameterCm[i]);
        man->FillNtupleDColumn(1, base + 3, gDetectors[i].angle/deg);
        man->FillNtupleDColumn(1, base + 4, gDetectors[i].azimuth/deg);
        man->FillNtupleSColumn(1, base + 5, gDetectors[i].shape);
        man->FillNtupleSColumn(1, base + 6, gDetectors[i].material);
    }
    man->AddNtupleRow(1);
    
    man->Write();
    man->CloseFile();

   // G4cout << "EndOfRunAction" << G4endl;
}
