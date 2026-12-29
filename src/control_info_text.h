#pragma once
// Single source of truth for the "Control Info" panel's on-demand help text -
// one entry per clickable control, registered in class_definitions.h via
// MakeInfoClickable()/the info arguments of CreateButton, CreateEntryRow,
// CreateLabeledCheckButton, CreateRadioGroup and CreateCheckGroup.
//
// Write these as plain prose: they are stored as written and
// MyMainFrame::wrap_info_text() word-wraps them to the panel's measured width
// when one is shown, so the only newlines that belong here are the deliberate
// ones (the leading "<Control name>:" line and paragraph breaks). Do not
// hand-break lines - that width is not known here.
// Entries for the isotope, material and shape pickers are
// not here - they are generated from isotope_table.h / material_table.h /
// shape_table.h in MyMainFrame::isotope_info_text() and friends, so a new
// isotope or material still needs editing in only one place.
//
// Text is condensed from the manual (help.html and the per-topic pages in
// help/), which stays the fuller reference - the Help button opens it.

// What the Control Info panel says before any control has been clicked.
static const char* const INFO_PANEL_INTRO =
    "Click any control - its label, its tick box, its value field or the "
    "button itself - to see what it does here. Clicking a tick box or its "
    "label still toggles it as usual. Help opens the full manual.";

// ---- Simulation Parameters column ----

static const char* const INFO_CPU_CORES =
    "CPU Cores:\n"
    "Threads used for make -j and for the simulation itself. Defaults to this "
    "machine's physical core count, which is the best throughput for a "
    "CPU-bound run; you can raise it up to the logical (hyperthreaded) "
    "processor count to oversubscribe on purpose.";

static const char* const INFO_NO_OF_EVENTS =
    "No of events:\n"
    "Number of primary particles to generate, from 1 to 1e8. Visualisation "
    "switches itself off above 100 events, since drawing every track would be "
    "unusably slow.";

static const char* const INFO_SEED =
    "Seed:\n"
    "Starting value for the simulation's random number generator. 0 (the "
    "default) picks a new seed for every run, so repeated runs give "
    "independent events. Any positive value is used as given, which repeats "
    "a run event for event when every other setting is also the same. In a "
    "batch a fixed seed is used for every run.";

static const char* const INFO_LAST_SEED =
    "Last seed:\n"
    "The seed the most recent run actually used. It is also printed in the "
    "run log and written into exported spectra. 'Reuse' copies it into the "
    "Seed entry so the next run repeats it; set the entry back to 0 to "
    "return to a new seed each run.";

static const char* const INFO_RAD_SOURCE_NUCLEI =
    "Radioactive nuclei:\n"
    "A decaying isotope emitting its own fixed gamma lines. Enables the "
    "Isotope(s) picker and greys out Energy(keV), which such a source does not "
    "use. Particle energy cannot be swept in batch mode for this source.";

static const char* const INFO_RAD_SOURCE_GAMMA =
    "Gamma:\n"
    "A mono-energetic photon beam at the energy set in Energy(keV), fired at "
    "the detector from the source position.";

static const char* const INFO_RAD_SOURCE_PROTON =
    "Proton:\n"
    "A mono-energetic proton beam at the energy set in Energy(keV), fired at "
    "the detector from the source position.";

static const char* const INFO_RAD_SOURCE_NEUTRON =
    "Neutron:\n"
    "A mono-energetic neutron beam at the energy set in Energy(keV), fired at "
    "the detector from the source position.";

static const char* const INFO_PLASTIC_COVER =
    "Plastic cover:\n"
    "Ticked: a plastic disc sits over the source, so emitted particles pass "
    "through it before reaching the detector. Its Diameter and Thickness "
    "entries grey out while this is unticked.";

static const char* const INFO_PLASTIC_DIA =
    "Diameter (plastic cover):\n"
    "Diameter of the plastic disc over the source. The mm/cm/in buttons to the right "
    "of this row sets the unit (mm/cm/in) for both the diameter and the "
    "thickness. Used only while the plastic cover is ticked.";

static const char* const INFO_PLASTIC_THICKNESS =
    "Thickness (plastic cover):\n"
    "Thickness of the plastic disc over the source - how much plastic the "
    "emitted particles cross. Shares its unit selector with the diameter. "
    "Used only while the plastic cover is ticked.";

static const char* const INFO_PARTICLE_ENERGY =
    "Energy(keV):\n"
    "Kinetic energy of the primary particle for a gamma, proton or neutron "
    "beam. Greyed out for radioactive nuclei, which emit their own fixed "
    "lines, and while an energy sweep is running (the sweep supplies the "
    "value).";

static const char* const INFO_SOURCE_POS_Y =
    "Src Y (source position):\n"
    "Height of the source above the origin, measured from the world origin - "
    "0 is the origin every run used before this control existed. Moving the "
    "source does NOT move the detectors, chamber wall, target ladder or "
    "wooden table: each of those keeps whatever position it is otherwise "
    "given, exactly as when the source sat at the origin. There is no X "
    "control here: with the default single on-axis detector (angle 90, "
    "azimuth 0), an X offset of the source would be equivalent to changing "
    "that detector's own Source distance just to its left, so Y and Z are "
    "what actually let you see a detector respond to the source moving "
    "sideways of the line it sits on. Shares its unit selector with Src Z and "
    "with the Detector column's Source distance.";

static const char* const INFO_SOURCE_POS_Z =
    "Src Z (source position):\n"
    "Where the source sits along the beam axis, measured from the origin. "
    "Shares its unit selector with Src Y and with the Detector column's "
    "Source distance.";

