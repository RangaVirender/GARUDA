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


#ifndef RUN_HH
#define RUN_HH

#include "G4UserRunAction.hh"
#include "G4Run.hh"

#include "G4AnalysisManager.hh"
#include "G4RootAnalysisManager.hh"

#include <string>

class MyRunAction : public G4UserRunAction
{
public:
    MyRunAction();
    ~MyRunAction();

    virtual void BeginOfRunAction(const G4Run*);
    virtual void EndOfRunAction(const G4Run*);

    // Ntuple column name for detector i (0-based). Detector 1 keeps the bare
    // name the single-detector build wrote, so files stay readable by anything
    // that only knows about one detector; the rest are suffixed "_2", "_3", ...
    // Shared with the GUI's plotting/export code, which has to look the same
    // columns up.
    static G4String DetectorColumnName(const G4String& base, size_t i)
    {
        if (i == 0) return base;
        return base + "_" + G4String(std::to_string(i + 1));
    }
    static G4String EdepColumnName(size_t i) { return DetectorColumnName("fEdep", i); }
    // Detector i's geometric-hit column: how many distinct gammas entered its
    // crystal in a given event (MyEventAction::AddHit(), booked in the
    // Scoring ntuple right after every detector's fEdep column - see the
    // booking order in run.cc). Detector 1 is "fHit", same bare-name rule as
    // EdepColumnName().
    static G4String HitColumnName(size_t i) { return DetectorColumnName("fHit", i); }
};

#endif
