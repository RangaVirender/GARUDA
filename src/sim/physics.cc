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


#include "physics.hh"

MyPhysicsList::MyPhysicsList()
{
   
   if(rad_source_string=="rad_gamma")
   { 
        RegisterPhysics( new G4EmStandardPhysics_option4(0)); 
   }
   else if(rad_source_string=="rad_nuclei")
   {
        RegisterPhysics( new G4EmStandardPhysics_option4(0));
        RegisterPhysics(new G4RadioactiveDecayPhysics(0)); // Radioactive decay of nuclei 
   }
   else if(rad_source_string=="rad_proton" || rad_source_string=="rad_neutron")
   {
     RegisterPhysics(new G4EmStandardPhysics_option4(0));
    RegisterPhysics(new G4DecayPhysics(0));
    RegisterPhysics(new G4HadronElasticPhysicsHP(0));
    RegisterPhysics(new G4HadronPhysicsQGSP_BIC_HP(0));
        
   }


  //  auto atomic_deexcitation = new G4UAtomicDeexcitation();
  //  atomic_deexcitation->SetFluo(true);        // Enable X-ray fluorescence
  //  atomic_deexcitation->SetAuger(true);       // Enable Auger electrons
  //  atomic_deexcitation->SetPIXE(true);        // Enable Particle-Induced X-ray Emission
  //  G4LossTableManager::Instance()->SetAtomDeexcitation(atomic_deexcitation);
   
   
 //RegisterPhysics( new G4DecayPhysics(0));//for decay of particles
   // G4double CutValue = 1*um;
     //   SetCutValue(CutValue, "gamma");
}

MyPhysicsList::~MyPhysicsList()
{}