static const char* const INFO_EMIT_2PI =
    "Emit into 2pi only:\n"
    "Ticked: the source emits into the half-sphere facing the detector "
    "instead of in all directions, so no time is spent tracking the half of "
    "an isotropic source that can never be seen. Emission stays isotropic "
    "within that half-sphere, so the spectrum shape is unchanged and roughly "
    "half as many events give the same statistics; exported efficiencies stay "
    "per-decay numbers, directly comparable with a 4pi run.\n"
    "The half-sphere is aimed at the detectors - GARUDA picks the direction "
    "that covers all of them, and falls back to 4pi with a terminal warning "
    "when no single half-space can. Untick it if backscattering off material behind the source "
    "matters: a couple of percent of the total efficiency with the plastic "
    "cover or target ladder on, and nothing at all in the photopeak. Greyed "
    "out for radioactive nuclei, whose decay gamma directions are not "
    "GARUDA's to choose. See Help for the full account.";

static const char* const INFO_IMPORT_ENERGY_DIST =
    "Import energy dist. file:\n"
    "Loads a custom energy distribution from a file instead of using a single "
    "energy, for a beam source with a spectrum of its own (e.g. the bundled "
    "AmBe neutron distribution).";

static const char* const INFO_HELP_BUTTON =
    "Help:\n"
    "Opens help.html - the manual's entry page - in your browser. From there, "
    "one page per topic in help/: every control in more detail, the two "
    "panels, batch mode, the output file formats and troubleshooting.";

// Shared by every mm/cm/in radio button (see MyMainFrame::make_unit_selector()).
static const char* const INFO_UNIT_SEL =
    "Unit (mm / cm / in):\n"
    "The unit of the entries on this row - the paired dimensions that share a "
    "row share this one selector, so they always use the same unit. GARUDA "
    "converts each value to whatever unit the simulation expects, and a batch "
    "sweep of a quantity reads its range in that quantity's own unit.\n"
    "The small line under each entry repeats that value in the other measuring "
    "system - inches while this is set to mm or cm, centimetres while it is "
    "set to in. It is display only.";

// ---- Detector column ----

static const char* const INFO_DET_DIA_CHECKBOX =
    "Diameter:\n"
    "Ticked: the inner and outer radius entries below hold diameters instead "
    "of radii, and each value is halved before use (the labels change to "
    "match). Cylinder only - the other shapes disable and reset it.";

static const char* const INFO_DET_LENGTH =
    "Length (detector):\n"
    "Depth of the crystal along the source-detector line, i.e. how much "
    "material the gammas travel through. Unused for spheres. This entry, the "
    "two radii next to it and the mm/cm/in buttons at the end of the row all "
    "share one "
    "unit. Sweepable in batch mode.";

static const char* const INFO_DET_INNER_RADIUS =
    "Inner radius:\n"
    "Inner radius of the crystal, transverse to the source-detector line; 0 "
    "gives a solid volume rather than an annular one. For a box this is the "
    "breadth instead, and for a hexagonal or pentagonal prism it is a "
    "flat-to-centre (apothem) distance. For a tapered crystal it is not an "
    "inner radius at all but the FRONT (source-facing) apothem, the small end "
    "of the truncated pyramid - the caption changes to say so. Except for a "
    "box and the tapers it must be strictly less than the outer radius, or "
    "GARUDA refuses to run.";

static const char* const INFO_DET_OUTER_RADIUS =
    "Outer radius:\n"
    "Outer radius of the crystal, transverse to the source-detector line. For "
    "a box this is the height instead, and for a hexagonal or pentagonal "
    "prism a flat-to-centre (apothem) distance. For a tapered crystal it is "
    "the BACK apothem, the large end of the truncated pyramid. Shares its "
    "unit selector with the detector length and the inner radius.";

static const char* const INFO_AL_COVER =
    "Detector cover:\n"
    "Ticked: a can surrounds the crystal, and the gammas cross it before "
    "reaching the crystal. Its material, thickness and crystal gap controls "
    "grey out while this is unticked.\n"
    "The can takes the crystal's own cross-section: a tube around a cylinder, "
    "and a five- or six-sided shell around a prism or a taper - tapering with "
    "it, so the gap is the same all the way down. It is not built for a box or "
    "a sphere. In every case it stands off the sides by the gap and a disc "
    "closes the front.\n"
    "The curved cover and the front disc are separate pieces here: each has "
    "its own material and its own thickness on the two rows below.";

static const char* const INFO_AL_CURVED_COVER =
    "Curved cover:\n"
    "The part of the casing that wraps the crystal's SIDES - a tube around a "
    "cylinder, a five- or six-sided shell around a polygon - together with the "
    "inner tube that lines a bore when the crystal has one. Its material and "
    "thickness are set on this row, independently of the front disc's.";

static const char* const INFO_AL_FRONT_DISC =
    "Front disc:\n"
    "The flat piece closing the casing on the source side, so it is the only "
    "part of the casing a gamma travelling straight from the source to the "
    "crystal has to cross. Its material and thickness are set on this row, "
    "independently of the curved cover's - a thin aluminium disc in front of a "
    "lead-shielded barrel is an ordinary setup, not a special case.";

static const char* const INFO_AL_CURVED_THICKNESS =
    "Thickness (curved cover):\n"
    "Wall thickness of the tube/shell around the crystal's sides. The mm/cm/in "
    "buttons on the row above set the unit for this, the front disc's "
    "thickness and the crystal gap alike. Used only while the cover is ticked.";

