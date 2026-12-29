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

#ifndef EVENT_HH
#define EVENT_HH

#include "G4UserEventAction.hh"
#include "G4Event.hh"
#include "G4AnalysisManager.hh"
#include "run.hh"
#include <chrono>
#include <ctime>
#include <vector>
#include <set>

class MyEventAction : public G4UserEventAction
{
public:
    MyEventAction(MyRunAction*);
    ~MyEventAction();

    virtual void BeginOfEventAction(const G4Event*);
    virtual void EndOfEventAction(const G4Event*);

    // Books energy against one detector, by its index in gDetectors -
    // MySteppingAction works that index out from the volume the step is in.
    void AddEdep(size_t detector_index, G4double edep) { fEdep[detector_index] += edep; }

    // Records that the gamma track track_id geometrically entered detector
    // detector_index's crystal this event - see the call site in
    // stepping.cc for why this, rather than an analytic solid angle, is what
    // the GUI now divides the absolute efficiency by to get the intrinsic
    // one. A set rather than a counter so the same track re-entering after a
    // backscatter is not counted twice.
    void AddHit(size_t detector_index, G4int track_id) { fHitTrackIds[detector_index].insert(track_id); }

private:
    // Energy deposited in each detector during the current event, in
    // gDetectors order. Sized once in the constructor and only ever zeroed
    // afterwards, so a detector that saw nothing this event contributes an
    // explicit 0 to its ntuple column rather than a gap - one row per event
    // with one column per detector is what lets an analysis correlate the
    // detectors (coincidences, add-back) after the fact.
    std::vector<G4double> fEdep;

    // Distinct gamma track ids that entered each detector's crystal this
    // event, in gDetectors order - cleared every event, and its per-detector
    // size() is what EndOfEventAction() writes into the "fHit..." ntuple
    // columns (see run.cc's HitColumnName()).
    std::vector<std::set<G4int>> fHitTrackIds;
};

#endif
