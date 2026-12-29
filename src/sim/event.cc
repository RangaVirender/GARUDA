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

#include "event.hh"
#include "vGlobalVariables.hh"
#include <algorithm> // std::fill
#include <atomic>

// MyEventAction is instantiated once per worker thread when running with
// G4MTRunManager (the GUI's thread-count option), and Begin/EndOfEventAction
// run concurrently on every thread. The run's start time is genuinely
// SHARED, single, run-wide state (every thread's "Elapsed"/"Remaining"
// estimate is measured from the same moment), so - unlike thread_local,
// which would give each thread its own copy and leave every thread except
// the one that happens to process global event 0 with a never-initialized
// (epoch-default) start time, producing a nonsensical multi-billion-second
// "Elapsed" - this needs one value visible to every thread. A plain global
// used to hold it, written unsynchronized from whichever thread's event 0
// fired while other threads could be concurrently reading it in
// EndOfEventAction: a torn read/write data race. An atomic epoch-seconds
// value, set with release and read with acquire, gives every thread the
// same value with no race and no dependence on which thread got event 0
// first: readers that see it not yet set (still the -1.0 sentinel) simply
// skip their progress line that once, instead of printing garbage.
static std::atomic<double> startTimeEpochSecs{-1.0};

static double now_epoch_secs()
{
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

MyEventAction::MyEventAction(MyRunAction*)
{
    fEdep.assign(gDetectors.size(), 0.);
    fHitTrackIds.assign(gDetectors.size(), std::set<G4int>());
}

MyEventAction::~MyEventAction()
{}

void MyEventAction::BeginOfEventAction(const G4Event* anEvent)
{
    std::fill(fEdep.begin(), fEdep.end(), 0.);
    for (std::set<G4int>& hits : fHitTrackIds) hits.clear();
    G4int  eventID = anEvent->GetEventID();
    if(eventID == 0 )
    {
        startTimeEpochSecs.store(now_epoch_secs(), std::memory_order_release);
    }
}

void MyEventAction::EndOfEventAction(const G4Event* anEvent)
{
    //G4cout << "Energy deposition: " << fEdep << G4endl;

    G4AnalysisManager *man = G4AnalysisManager::Instance();

    // One row per event, one column per detector, in the order run.cc booked
    // them.
    for (size_t i = 0; i < fEdep.size(); ++i)
        man->FillNtupleDColumn(0, (G4int)i, fEdep[i]);

    // The geometric-hit columns follow immediately after the fEdep ones (see
    // run.cc's booking order), one per detector, holding how many distinct
    // gammas entered that detector's crystal this event - 0 for a detector
    // whose columns is otherwise idle, same as fEdep's explicit 0 above.
    const size_t no_of_edep_columns = fEdep.size();
    for (size_t i = 0; i < fHitTrackIds.size(); ++i)
        man->FillNtupleDColumn(0, (G4int)(no_of_edep_columns + i), (G4double)fHitTrackIds[i].size());

    man->AddNtupleRow(0);

    G4int  eventID = anEvent->GetEventID();
    
    G4int update_after_events = std::round(noOfEvents_int/100.0);
    
    double start_epoch = startTimeEpochSecs.load(std::memory_order_acquire);
    // eventID > 0 as well as the update_after_events modulus: eventID 0
    // always satisfies "x % n == 0" too, and dividing by it below (timePerEvent,
    // Events/sec) would be a divide-by-zero on the very first progress line.
    if(noOfEvents_int >=51 && eventID > 0 && eventID % update_after_events == 0 && start_epoch >= 0.0)
    {
        double elapsed_seconds = now_epoch_secs() - start_epoch;
        G4double timePerEvent = elapsed_seconds/eventID;
        G4cout<< "EventID: "<<eventID<<
                 " Elapsed: "<< elapsed_seconds<<
                 "sec Remaining: " << (noOfEvents_int - eventID)*timePerEvent <<
                 "sec Events/sec: "<< eventID/elapsed_seconds <<" \r";
        G4cout.flush();
    }

 

}