static const char* const INFO_AL_FRONT_THICKNESS =
    "Thickness (front disc):\n"
    "How much material sits between the source and the crystal face - the "
    "front disc's own thickness, which need not match the curved cover's. "
    "Shares its unit selector with the rest of the cover. Used only while the "
    "cover is ticked.";

static const char* const INFO_AL_CURVED_MATERIAL_ALUMINIUM =
    "Aluminium (curved cover):\n"
    "Makes the tube/shell around the crystal's sides aluminium - the default, "
    "and what an ordinary detector can is made of. Used only while the cover "
    "is ticked.";

static const char* const INFO_AL_CURVED_MATERIAL_LEAD =
    "Lead (curved cover):\n"
    "Makes the tube/shell around the crystal's sides lead, i.e. a side shield "
    "rather than a can: it stops most of what reaches the crystal from the "
    "sides, which is what collimating a detector on the source is for. Used "
    "only while the cover is ticked.";

static const char* const INFO_AL_FRONT_MATERIAL_ALUMINIUM =
    "Aluminium (front disc):\n"
    "Makes the disc facing the source aluminium - the default, and nearly "
    "transparent to the gammas the detector is there to count. Used only while "
    "the cover is ticked.";

static const char* const INFO_AL_FRONT_MATERIAL_LEAD =
    "Lead (front disc):\n"
    "Makes the disc facing the source lead, which absorbs a large part of the "
    "photopeak the detector would otherwise see - an attenuator in the beam, "
    "not a window. Used only while the cover is ticked.";

static const char* const INFO_AL_GAP =
    "Crystal gap:\n"
    "Vacuum gap between the inside of the cover and the crystal surface. Its "
    "unit selector is the one this whole cover uses. Used only while the cover "
    "is ticked.";

static const char* const INFO_DET_SOURCE_DIS =
    "Source distance (detector):\n"
    "Distance from the source to the centre of this detector's crystal - not "
    "to its face. The source sits at the origin of the simulated world and the "
    "detector is placed this far from it, in the direction set by the angle "
    "below. Each detector has its own distance. Sweepable in batch mode, where "
    "the sweep drives the detector selected above and leaves the others alone. "
    "Shares its unit selector with Src Y and Src Z.";

static const char* const INFO_DET_ANGLE =
    "Detector angle:\n"
    "Where this detector sits on an arc of the above radius around the source, "
    "in degrees from the beam axis (+z), measured in the zx plane. 90 (the "
    "default) puts it on +x, square-on to the chamber wall; 0 would put it "
    "downstream along the beam and 135 at a backward angle.\n"
    "Only the detector and its Al casing move with it - the source, plastic "
    "cover, target ladder and chamber walls are fixed in the lab frame, so a "
    "detector away from 90\xB0 is no longer behind a wall. With several "
    "detectors this is usually the only entry that differs between them.\n"
    "-180 to 180 is accepted. A negative angle is the mirror of the positive "
    "one - -t is angle t with the azimuth turned by 180\xB0 - so a pair quoted "
    "in the lab as +/-135\xB0 can be typed as written.";

static const char* const INFO_DET_AZIMUTH =
    "Azimuth:\n"
    "Turns this detector's direction about the beam axis, in degrees. The "
    "angle beside it says how far the detector is from the beam; this says "
    "which way round it sits.\n"
    "0 (the default) is the zx plane on the +x side - where every detector was "
    "before there was an azimuth, so leaving it at 0 reproduces the old "
    "geometry exactly. 180 puts the detector on the OPPOSITE side of the "
    "source, which with angle 90 makes a pair facing each other across the "
    "target. 90 lifts it straight out of that plane.\n"
    "Together the two angles reach anywhere on the sphere around the source.\n"
    "-360 to 360 is accepted: a negative azimuth is the same turn taken the "
    "other way round the beam, so -90 and 270 are the same position. Two "
    "spellings of one position (angle -135 / azimuth 0 and angle 135 / "
    "azimuth 180) still count as different runs, so they do not share a "
    "saved spectrum.";

static const char* const INFO_DET_ROLL =
    "Roll:\n"
    "Turns this detector about its OWN axis, in degrees, without moving it. "
    "The angle and azimuth beside it say WHERE the detector is; the roll says "
    "which way up it is when it gets there.\n"
    "It changes nothing for a cylinder or a sphere - they look the same from "
    "every side. For a box it swings the breadth and height directions round "
    "the axis, and for a hexagon, a pentagon or one of the tapers it turns the "
    "flats. That is what an array of tapered polygons needs: the crystals only "
    "mate face to face if each one is rolled to line its flats up with its "
    "neighbours', which is how the 32-crystal 4pi array in saved_parameters "
    "closes into a shell.\n"
    "0 (the default) is the orientation the other two angles give on their "
    "own, so leaving it there reproduces every setup made before the roll "
    "existed. -360 to 360 is accepted, and it is right-handed about the "
    "detector axis - looking from the source outwards along it, a positive "
    "roll turns the crystal clockwise. A roll of 360/sides brings a polygon "
    "back onto itself.";

