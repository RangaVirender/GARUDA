//class declarations and definitions
#include "src/class_declarations.h"
#include "src/class_definitions.h"

// functions
#include "src/disable_everything.h"
#include "src/spec2gauss.h"
#include "src/fit_peak_in_spectrum.h" // the plot's peak fit, drawn on the spectrum it measures
#include "src/parameters_help_button_clicked.h"
#include "src/save_settings_button_clicked.h"
#include "src/load_settings_button_clicked.h"
#include "src/rad_source_selected.h"
#include "src/vis_mode_checkbox_clicked.h"
#include "src/batch_mode_checkbox_clicked.h"
#include "src/batch_quantity_selected.h"
#include "src/import_energy_dis_file_button_clicked.h"
#include "src/det_shape_selected.h"
#include "src/det_dia_checkbox_clicked.h"
#include "src/detector_selection.h" // store/load_active_detector, no_of_detectors_changed, resolve_detector
#include "src/unit_helpers.h"
#include "src/al_cover_checkbox_clicked.h"
#include "src/plastic_cover_checkbox_clicked.h"
#include "src/target_ladder_checkbox_clicked.h"
#include "src/wall_disc_checkbox_clicked.h"
#include "src/table_checkbox_clicked.h"
#include "src/emit_2pi_checkbox_clicked.h"
#include "src/clear_build_button_clicked.h"
#include "src/build_button_clicked.h"
// run_sim_button_clicked()'s stages, in the order run_single_sim() calls them:
#include "src/read_sim_params_from_gui.h"
#include "src/spec_run_record.h" // canonical_param_string/param_hash_tag/write_param_block/unique_export_stem
#include "src/build_spec_filename.h"
#include "src/build_sim_exe_command.h"
#include "src/launch_and_wait_for_sim.h"
#include "src/run_sim_button_clicked.h"
#include "src/plot_spec_button_clicked.h"
#include "src/export_spec_button_clicked.h"
#include "src/exit_button_clicked.h"
#include "src/set_style.h"


int GARUDA()
{
    // ROOT 6.34 opens canvases in a browser by default. This app is built on
    // the X11 GUI throughout: the isotope picker's labels are embedded
    // canvases (CreateLatexLabel) and the spectrum window is a plain TCanvas
    // that plot_spec_button_clicked() calls ToggleEventStatus() on, neither of
    // which the web canvas serves. Pinned here rather than left to a
    // --web=off on the command line, so `root GARUDA.cpp` is still all it takes.
    gROOT->SetWebDisplay("off");

    TString geant4_version = gSystem->GetFromPipe("geant4-config --version");
    
    if(geant4_version == "")
    {   
        cout << "\033[31m"<<"Cannot find Geant4. Please source geant4.sh"<<"\033[0m"<< endl; //red
        exit(1);
    }    
    else  cout << "\033[32m"<<"Found Geant4 version " << geant4_version <<"\033[0m" << endl;                //green
     
    TApplication app("ROOT Application", 0, nullptr);   
    MyMainFrame *mainFrame = new MyMainFrame(gClient->GetRoot(), 800, 800);
    mainFrame->pwd_path = gSystem->pwd();
    app.Run();
    delete mainFrame;
    return 0;
}