static const char* const INFO_NO_OF_DETECTORS =
    "Number of detectors:\n"
    "How many detectors the setup has, up to 32. Each one has its own shape, "
    "material, dimensions, source distance, angle and aluminium casing, so a "
    "LaBr3 cylinder at 90\xB0 can sit beside a bare BGO prism at 45\xB0.\n"
    "Raising the count copies the settings of detector 1 into each new "
    "detector, so usually only its angle needs changing. Lowering it keeps "
    "what the dropped detectors were set to, in case the count goes back up.\n"
    "Every run fills one spectrum per detector, and 'Export spectrum' writes "
    "one file per detector, each with its own efficiencies.";

static const char* const INFO_DET_SELECT =
    "Editing detector:\n"
    "Which detector the controls below refer to. This column holds one set of "
    "controls and they always describe the detector selected here - the "
    "settings of the others are kept and come back when you select them "
    "again.\n"
    "It changes nothing about the simulation itself: every detector listed by "
    "'Number of detectors' is built and read out, whichever one is on screen. "
    "It does decide which detector a batch sweep of source distance or "
    "detector length drives, and whose material picker a multi-material batch "
    "runs over.";

static const char* const INFO_TARGET_LADDER =
    "Target ladder:\n"
    "Ticked: a square plate with a central hole - where the target itself sits "
    "- is placed at the source position, hole axis perpendicular to the "
    "detector axis. The plate therefore stands edge-on to the detector and "
    "partially blocks gammas leaving the hole. Off by default; its material "
    "and dimension controls grey out while it is unticked.";

static const char* const INFO_LADDER_MATERIAL_COPPER =
    "Copper (ladder material):\n"
    "Makes the target ladder copper. Used only while the target ladder is "
    "ticked.";

static const char* const INFO_LADDER_MATERIAL_ALUMINIUM =
    "Aluminium (ladder material):\n"
    "Makes the target ladder aluminium - the lightest of the three, so the "
    "least absorbing. Used only while the target ladder is ticked.";

static const char* const INFO_LADDER_MATERIAL_TANTALUM =
    "Tantalum (ladder material):\n"
    "Makes the target ladder tantalum - the default, and the most absorbing of "
    "the three. Used only while the target ladder is ticked.";

static const char* const INFO_LADDER_SIDE =
    "Side (target ladder):\n"
    "Side length of the square ladder plate. The mm/cm/in buttons at the end "
    "of this "
    "row sets the unit for all three ladder dimensions. Used only while the "
    "target ladder is ticked.";

static const char* const INFO_LADDER_HOLE_DIA =
    "Hole dia. (target ladder):\n"
    "Diameter of the central hole in the ladder plate, where the target sits. "
    "Shares its unit selector with the other two ladder dimensions.";

static const char* const INFO_LADDER_THICKNESS =
    "Thickness (target ladder):\n"
    "Thickness of the ladder plate - the material gammas leaving the hole at "
    "an angle have to cross. Shares its unit selector with the other two "
    "ladder dimensions.";

static const char* const INFO_WALL_DISC =
    "Chamber wall:\n"
    "Ticked: a pair of steel or aluminium discs, one on the +x axis (the "
    "90\xB0 viewing direction) and one facing it on -x, modelling the two "
    "vessel walls the gammas must pass through with the source between them. "
    "Both have the same material and dimensions and sit the same distance from "
    "the source; their faces are perpendicular to x and they stay there "
    "regardless of the detector angle. Off by default; the material and "
    "dimension controls grey out while it is unticked.";

static const char* const INFO_WALL_MATERIAL_STEEL =
    "Steel (wall material):\n"
    "Makes the reaction chamber wall disc steel - the default. Used only while "
    "the wall is ticked.";

static const char* const INFO_WALL_MATERIAL_ALUMINIUM =
    "Aluminium (wall material):\n"
    "Makes the reaction chamber wall disc aluminium, which attenuates less "
    "than steel. Used only while the wall is ticked.";

static const char* const INFO_WALL_THICKNESS =
    "Thickness (chamber wall):\n"
    "Thickness of each chamber wall disc along z - how much wall material the "
    "gammas cross. The mm/cm/in buttons at the end of this row set the unit "
    "for all "
    "three wall dimensions.";

static const char* const INFO_WALL_RADIUS =
    "Radius (chamber wall):\n"
    "Radius of each chamber wall disc. A disc only shadows the detector out to "
    "this radius, so a small one leaves off-axis paths unobstructed. Shares its "
    "unit selector with the other two wall dimensions.";

static const char* const INFO_WALL_DISTANCE =
    "Distance (chamber wall):\n"
    "How far from the source the wall discs sit, measured along x - one at "
    "+this, one at -this, so the number is the source-to-wall gap on either "
    "side. A detector at the default 90\xB0 (azimuth 0 or 180) looks straight "
    "through the centre of one of them. Shares "
    "its unit selector with the other two wall dimensions.";

static const char* const INFO_TABLE =
    "Wooden table:\n"
    "Ticked: a solid wooden slab is placed underneath the whole setup - the "
    "bench the detectors and the chamber stand on. It belongs to the lab, not "
    "to any detector, so it stays put whatever angle a detector is moved to. "
    "Gammas that miss the crystals can scatter off it and back into them, "
    "which is what it is here to model: expect a slightly larger background "
    "continuum with it on. Off by default; its dimension and position "
    "controls grey out while it is unticked.";

static const char* const INFO_TABLE_LENGTH =
    "Length (wooden table):\n"
    "Extent of the table top along the beam axis (+z). The mm/cm/in buttons "
    "at the end of this row set the unit for all three table dimensions - not "
    "for the position row below, which has its own.";

static const char* const INFO_TABLE_BREADTH =
    "Breadth (wooden table):\n"
    "Extent of the table top across the beam, along x - the 90\xB0 viewing "
    "direction. Shares its unit selector with the other two table dimensions.";

static const char* const INFO_TABLE_HEIGHT =
    "Height (wooden table):\n"
    "Thickness of the table top itself, measured vertically (along y) - not "
    "the height it stands at, which is set by the Y position below. Shares "
    "its unit selector with the other two table dimensions.";

static const char* const INFO_TABLE_POS_X =
    "X (wooden table):\n"
    "Where the CENTRE of the slab sits across the beam, measured from the "
    "source at the origin. 0 centres it under the source. The mm/cm/in "
    "buttons at the end of this row set the unit for all three position "
    "values.";

static const char* const INFO_TABLE_POS_Y =
    "Y (wooden table):\n"
    "Height of the CENTRE of the slab above the source, i.e. how far below "
    "the setup the table hangs - so this is normally negative (the default is "
    "-30 cm). Make it more negative to move the table further away and weaken "
    "the scattering it contributes. Shares its unit selector with the other "
    "two position values.";

static const char* const INFO_TABLE_POS_Z =
    "Z (wooden table):\n"
    "Where the CENTRE of the slab sits along the beam, measured from the "
    "source. 0 centres it under the source. Shares its unit selector with the "
    "other two position values.";

// ---- Primary functions column ----

static const char* const INFO_CLEAR_BUILD =
    "Clear build folder:\n"
    "Empties src/build. Use it before a clean rebuild - in particular if make "
    "starts failing after the simulation's C++ source was edited.";

static const char* const INFO_BUILD =
    "Build (CMAKE + MAKE):\n"
    "Runs cmake and then make -j<CPU Cores> in src/build, stopping at the "
    "first failure. Only needed when the simulation's C++ source changes, not "
    "when parameters here change. Watch the terminal for its output.";

static const char* const INFO_VIS_MODE =
    "Visualisation:\n"
    "Ticked: the Geant4 viewer opens during the run and draws the geometry and "
    "tracks; close it to let the run continue. The sub-options below grey out "
    "while this is unticked, and GARUDA unticks it automatically above 100 "
    "events.";

static const char* const INFO_SHOW_AXES =
    "Show axes:\n"
    "Draws scaled x/y/z axes and a scale bar in the Geant4 viewer, which makes "
    "the geometry's size and orientation easy to read.";

static const char* const INFO_WIREFRAME_HEADING =
    "Wireframe:\n"
    "The three boxes below pick, per volume, whether the Geant4 viewer draws "
    "it as a wireframe or as a solid. Wireframe lets you see what is inside a "
    "volume. The world volume is always wireframe and has no box of its own.";

static const char* const INFO_DET_WIREFRAME =
    "Detector (wireframe):\n"
    "Ticked: the crystal is drawn as a wireframe in the Geant4 viewer instead "
    "of solid, so tracks inside it stay visible.";

static const char* const INFO_AL_WIREFRAME =
    "Detector cover (wireframe):\n"
    "Ticked: the casing - curved cover and front disc alike - is drawn as a "
    "wireframe in the Geant4 viewer instead of solid, so the crystal inside it "
    "stays visible.";

static const char* const INFO_PLASTIC_WIREFRAME =
    "Plastic cover (wireframe):\n"
    "Ticked: the plastic disc over the source is drawn as a wireframe in the "
    "Geant4 viewer instead of solid.";

static const char* const INFO_BATCH_MODE =
    "Batch mode:\n"
    "Ticked: Run Simulation sweeps one quantity from Min to Max in steps of "
    "Step, running a full simulation at each step and recording each one's "
    "efficiencies in one exported_spectra/<name>_batch.txt summary. Ticking "
    "two or more isotopes or materials instead runs one simulation per "
    "combination, which needs no sweep. The summary is named like the spectra "
    "themselves, except that the slot for the swept quantity carries a marker "
    "(Esweep/Dsweep/Lsweep, or isoBatch/matBatch) rather than one step's value.";

static const char* const INFO_BATCH_QUANTITY_ENERGY =
    "Particle energy (sweep):\n"
    "Sweeps the primary particle's energy, in keV. Not available for "
    "radioactive nuclei, which emit at fixed energies - selecting a nuclei "
    "source moves this selector to Source distance automatically.";

static const char* const INFO_BATCH_QUANTITY_DISTANCE =
    "Source distance (sweep):\n"
    "Sweeps the detector-centre-to-source distance. The range is read in "
    "whatever unit that entry's own mm/cm/in buttons are set to.";

static const char* const INFO_BATCH_QUANTITY_LENGTH =
    "Detector length (sweep):\n"
    "Sweeps the detector length. The range is read in whatever unit the "
    "detector dimensions selector is set to.";

static const char* const INFO_BATCH_QUANTITY_SOURCE_Y =
    "Source Y (sweep):\n"
    "Sweeps the source's Y position, in whatever unit that entry's own "
    "mm/cm/in buttons are set to. Min/Max may be negative, unlike the other "
    "sweepable quantities.";

static const char* const INFO_BATCH_QUANTITY_SOURCE_Z =
    "Source Z (sweep):\n"
    "Sweeps the source's Z position. See Source Y (sweep) - the same notes "
    "on unit and sign apply.";

static const char* const INFO_BATCH_MIN =
    "Min:\n"
    "First value of the batch sweep, in the unit named in the label - that of "
    "the swept quantity's own selector. Must not exceed Max. Editable only "
    "while batch mode is ticked.";

static const char* const INFO_BATCH_MAX =
    "Max:\n"
    "Last value of the batch sweep, in the unit named in the label. The sweep "
    "stops once the value would pass it. Editable only while batch mode is "
    "ticked.";

static const char* const INFO_BATCH_STEP =
    "Step:\n"
    "Increment between successive batch runs, in the unit named in the label. "
    "Must be greater than zero. Editable only while batch mode is ticked.";

static const char* const INFO_RUN_SIM =
    "Run Simulation:\n"
    "Starts the run with everything configured here, or the whole sweep in "
    "batch mode. While one is in progress it turns red and reads Stop "
    "Simulation (or Stop Batch), and clicking it then kills the running "
    "simulation immediately and cancels any remaining sweep steps. Progress "
    "goes to the terminal and to sim_run_log.txt.";

// ---- Analysis column ----

static const char* const INFO_STATUS_LABEL =
    "Status:\n"
    "Shows what GARUDA is doing right now - Ready, building, running, "
    "plotting. The detailed output of each of those goes to the terminal, not "
    "here.";

static const char* const INFO_PLOT_SPEC =
    "Plot spectrum:\n"
    "Merges the per-thread output_t*.root files into output.root with hadd, "
    "deletes the per-thread files, then draws the spectrum on a log-y axis: "
    "raw in black, Gaussian-broadened in green. The broadening comes from the "
    "detector material used in the last run, so there is nothing to configure.";

static const char* const INFO_PLOT_DET_SELECT =
    "Detectors to plot:\n"
    "Detector numbers, one per box - six boxes on one row, so any six of the "
    "last run's detectors can be overlaid in any order. Six is the limit "
    "because it is what the plot can distinguish: each detector adds its raw "
    "and resolution-broadened curve plus a legend line, and the curve colours "
    "cycle through six, so a seventh would repeat a colour on an already "
    "crowded canvas. Which six is free - detector 7 against detector 30 is the "
    "same one-row selection as the first two.\n"
    "A box set to 0 is unused, and with all of them at 0 the file's detectors "
    "are plotted, up to the same six - a file holding more says in the "
    "terminal which six it drew. A number the file has no detector for is "
    "ignored with a note, and repeats are plotted once. Export writes the "
    "plotted detectors, so this narrows the export too.";

static const char* const INFO_BROADENED_ONLY =
    "Plot only broadened spec:\n"
    "Draws the resolution-broadened curve of each spectrum and leaves the raw "
    "one out. Every curve on the canvas is then what a detector of that "
    "material would really have recorded, which is what a plot meant to be "
    "held against a measured spectrum should show - the raw curve is a Geant4 "
    "deposit spectrum with sharp lines no detector produces, and with several "
    "detectors it doubles the curves for nothing.\n"
    "Each curve keeps its detector's colour and is drawn solid, since there is "
    "no raw twin left to tell it apart from; the legend names one curve per "
    "detector instead of two.\n"
    "The raw spectra are still built - the broadening is computed from them, "
    "and Export writes the raw spectrum whether or not it was drawn. This "
    "tick changes the plot, not the files.\n"
    "Applies to the summed curve as well, and works with or without the Sum "
    "tick.";

static const char* const INFO_LINEAR_SCALE =
    "Linear y scale:\n"
    "Draws the spectrum on a linear counts axis instead of the logarithmic one "
    "it uses by default.\n"
    "Log is the default because a gamma spectrum spans orders of magnitude - "
    "photopeak, Compton continuum and backscatter are all visible at once only "
    "on a log axis, and on a linear one everything but the tallest peak lies "
    "flat against the axis.\n"
    "Tick this when the peak itself is the subject, and especially when "
    "fitting: on a linear axis a Gaussian looks like a Gaussian and the fitted "
    "baseline is the straight line it actually is, where a log axis bends that "
    "same straight line into a sag that reads as a curved background.\n"
    "The axis starts at 0 on a linear scale and at 0.1 counts on a log one, "
    "which cannot show a zero.";

static const char* const INFO_SUM_DETS =
    "Sum detectors:\n"
    "Draws one further spectrum, in red, of the energy several detectors "
    "deposited TOGETHER in each event - add-back. Which detectors: the boxes "
    "ticked below, and with none of them ticked every detector in the file - "
    "so this tick on its own gives the whole array's add-back.\n"
    "A photon that Compton scatters out of one crystal and is absorbed in its "
    "neighbour leaves a partial deposit in each and a full-energy one in "
    "neither, so it lands in both singles spectra' continua and in no "
    "photopeak. Adding up an event's deposits puts it back where it belongs, "
    "which is why the summed curve has photopeak counts the individual curves "
    "are missing - and why a close-packed array is worth building.\n"
    "The sum needs at least two detectors: the sum over one detector is that "
    "detector.\n"
    "The coincidence gate below, if set, applies to the sum as well.\n"
    "Export writes the summed spectrum as its own file, named _sum_det1+2 "
    "after the detectors that went into it, with the array's combined "
    "efficiencies.\n"
    "Ignored during a batch run.";

static const char* const INFO_SUM_ONLY =
    "Plot only sum spec:\n"
    "Draws the summed spectrum and nothing else - no curve for any individual "
    "detector. The array's add-back spectrum on an axis of its own, which is "
    "what you want once the comparison with the singles spectra has been made "
    "and the sum is the measurement.\n"
    "The detectors' own spectra are not built rather than built and hidden, so "
    "Export writes the one file too. That is the point of it: exporting an "
    "array's spectrum should not also write thirty-two singles files nobody "
    "asked for.\n"
    "There is no way to say this with the Plot detectors boxes, whose empty "
    "state means every detector - a row whose blank is 'all' cannot spell "
    "'none'.\n"
    "Asked for when there is nothing to sum - fewer than two detectors in the "
    "sum - it is ignored with a note and the ordinary plot is drawn, rather "
    "than leaving an empty canvas.\n"
    "Has no effect unless the Sum tick is on.";

static const char* const INFO_SUM_DET_SELECT =
    "Sum these detectors:\n"
    "Which detectors the summed (red) curve adds up: one tick per detector the "
    "setup can hold, captioned with that detector's number, four rows of "
    "eight. Tick the ones to add together - clicking the number does the same "
    "as clicking the box. Not limited to six the way the Plot detectors block "
    "is: six is a limit on how many curves can be told apart, and the sum is "
    "one curve however many detectors go into it.\n"
    "None of them ticked means EVERY detector in the file - the whole-array "
    "add-back, which is what the Sum tick does on its own.\n"
    "The sum is its own selection and never follows the Plot detectors boxes: "
    "a detector ticked here need not be plotted, and a plotted one is not in "
    "the sum unless it is ticked. That is the point of two blocks - a clover's "
    "four leaves can be summed into one spectrum and drawn beside a different "
    "detector's singles spectrum. The sum reads the detectors' columns from "
    "the simulation output, not their curves, so a detector contributes "
    "whether or not it is drawn.\n"
    "The ticks describe the setup, not the last run: one for a detector the "
    "simulation output does not hold is left out with a note in the terminal. "
    "At least two must survive, or there is nothing to sum and the spectra are "
    "drawn on their own.\n"
    "Has no effect unless the Sum tick above is on.";

static const char* const INFO_COINC_DET =
    "Coincidence with detector:\n"
    "Plots each selected detector's spectrum from only those events in which "
    "THIS detector also fired, instead of from every event - so with two "
    "detectors facing a source, gating detector 1 on detector 2 leaves the "
    "events where one photon deposited energy in both, and the two spectra "
    "sum to the full gamma energy.\n"
    "0 turns the gate off and plots the ordinary singles spectrum.\n"
    "There is no coincidence TIMING window to set (the two MeV boxes beside "
    "this one are an energy window on the gating detector, a different "
    "thing). Every row of the simulation "
    "output is one event, one event is one primary particle and everything it "
    "produced, so two detectors firing in the same row were hit by the same "
    "photon - the event is the window. A real setup needs a resolving time to "
    "tell that case from two unrelated decays arriving together, which cannot "
    "happen here because separate decays are separate events; and the flight "
    "time between two detectors on a bench is well under a nanosecond, far "
    "below the timing a scintillator could resolve anyway.\n"
    "A detector gated on itself is left ungated - the condition would be no "
    "more than 'this detector fired'.\n"
    "Ignored during a batch run, whose summary reports singles efficiencies.";

static const char* const INFO_COINC_THRESH =
    "Coincidence window, lower limit:\n"
    "How much energy the gating detector must have deposited, in MeV, for the "
    "event to count as a coincidence - the discriminator level you would set "
    "on it in a real measurement. 0, the default, means any deposit at all, "
    "which is the ideal-electronics case. Raise it to cut the low-energy "
    "scatters that a real threshold would never have triggered on. With the "
    "upper limit beside it left at 0 this is all there is to the gate, and it "
    "behaves as a plain threshold.\n"
    "MeV, not keV: this is a window on the spectrum's own x axis, so a limit "
    "is read straight off the plot - 0.5 here is the 0.5 on the axis, and as "
    "many decimals as you type are kept.";

static const char* const INFO_COINC_THRESH_HI =
    "Coincidence window, upper limit:\n"
    "The top of the energy window on the gating detector, in MeV. With both "
    "limits set the gate accepts only the events whose deposit in that "
    "detector fell BETWEEN them, which is how you gate on a peak rather than "
    "on everything above a level - 0.481 to 0.541 around a 0.511 MeV line, say, "
    "keeping the full-energy events and leaving out the Compton continuum "
    "above and below.\n"
    "0, the default, means no upper edge: the gate is then the plain "
    "threshold the lower limit sets on its own.\n"
    "An upper limit at or below the lower one would accept nothing, so it is "
    "ignored with a note in the terminal and the spectrum is drawn with the "
    "lower limit alone.\n"
    "The window is on the DEPOSITED energy in the gating detector, not on the "
    "photon's original energy - a full-energy peak window still lets through "
    "any event that happened to deposit that much.";

static const char* const INFO_FIT_PEAK =
    "Fit peak:\n"
    "Fits the energy window below with a Gaussian peak over a polynomial "
    "baseline and puts the centroid, FWHM, resolution and peak counts in the "
    "Information panel. The fitted curve is drawn over the spectrum in violet, "
    "with its baseline under it as a dashed violet line - the peak counts are "
    "the area between those two, so the dashed line is what says whether that "
    "number can be trusted. The full numbers, with their uncertainties and the fit's "
    "chi2/ndf, go to the terminal for every fitted spectrum.\n"
    "The fit is done on the RESOLUTION-BROADENED curve, not the raw one. A raw "
    "Geant4 photopeak is a full-energy line one bin wide - fitting it would "
    "measure the binning, not a detector - so the broadened curve is the only "
    "one with a width worth quoting. This works whether or not 'Plot only "
    "broadened spec' is ticked.\n"
    "Every plotted spectrum is fitted, the summed curve included, each in the "
    "same window. The panel shows the SELECTED detector's numbers, like the "
    "efficiencies above them; the terminal has them all.\n"
    "Peak counts are the Gaussian's own area, with the baseline under it taken "
    "out - it is the peak's counts, not the window's.\n"
    "Ignored during a batch run, which opens no plot.";

static const char* const INFO_FIT_RANGE =
    "Fit range:\n"
    "The energy window the fit runs over, in MeV - the low and high edges of "
    "the region containing the peak. Leave a few FWHM of baseline on each side "
    "of the peak: the baseline is fitted from the window's ends, so a window "
    "cut tight around a peak has nothing left to measure the continuum with "
    "and gives the peak the continuum's counts.\n"
    "The window is on the spectrum's energy axis, which runs 0-10 MeV in 1 keV "
    "bins, so 0.6-0.7 is a hundred bins - the numbers here are the ones under "
    "the peak on the plot, in the axis' own unit, and the centroid that comes "
    "back is in MeV too. Below ten bins wide the fit is "
    "refused with a note - fewer bins than the model has parameters is not a "
    "measurement.\n"
    "Peaks are seeded from the tallest bin above the baseline inside the "
    "window, so the window is also how you say WHICH peak to fit: put it "
    "around the one you want, and no other peak of the spectrum takes part.";

static const char* const INFO_FIT_TWO_PEAKS =
    "Two peaks:\n"
    "Fits two Gaussians in the window instead of one - for a doublet, or for "
    "two lines close enough that one sits on the other's tail.\n"
    "They share a single baseline and are fitted together, which is the point: "
    "fitted one at a time, each would be handed the other's counts as "
    "continuum. The panel and the terminal then report both, in energy order.\n"
    "The second peak is seeded from the tallest bin left once the first peak's "
    "own +-3 sigma is out of the way, so it lands on the doublet's smaller "
    "member rather than on the big one's shoulder. If there is nothing left to "
    "find, a single peak is fitted instead and the terminal says so.";

static const char* const INFO_FIT_QUAD_BASELINE =
    "Quadratic baseline:\n"
    "Puts a parabola (pol2) under the peaks instead of a straight line "
    "(pol1).\n"
    "A straight line is right for most windows: over a few FWHM the Compton "
    "continuum is locally straight. Tick this when the window sits somewhere "
    "the continuum is visibly curving - on the shoulder of a Compton edge or a "
    "backscatter bump, or on a wide window low in the spectrum - where a "
    "straight baseline would be forced through a curve and would take the "
    "difference out of the peak's counts.\n"
    "It costs one parameter; with a genuinely straight background it buys "
    "nothing and only loosens the fit, so it is off by default.";

static const char* const INFO_GEOM_FRAC_METHOD =
    "Use analytic formula for geometric fraction:\n"
    "Export's Geometric fraction (Omega/4pi) column - the fraction of an "
    "isotropic point source's emissions that geometrically reach the "
    "detector's crystal, which the intrinsic efficiency divides the absolute "
    "one by - can come from either of two methods.\n"
    "Unticked (default): the run's own simulated photon hits on the crystal, "
    "i.e. the fraction of emitted gammas Geant4 actually tracked across the "
    "crystal's boundary. This is what the run really saw, dead-layer "
    "attenuation and all, and handles any crystal shape - annular, tilted, "
    "tapered, polygonal - that an on-axis disc cannot. Falls back to the "
    "analytic formula below only when the output.root has no hit data (an "
    "old file, or a sim executable built before it recorded hits).\n"
    "Ticked: always use the analytic on-axis solid-disc formula instead, "
    "Omega/4pi = (1 - d/sqrt(d^2+r^2))/2 from the detector's outer radius "
    "and face-to-source distance alone. No physics, no energy dependence, "
    "and no notion of a bore through an annular crystal or of an off-axis, "
    "tapered or polygonal one - it overstates the true fraction for any of "
    "those. Useful to compare against the simulated figure, or when the "
    "crystal shape makes the simulated hit count the less trustworthy of the "
    "two.";

static const char* const INFO_EXPORT_SPEC =
    "Export to ASCII file:\n"
    "Writes the plotted spectrum, a full dump of the run's parameters and the "
    "detection/photopeak efficiencies to exported_spectra/. The filename "
    "carries five parameters plus a hash of all of them, so it never grows and "
    "identical runs never overwrite each other (they get _002, _003, ...). "
    "Every parameter left out of the name is in the file: the '#|' block near "
    "the top lifts back out into a loadable .gset with "
    "sed -n 's/^#| //p' <file> > run.gset. Stays disabled until Plot spectrum "
    "has built a spectrum for it to read.";

static const char* const INFO_SAVE_SETTINGS =
    "Save Settings:\n"
    "Writes every widget's current value to a plain-text .gset file (one "
    "key = value line per setting) through a file dialog that defaults to "
    "saved_parameters/, so a configuration can be reproduced exactly later.";

static const char* const INFO_LOAD_SETTINGS =
    "Load Settings:\n"
    "Applies a saved .gset file back onto every matching widget and re-runs "
    "the checks and greying-out that follow an interactive change. Missing "
    "keys keep their current value, so a hand-edited partial file loads fine. "
    "The loaded configuration is validated immediately.";

static const char* const INFO_EXIT =
    "Exit:\n"
    "Closes GARUDA. A simulation already running in the background is not "
    "killed by this - stop it first if you want it gone.";
