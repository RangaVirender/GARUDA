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

#include "construction.hh"
#include "vGlobalVariables.hh"

// ===================== Coordinate convention =========================
// The SOURCE (the target) sits at the world origin (0,0,0) and every volume is
// placed with respect to it.
//
// The BEAM runs along the +z axis, through the target-ladder hole at the
// origin. That makes the two detector angles the textbook spherical pair:
// angle is the polar angle from +z (i.e. from the beam, the scattering angle
// the setup is quoted in) and azimuth is measured in the xy plane from +x
// towards +y, a right-handed rotation about the beam. Detector i's direction
// is therefore
//
//     (sin(angle) cos(azimuth), sin(angle) sin(azimuth), cos(angle))
//
// which in the azimuth = 0 plane is (sin(angle), 0, cos(angle)), and
// gDetectors[i].sourceDis is the distance from the origin to that detector's
// CRYSTAL CENTRE along it. 90 deg therefore puts a detector on the +x axis,
// looking squarely through the chamber wall - the geometry this program
// started with, and still the default for detector 1. 0 deg would put it
// downstream along the beam itself, 135 deg at a backward angle.
//
// The axes drawn in the viewer (/vis/scene/add/axes) are these axes: red +x,
// green +y, blue +z. So the beam is blue, a detector at the default angle 90 /
// azimuth 0 sits on red, and azimuth 90 swings it towards green.
//
// A third angle, the ROLL, turns a detector about its own axis without moving
// it: the pair above says where the detector is, the roll says which way up it
// is there. It matters only for a crystal that is not round - a box or a
// polygon - and 0 is the frame the other two give on their own.
//
// Everything belonging to a detector (crystal, front/inner/outer Al cover) is
// positioned through DetectorTransform(i), i.e. in a local frame whose origin
// is that detector's crystal centre and whose +z runs from the source
// outwards. So the whole assembly is built once per detector, with nothing
// recomputed per angle, and detectors need not resemble each other in shape,
// material, size or casing.
//
// Nothing else rotates with a detector. The target ladder stays at the
// origin, and the chamber walls stay on the x axis with their faces
// perpendicular to it (i.e. the 90 deg viewing direction), one either side of
// the source - all of them are fixed in the lab frame, as in the real setup,
// and are shared by every detector. The plastic cover is the one exception:
// it belongs to the source itself, so it is placed at source_position and
// moves with it rather than staying at the origin.
//
// "The source" above is this coordinate origin - what every other placement
// in this file is measured from - and not necessarily where GPS actually
// throws primaries from any more. source_position (vGlobalVariables.hh) can
// move that point elsewhere in the lab frame, independently of everything
// else placed here; it defaults to (0,0,0), i.e. the origin, which is what
// every run before that control existed used and is still what this file's
// own geometry is built around.
// =====================================================================

//global variables
// Recorded in the simulationInfo ntuple by run.cc, one entry per detector;
// filled from the geometry actually built, in cm.
std::vector<G4double> detDiameterCm;
std::vector<G4double> detHalfLengthZ;
std::vector<G4double> detDistance;

MyDetectorConstruction::MyDetectorConstruction()
{
    DefineMaterials();

    // Half-size of the (cubic) world: the setup's own extent plus 50 cm of
    // clearance, and nothing more. The world is sized to whatever this run
    // actually builds rather than to a fixed span, so moving a detector out to
    // 5 m or standing the setup on a 2 m table grows it and a bench-top
    // geometry gets a world a metre or so across.
    //
    // The reach below is the distance from the SOURCE (the origin) to the
    // furthest point of each piece along any one axis, and the world is cubic,
    // so the largest of them is a bound in every direction at once - which is
    // what a setup needs, since a detector may sit at any angle and the pieces
    // fixed in the lab frame lie along their own axes. Every piece that is
    // actually placed has to appear here: a volume sticking out of the world
    // is an overlapping placement, which Geant4 tracks through with undefined
    // results rather than rejecting.
    G4double furthest_reach = 0.;
    auto extend_reach = [&furthest_reach](G4double reach)
    { if (reach > furthest_reach) furthest_reach = reach; };

    // Detectors: source-to-crystal-centre distance plus the full crystal
    // length and outer radius plus the casing - generous (it adds the whole
    // length rather than half of it), which is the right side to err on.
    for (const DetectorSpec& d : gDetectors)
    {
        G4double reach = d.sourceDis + d.length + d.outerRadius;
        // Whichever of the casing's two pieces sticks out furthest: the curved
        // cover sets the radial extent and the front disc the axial one, and
        // the world has to hold both.
        if (d.alCover) reach += d.alGap + std::max(d.alCurvedThickness, d.alFrontThickness);
        extend_reach(reach);
    }

    // The pieces fixed in the lab frame. The plastic cover sits ON the source,
    // so it moves with source_position - its reach is that offset plus its own
    // half-extent along whichever axis is largest (thickness along x, radius
    // across y/z). The target ladder also sits ON the source, so its own
    // half-extents are its reach; the chamber walls stand off along x, so
    // theirs is that distance plus half their thickness, against their radius
    // across it.
    if (plastic_cover_status_string == "plastic_cover_ON")
        extend_reach(std::max({
            std::fabs(source_position.x()) + plastic_cover_thickness_double*0.5,
            std::fabs(source_position.y()) + plastic_cover_dia_double*0.5,
            std::fabs(source_position.z()) + plastic_cover_dia_double*0.5 }));

    if (target_ladder_status_string == "target_ladder_ON")
        extend_reach(std::max(target_ladder_side_double*0.5, target_ladder_thickness_double*0.5));

    if (wall_disc_status_string == "wall_disc_ON")
        extend_reach(std::max(wall_distance_double + wall_thickness_double*0.5, wall_radius_double));

    // The support table is usually the largest thing in the setup and sits
    // well off the origin, so the detectors rarely decide the world size once
    // it is on. Each axis is the distance from the origin to the furthest
    // corner of the slab along that axis.
    if (table_status_string == "table_ON")
        extend_reach(std::max(
            std::max(std::fabs(table_position.x()) + table_breadth_double*0.5,
                     std::fabs(table_position.y()) + table_height_double*0.5),
                     std::fabs(table_position.z()) + table_length_double*0.5));

    // 50 cm of clearance around all of it, so nothing is ever built against
    // the boundary. The world is G4_Galactic, so what clearance there is costs
    // a run nothing.
    //
    // Note what a world this size means physically: a particle that leaves the
    // apparatus is killed at the boundary, so there is no scattering off
    // anything beyond the pieces listed above. That is the intent - the
    // simulated room is the setup - but it does mean far-field backscatter
    // into the detectors is not modelled. Put a wooden table (or a large
    // enough chamber wall) in if that matters: those ARE in the reach, so the
    // world grows to hold them and they scatter.
    xWorld = furthest_reach + 50*cm;
    yWorld = xWorld;
    zWorld = xWorld;
}

// ---- Detector placement helpers (see the convention block above) ----

G4RotationMatrix MyDetectorConstruction::DetectorRotation(size_t i) const
{
    // Built from its three columns - the images of the local x, y and z axes -
    // rather than by composing rotateY/rotateX calls. Two reasons: the columns
    // ARE the detector's frame, so the geometry can be read straight off them,
    // and there is no dependence on whether CLHEP's rotateX() multiplies from
    // the left or the right, which composing two of them would turn into a
    // silent sign error in the azimuth.
    //
    // Local +z is the detector axis, pointing from the source outwards - the
    // spherical radial unit vector e_r:
    //     (sin t cos p, sin t sin p, cos t)
    // with t the polar angle from the beam (+z) and p the azimuth about it,
    // from +x towards +y. At p = 0 this is (sin t, 0, cos t) - the zx plane,
    // exactly where detectors sat before there was an azimuth - and the whole
    // frame below reduces to a rotateY(t).
    const G4double t = gDetectors[i].angle;
    const G4double p = gDetectors[i].azimuth;

    const G4ThreeVector local_z = DetectorDirectionFromAngles(t, p);
    // Local +x: perpendicular to the axis, in the plane containing the axis
    // and the beam, pointing the way the polar angle increases - the spherical
    // e_theta. At p = 0 it is (cos t, 0, -sin t).
    const G4ThreeVector aim_x( std::cos(t)*std::cos(p),
                               std::cos(t)*std::sin(p),
                              -std::sin(t));
    const G4ThreeVector aim_y = local_z.cross(aim_x); // right-handed

    // The roll turns the detector about that axis, i.e. it spins the frame's x
    // and y within the plane across the axis and leaves the axis itself alone -
    // which is why it is applied here, to the two transverse columns, rather
    // than composed as a separate matrix. Positive roll is right-handed about
    // the axis (from local +x towards local +y), and roll 0 gives back the
    // frame above unchanged, so every setup written before roll existed builds
    // exactly as it did.
    //
    // For a cylinder or a sphere it changes nothing; for a box or a polygonal
    // crystal it is what says which way the flats face, and an array of tapered
    // polygons only closes when each crystal is rolled to mate with its
    // neighbours (see the 4pi array files in saved_parameters/).
    const G4double r = gDetectors[i].roll;
    const G4ThreeVector local_x =  std::cos(r)*aim_x + std::sin(r)*aim_y;
    const G4ThreeVector local_y = -std::sin(r)*aim_x + std::cos(r)*aim_y;

    return G4RotationMatrix(local_x, local_y, local_z);
}

G4ThreeVector MyDetectorConstruction::DetectorAxis(size_t i) const
{
    return DetectorRotation(i)*G4ThreeVector(0., 0., 1.);
}

G4Transform3D MyDetectorConstruction::DetectorTransform(size_t i, G4double axial_offset) const
{
    // G4PVPlacement's G4Transform3D constructor takes the transform of the
    // object itself (active rotation), unlike its G4RotationMatrix* form,
    // which takes the rotation of the mother frame.
    return G4Transform3D(DetectorRotation(i),
                         (gDetectors[i].sourceDis + axial_offset)*DetectorAxis(i));
}

G4double MyDetectorConstruction::CrystalAxialHalfExtent(size_t i) const
{
    return (gDetectors[i].shape == "sphere") ? gDetectors[i].outerRadius
                                             : gDetectors[i].length*0.5;
}

MyDetectorConstruction::~MyDetectorConstruction()
{}

void MyDetectorConstruction::DefineMaterials()
{
    G4NistManager *nist = G4NistManager::Instance();
//    worldMat = nist->FindOrBuildMaterial("G4_AIR");
    worldMat = nist->FindOrBuildMaterial("G4_Galactic");

    
    Na = nist->FindOrBuildElement("Na");
    I = nist->FindOrBuildElement("I");
    NaI_mat = new G4Material("NaI_mat", 3.67*g/cm3, 2);
    NaI_mat->AddElement(Na, 1);
    NaI_mat->AddElement(I, 1);
    
    La = nist->FindOrBuildElement("La");
    Br = nist->FindOrBuildElement("Br");
    LaBr3_mat = new G4Material("LaBr3_mat", 5.08*g/cm3, 2); // matches material_table.h's info-panel value
    LaBr3_mat->AddElement(La, 1);
    LaBr3_mat->AddElement(Br, 3);
    
    Cl = nist->FindOrBuildElement("Cl");
    LaCl3_mat = new G4Material("LaCl3_mat", 3.85*g/cm3, 2); // matches material_table.h's info-panel value
    LaCl3_mat->AddElement(La, 1);
    LaCl3_mat->AddElement(Cl, 3);

    Ce = nist->FindOrBuildElement("Ce");
    CeBr3_mat = new G4Material("CeBr3_mat", 5.1*g/cm3, 2);
    CeBr3_mat->AddElement(Ce, 1);
    CeBr3_mat->AddElement(Br, 3);
    
    Ge = nist->FindOrBuildElement("Ge");
    HPGe_mat = new G4Material("HPGe_mat", 5.323*g/cm3, 1);
    HPGe_mat->AddElement(Ge, 1);
    
    Al = nist->FindOrBuildElement("Al");
    AlMat = new G4Material("AlMat", 2.7 * g/cm3, 1);
    AlMat->AddElement(Al, 1);
    
    B = nist->FindOrBuildElement("B");
    B_mat = new G4Material("BMat", 2.46 * g/cm3, 1);
    B_mat->AddElement(B, 1);
    
    Gd = nist->FindOrBuildElement("Gd");
    Gd_mat = new G4Material("GdMat", 7.901 * g/cm3, 1);
    Gd_mat->AddElement(Gd, 1);

    Bi = nist->FindOrBuildElement("Bi");
    O = nist->FindOrBuildElement("O");
    BGO_mat = new G4Material("BGO_mat", 7.13 * g/cm3, 3);
    BGO_mat->AddElement(Bi, 4);
    BGO_mat->AddElement(Ge, 3);
    BGO_mat->AddElement(O, 12);

    H = nist->FindOrBuildElement("H");
    water_mat = new G4Material("Water", 1.0*g/cm3, 2);
    water_mat->AddElement(H, 2);
    water_mat->AddElement(O, 1);
    
    //------------------------Steel-------------------------------------------
    Fe = nist->FindOrBuildElement("Fe");
    Cr = nist->FindOrBuildElement("Cr");
    Ni = nist->FindOrBuildElement("Ni");
    steel = new G4Material("steel", 7.9*g/cm3, 3);
    // 304SS almost no carbon
    steel->AddElement(Fe, 70.*perCent);
    steel->AddElement(Cr, 20.*perCent);
    steel->AddElement(Ni, 10.*perCent);
    
    C = nist->FindOrBuildElement("C");
    plastic_mat = new G4Material("plastic", 0.95*g/cm3, 2);
    plastic_mat->AddElement(C, 2);
    plastic_mat->AddElement(H, 4);

    //------------------------Wood (the support table)------------------------
    // The NIST database has no wood, so it is built here from the standard
    // cellulose-based approximation: C6H10O5 at 0.7 g/cm3, the density of a
    // typical dry hardwood bench top. Only the low-Z bulk matters for what
    // the table is here to do - Compton-scatter stray gammas back towards the
    // detectors - so the exact species is not worth parameterising.
    wood_mat = new G4Material("wood", 0.7*g/cm3, 3);
    wood_mat->AddElement(C, 6);
    wood_mat->AddElement(H, 10);
    wood_mat->AddElement(O, 5);

    Ta_mat = nist->FindOrBuildMaterial("G4_Ta");
    CuMat  = nist->FindOrBuildMaterial("G4_Cu");
    // The casing's alternative to aluminium: a lead curved cover is a side
    // shield, a lead front disc an attenuator in the beam (see CoverMaterial()).
    PbMat  = nist->FindOrBuildMaterial("G4_Pb");

}


G4LogicalVolume *MyDetectorConstruction::CreateLogicalVolume(G4VSolid* solid,
                                                             const G4String& materialName,
                                                             const G4String& volumeName)
{
    G4NistManager* nist = G4NistManager::Instance();
    G4Material* material = nullptr;

    // Handle material selection
    if (materialName == "LaBr3") {material = LaBr3_mat;}
    else if (materialName == "LaCl3") {material = LaCl3_mat;}
    else if (materialName == "NaI")   {material = NaI_mat;}
    else if (materialName == "CeBr3") {material = CeBr3_mat;}
    else if (materialName == "HPGe")  {material = HPGe_mat;}
    else if (materialName == "BGO")  {material = BGO_mat;}
    else
    {
        // Unrecognised material token (e.g. a typo in a hand-edited detector
        // table - see load_detector_table() in sim.cc). Building the volume
        // with a null material would only crash later, deep in physics/cut
        // table construction, with no clue as to why - fail here instead,
        // pointing at the actual bad input.
        G4Exception("MyDetectorConstruction::CreateLogicalVolume", "InvalidMaterial",
                     FatalException,
                     ("Unknown detector material \"" + materialName + "\" for volume \"" + volumeName +
                      "\" - expected one of LaBr3, LaCl3, NaI, CeBr3, HPGe, BGO.").c_str());
    }
    // Create and return the logical volume
    return new G4LogicalVolume(solid, material, volumeName);

}
G4int MyDetectorConstruction::PolygonSides(const G4String& shape)
{
    if (shape == "hexagon"  || shape == "hexagon_taper")  return 6;
    if (shape == "pentagon" || shape == "pentagon_taper") return 5;
    return 0;
}

// Builds detector i's crystal and, when it has one, the aluminium casing
// around it. Every volume is named "<base>_<i+1>" (DetectorVolumeName), so the
// pieces of one detector can be told apart from another's in the visualisation
// and in Geant4's own overlap messages.
G4LogicalVolume *MyDetectorConstruction::ConstructDetector(size_t i)
{
    const DetectorSpec& d = gDetectors[i];

    G4LogicalVolume *crystal_logic = nullptr;

    if(d.shape == "box")
    {
        // Breadth (the inner-radius entry) along local x, height (the
        // outer-radius entry) along local y, and the length along local z, the
        // detector axis - so "detector length" is the depth the gammas travel
        // through, the same as for the cylinder and the hexagonal prism. The
        // three entries are full extents here, not radii, hence the halving.
        G4Box *box_det_solid = new G4Box(DetectorVolumeName("box_det_solid", i),
                                         d.innerRadius*0.5, d.outerRadius*0.5, d.length*0.5);
        crystal_logic = CreateLogicalVolume(box_det_solid, d.material, DetectorVolumeName("box_det_logic", i));
        new G4PVPlacement(DetectorTransform(i), crystal_logic, DetectorVolumeName("box_det_phys", i), logicWorld, false, (G4int)i, true);
    }
    else if (d.shape == "cylinder")
    {
        G4Tubs *cylinder_det_solid = new G4Tubs(DetectorVolumeName("cylinder_det_solid", i),
                                                d.innerRadius, d.outerRadius, d.length*0.5, 0., 2.0*M_PI);
        crystal_logic = CreateLogicalVolume(cylinder_det_solid, d.material, DetectorVolumeName("cylinder_det_logic", i));
        new G4PVPlacement(DetectorTransform(i), crystal_logic, DetectorVolumeName("cylinder_det_phys", i), logicWorld, false, (G4int)i, true);
    }
    else if (d.shape == "hexagon" || d.shape == "pentagon")
    {
        // Hexagonal or pentagonal prism with its axis along z, same
        // orientation as the cylinder. G4Polyhedra radii are measured to the
        // flat sides (apothem), so the GUI's inner/outer radii are
        // flat-to-centre distances; inner radius 0 gives a solid prism.
        const G4int sides = PolygonSides(d.shape);
        G4double prism_z_planes[2] = {-d.length*0.5, d.length*0.5};
        G4double prism_r_inner[2]  = {d.innerRadius, d.innerRadius};
        G4double prism_r_outer[2]  = {d.outerRadius, d.outerRadius};
        G4Polyhedra *prism_det_solid = new G4Polyhedra(DetectorVolumeName("polygon_det_solid", i), 0., 2.0*M_PI, sides, 2,
                                                       prism_z_planes, prism_r_inner, prism_r_outer);
        crystal_logic = CreateLogicalVolume(prism_det_solid, d.material, DetectorVolumeName("polygon_det_logic", i));
        new G4PVPlacement(DetectorTransform(i), crystal_logic, DetectorVolumeName("polygon_det_phys", i), logicWorld, false, (G4int)i, true);
    }
    else if (d.shape == "hexagon_taper" || d.shape == "pentagon_taper")
    {
        // A truncated pyramid: solid, five or six sided, growing from the
        // front (source-facing) apothem to the back one. Local +z runs from
        // the source outwards (see DetectorRotation), so the FRONT face is the
        // one at -length/2 and takes the innerRadius entry - which is what the
        // GUI labels "Front radius(flat)" for these shapes. The taper is what
        // lets a ring of them close into a shell: each crystal's side faces
        // lie in planes through the source, so neighbours meet edge to edge
        // with no wedge of air between them, which is how the 4pi arrays
        // (twenty hexagons and twelve pentagons, a truncated icosahedron) are
        // built.
        const G4int sides = PolygonSides(d.shape);
        G4double taper_z_planes[2] = {-d.length*0.5, d.length*0.5};
        G4double taper_r_inner[2]  = {0.0, 0.0};
        G4double taper_r_outer[2]  = {d.innerRadius, d.outerRadius};
        G4Polyhedra *taper_det_solid = new G4Polyhedra(DetectorVolumeName("taper_det_solid", i), 0., 2.0*M_PI, sides, 2,
                                                       taper_z_planes, taper_r_inner, taper_r_outer);
        crystal_logic = CreateLogicalVolume(taper_det_solid, d.material, DetectorVolumeName("taper_det_logic", i));
        new G4PVPlacement(DetectorTransform(i), crystal_logic, DetectorVolumeName("taper_det_phys", i), logicWorld, false, (G4int)i, true);
    }
    else if (d.shape == "sphere")
    {
        // Solid sphere when inner radius is 0, spherical shell otherwise
        G4Sphere *sphere_det_solid = new G4Sphere(DetectorVolumeName("sphere_det_solid", i),
                                                  d.innerRadius, d.outerRadius, 0., 2.0*M_PI, 0., M_PI);
        crystal_logic = CreateLogicalVolume(sphere_det_solid, d.material, DetectorVolumeName("sphere_det_logic", i));
        new G4PVPlacement(DetectorTransform(i), crystal_logic, DetectorVolumeName("sphere_det_phys", i), logicWorld, false, (G4int)i, true);
    }

    if(d.alCover && d.shape == "cylinder")
    {
        // Casing around the crystal, so every piece is positioned in this
        // detector's own frame via DetectorTransform(i, axial offset from the
        // crystal centre); a negative offset is towards the source.
        //
        // Two pieces, each with its own thickness and material: the CURVED
        // cover (the outer tube, and the inner one lining a bore) and the
        // FRONT disc. The curved cover's thickness is what sets every radius
        // below - it is the piece the radii belong to - and the front disc's
        // only sets how thick that disc is and how far in front of the crystal
        // its outer face ends up. So a lead front disc twice the thickness of
        // the aluminium barrel around it changes what a gamma from the source
        // crosses and nothing else about the assembly.
        G4Material* curved_mat = CoverMaterial(d.alCurvedMaterial);
        G4Material* front_mat  = CoverMaterial(d.alFrontMaterial);

        //front cover disc
        G4double front_al_inner_radius = d.innerRadius;
        G4double front_al_outer_radius = d.outerRadius + d.alGap + d.alCurvedThickness;//mm
        G4double front_al_half_thickness_double = d.alFrontThickness*0.5;//mm
        G4cout << front_al_inner_radius <<"\t" <<front_al_outer_radius <<"\t" <<front_al_half_thickness_double << G4endl;

        if(d.innerRadius > (d.alCurvedThickness + d.alGap))
        {
            //inner curved cover
            G4double inner_al_cover_inner_radius = d.innerRadius - d.alGap - d.alCurvedThickness; // mm
            G4double inner_al_cover_outer_radius = inner_al_cover_inner_radius + d.alCurvedThickness;//mm
            G4cout << inner_al_cover_inner_radius <<"\t" << inner_al_cover_outer_radius <<"\t" <<front_al_half_thickness_double << G4endl;
            // The crystal plus the gap at each end, exactly like the outer
            // tube: this piece lines the bore, so how far it runs is a matter
            // of how long the crystal is and nothing else. In particular it
            // does NOT follow the front disc's thickness - a thicker disc
            // would then push the bore lining further and further out past the
            // crystal, which is not what thickening the disc means.
            G4Tubs *inner_solidAl = new G4Tubs(DetectorVolumeName("inner_solidAl", i), inner_al_cover_inner_radius, inner_al_cover_outer_radius,
                                               d.length*0.5 + d.alGap, 0.0, 2.0*M_PI);
            G4LogicalVolume *inner_logicAl = new G4LogicalVolume(inner_solidAl, curved_mat, DetectorVolumeName("inner_logicAl", i));
            new G4PVPlacement(DetectorTransform(i), inner_logicAl, DetectorVolumeName("inner_physAl", i), logicWorld, false, (G4int)i, true);

            // The inner tube now ends where the disc begins, so the disc can
            // close the bore lining off across its front face - it reaches in
            // to the tube's own inner radius and the two meet face to face.
            front_al_inner_radius = inner_al_cover_inner_radius;
        }

        G4Tubs *front_solidAl = new G4Tubs(DetectorVolumeName("front_solidAl", i), front_al_inner_radius, front_al_outer_radius,
                                           front_al_half_thickness_double, 0.0, 2.0*M_PI);
        G4LogicalVolume *front_logicAl = new G4LogicalVolume(front_solidAl, front_mat, DetectorVolumeName("front_logicAl", i));
        new G4PVPlacement(DetectorTransform(i, -1.0*(d.length*0.5 + d.alGap + front_al_half_thickness_double)),
                          front_logicAl, DetectorVolumeName("front_physAl", i), logicWorld, false, (G4int)i, true);

        //outer curved cover
        G4double outer_al_cover_inner_radius = d.outerRadius + d.alGap; // mm
        G4double outer_al_cover_outer_radius = outer_al_cover_inner_radius + d.alCurvedThickness;//mm
        G4cout << outer_al_cover_inner_radius <<"\t" << outer_al_cover_outer_radius <<"\t" <<front_al_half_thickness_double << G4endl;
        G4Tubs *outer_solidAl = new G4Tubs(DetectorVolumeName("outer_solidAl", i), outer_al_cover_inner_radius, outer_al_cover_outer_radius,
                                           d.length*0.5 + d.alGap, 0.0, 2.0*M_PI);
        G4LogicalVolume *outer_logicAl = new G4LogicalVolume(outer_solidAl, curved_mat, DetectorVolumeName("outer_logicAl", i));
        new G4PVPlacement(DetectorTransform(i), outer_logicAl, DetectorVolumeName("outer_physAl", i), logicWorld, false, (G4int)i, true);
    }
    else if(d.alCover && PolygonSides(d.shape) > 0)
    {
        // The same casing for a polygonal crystal, built as polyhedra of the
        // crystal's own cross-section rather than as tubes: a shell standing
        // off the sides by the gap, and a plate closing the front. A tapered
        // crystal's shell tapers with it, so the gap is the same all the way
        // down - the apothems below are extrapolated along the crystal's own
        // slope to the shell's ends, which for a prism (slope 0) leaves the
        // constant-apothem shell a prism wants.
        //
        // No inner casing here, unlike the cylinder: the crystals these shapes
        // exist for (4pi array elements) are solid, and a bore through a
        // polygonal crystal has no lining in any array GARUDA is used for.
        // Same split as the cylinder above: the shell is the curved cover and
        // the plate the front disc, each with its own thickness and material.
        G4Material* curved_mat = CoverMaterial(d.alCurvedMaterial);
        G4Material* front_mat  = CoverMaterial(d.alFrontMaterial);

        const G4int    sides     = PolygonSides(d.shape);
        const G4bool   tapered   = (d.shape == "hexagon_taper" || d.shape == "pentagon_taper");
        const G4double front_ap  = tapered ? d.innerRadius : d.outerRadius; // apothem at the source-facing face
        const G4double back_ap   = d.outerRadius;                           // and at the back face
        const G4double slope     = (d.length > 0.) ? (back_ap - front_ap)/d.length : 0.;

        // Shell: crystal + gap on the sides, extended by the gap at both ends
        // so it wraps the crystal's corners the way the cylinder's tube does.
        const G4double shell_half_length = d.length*0.5 + d.alGap;
        const G4double shell_front_ap    = front_ap - slope*d.alGap;
        const G4double shell_back_ap     = back_ap  + slope*d.alGap;
        G4double shell_z_planes[2] = {-shell_half_length, shell_half_length};
        G4double shell_r_inner[2]  = {shell_front_ap + d.alGap, shell_back_ap + d.alGap};
        G4double shell_r_outer[2]  = {shell_r_inner[0] + d.alCurvedThickness, shell_r_inner[1] + d.alCurvedThickness};
        G4Polyhedra *outer_solidAl = new G4Polyhedra(DetectorVolumeName("outer_solidAl", i), 0., 2.0*M_PI, sides, 2,
                                                     shell_z_planes, shell_r_inner, shell_r_outer);
        G4LogicalVolume *outer_logicAl = new G4LogicalVolume(outer_solidAl, curved_mat, DetectorVolumeName("outer_logicAl", i));
        new G4PVPlacement(DetectorTransform(i), outer_logicAl, DetectorVolumeName("outer_physAl", i), logicWorld, false, (G4int)i, true);

        // Front plate: solid, sitting immediately in front of the shell's rim
        // - the same place the cylinder's front disc sits, so the two casings
        // put the same amount of aluminium in front of the crystal.
        //
        // It tapers on the shell's own slope rather than standing as a prism.
        // A prism plate is the widest thing on the assembly at its narrowest
        // point: it carries the shell rim's apothem a whole thickness further
        // towards the source, where in an array the neighbouring cells have
        // closed in by that much times the slope. Following the slope instead
        // keeps the whole casing - shell and plate - one continuous frustum, so
        // a shell of these meets its neighbours flush along the entire length
        // instead of being held apart by the plates' corners. For a prism
        // (slope 0) the two apothems below are equal and this is the flat plate
        // it always was.
        const G4double front_half_thickness = d.alFrontThickness*0.5;
        const G4double plate_back_ap        = shell_r_outer[0];
        const G4double plate_front_ap       = std::max(plate_back_ap - slope*d.alFrontThickness, 0.001*mm);
        G4double front_z_planes[2] = {-front_half_thickness, front_half_thickness};
        G4double front_r_inner[2]  = {0.0, 0.0};
        G4double front_r_outer[2]  = {plate_front_ap, plate_back_ap};
        G4Polyhedra *front_solidAl = new G4Polyhedra(DetectorVolumeName("front_solidAl", i), 0., 2.0*M_PI, sides, 2,
                                                     front_z_planes, front_r_inner, front_r_outer);
        G4LogicalVolume *front_logicAl = new G4LogicalVolume(front_solidAl, front_mat, DetectorVolumeName("front_logicAl", i));
        new G4PVPlacement(DetectorTransform(i, -1.0*(shell_half_length + front_half_thickness)),
                          front_logicAl, DetectorVolumeName("front_physAl", i), logicWorld, false, (G4int)i, true);
    }
    else if(!d.alCover)
    {
        G4cout << "No aluminium casing on detector " << (i+1) << "..." << G4endl;
    }
    else
    {
        // alCover was requested but this shape is neither "cylinder" nor a
        // polygon (i.e. it's "box" or "sphere") - casing is only implemented
        // for the branches above, so say so rather than silently building an
        // uncased detector that looks the same as one where casing was never
        // asked for.
        G4cout << "\033[33m" << "WARNING: aluminium casing is not supported for shape \""
               << d.shape << "\" - detector " << (i+1) << " was built without one."
               << "\033[0m" << G4endl;
    }

    return crystal_logic;
}

G4VPhysicalVolume *MyDetectorConstruction::Construct()
{
    solidWorld = new G4Box("solidWorld", xWorld, yWorld, zWorld);

    logicWorld = new G4LogicalVolume(solidWorld, worldMat, "logicWorld");

    physWorld = new G4PVPlacement(0, G4ThreeVector(0., 0., 0.), logicWorld, "physWorld", 0, false, 0, true);

    // One assembly per detector, and one scoring volume per detector in the
    // same order - MySteppingAction turns a step's logical volume back into an
    // index into this vector, which is how a hit is attributed to a detector.
    fScoringVolumes.clear();
    detDistance.clear();
    detHalfLengthZ.clear();
    detDiameterCm.clear();

    for (size_t i = 0; i < gDetectors.size(); ++i)
    {
        fScoringVolumes.push_back(ConstructDetector(i));

        // Geometry summary written to the simulationInfo ntuple (run.cc), in cm.
        detDistance.push_back(gDetectors[i].sourceDis/cm);      // source to crystal centre
        detHalfLengthZ.push_back(gDetectors[i].length*0.5/cm);
        detDiameterCm.push_back(gDetectors[i].outerRadius*2.0/cm);
    }

    if(plastic_cover_status_string=="plastic_cover_ON")
    {
        // Plastic encapsulation disc around the source itself, so it sits at
        // source_position rather than a fixed point - it belongs to the
        // source, and moves with it when the source is offset from the
        // origin (see source_position, vGlobalVariables.hh). Its axis stays
        // along the lab x axis (the 90 deg viewing direction): it does not
        // follow a detector when that moves to another angle.
        G4double plastic_cover_inner_radius = 0.0*mm;
        G4double plastic_cover_outer_radius = plastic_cover_dia_double*0.5;
        G4double plastic_cover_half_thickness_double = plastic_cover_thickness_double*0.5;
        //G4RotationMatrix* plastic_cover_rotMatrix = new G4RotationMatrix();
        //plastic_cover_rotMatrix->rotateX(90. * deg); // Rotates 90 degrees around the X axis
        G4cout << plastic_cover_inner_radius <<"\t" <<plastic_cover_outer_radius <<"\t" <<plastic_cover_half_thickness_double << G4endl;
        plastic_cover_solid = new G4Tubs("plastic_cover_solid", plastic_cover_inner_radius, plastic_cover_outer_radius, plastic_cover_half_thickness_double, 0.0, 2.0*M_PI );
        plastic_cover_logic = new G4LogicalVolume(plastic_cover_solid, plastic_mat, "plastic_cover_logic");
        // G4Tubs is built about its local z, so turn that onto the lab x axis.
        G4RotationMatrix* plastic_cover_rotMatrix = new G4RotationMatrix();
        plastic_cover_rotMatrix->rotateY(90.0*deg);
        plastic_cover_phys = new G4PVPlacement(plastic_cover_rotMatrix, source_position, plastic_cover_logic, "plastic_cover_phys", logicWorld, false, 0, true);
    }
    if(wall_disc_status_string=="wall_disc_ON")
    {
        // Reaction-chamber wall: the vessel the source sits inside, as the two
        // steel or aluminium discs the gammas pass through on their way out -
        // one at +wall_distance_double on the x axis, one at -wall_distance_double
        // facing it, both with their faces perpendicular to x.
        //
        // The pair belongs to the CHAMBER, not to any detector: it is fixed in
        // the lab frame like the source, the plastic cover and the target
        // ladder, and does not move when a detector does. A detector at 90 deg
        // with azimuth 0 or 180 looks straight through the centre of one of
        // them; one anywhere else is not shadowed, though gammas emitted its
        // way can still scatter off either wall into it.
        G4Material* wall_disc_mat = (wall_material_string == "Al") ? AlMat : steel;
        G4double wall_disc_inner_radius = 0.0*mm;
        G4double wall_disc_half_thickness = wall_thickness_double*0.5;

        wall_disc_solid = new G4Tubs("wall_disc_solid", wall_disc_inner_radius, wall_radius_double, wall_disc_half_thickness, 0.0, 2.0*M_PI );
        wall_disc_logic = new G4LogicalVolume(wall_disc_solid, wall_disc_mat, "wall_disc_logic");
        // Face perpendicular to x: the disc's local z (its thickness
        // direction) turned onto the lab x axis, and centred out along it.
        G4RotationMatrix* wall_disc_rotMatrix = new G4RotationMatrix();
        wall_disc_rotMatrix->rotateY(90.0*deg);
        wall_disc_phys = new G4PVPlacement(wall_disc_rotMatrix, G4ThreeVector(wall_distance_double, 0., 0.), wall_disc_logic, "wall_disc_phys", logicWorld, false, 0, true);
        // The same wall on the other side of the source, at -x. One logical
        // volume for both, so they are identical in material and dimensions by
        // construction (nothing to keep in step) and the visualisation command
        // for "wall_disc_logic" colours both. The rotation is shared too - a
        // disc is symmetric about its own axis, so the far one needs no
        // mirroring, only the opposite offset.
        wall_disc_far_phys = new G4PVPlacement(wall_disc_rotMatrix, G4ThreeVector(-wall_distance_double, 0., 0.), wall_disc_logic, "wall_disc_far_phys", logicWorld, false, 1, true);
    }
    if(target_ladder_status_string=="target_ladder_ON")
    {
        // Target ladder: a square plate with a hole (where the target sits)
        // drilled through the thickness. The target is the source, so the
        // plate sits at the origin. The hole axis (the plate's thickness
        // direction) lies along the lab z axis - the beam axis - so the beam
        // passes through the hole and the plate itself lies in the xy plane.
        // Both are the solid's own local axes now that the beam is +z, so the
        // plate needs no rotation. A detector at 90 deg sees the plate edge-on:
        // gammas emitted from the hole centre towards it travel within the
        // plate's own plane and must cross the annular rim of ladder material
        // around the hole before escaping the square, partially blocking them
        // - unlike gammas along the beam, which pass through unobstructed. The
        // ladder is fixed in the lab frame, so a detector at another angle
        // sees it from a different aspect.
        G4Material* target_ladder_mat = (target_ladder_material_string == "Cu") ? CuMat
                                       : (target_ladder_material_string == "Al") ? AlMat
                                                                                  : Ta_mat;
        G4double target_ladder_half_side      = target_ladder_side_double*0.5;
        G4double target_ladder_half_thickness = target_ladder_thickness_double*0.5;
        G4double target_ladder_hole_radius    = target_ladder_hole_dia_double*0.5;
        target_ladder_box_solid  = new G4Box("target_ladder_box_solid", target_ladder_half_side, target_ladder_half_side, target_ladder_half_thickness);
        target_ladder_hole_solid = new G4Tubs("target_ladder_hole_solid", 0.0, target_ladder_hole_radius, target_ladder_half_thickness + 0.5*mm, 0.0, 2.0*M_PI);
        target_ladder_solid = new G4SubtractionSolid("target_ladder_solid", target_ladder_box_solid, target_ladder_hole_solid);
        target_ladder_logic = new G4LogicalVolume(target_ladder_solid, target_ladder_mat, "target_ladder_logic");
        // No rotation: the hole axis is the solid's local z, which is already
        // the lab z, i.e. the beam.
        target_ladder_phys = new G4PVPlacement(0, G4ThreeVector(0.*m, 0.*m, 0.*m), target_ladder_logic, "target_ladder_phys", logicWorld, false, 0, true);
    }
    if(table_status_string=="table_ON")
    {
        // Wooden support table: the bench the whole setup stands on, as one
        // solid slab. Its three dimensions are already the lab axes - breadth
        // across the beam (x), height its own vertical thickness (y), length
        // along the beam (z) - which are the G4Box's own local axes, so like
        // the target ladder it needs no rotation.
        //
        // Like the chamber wall it belongs to the LAB, not to any detector:
        // it stays where it is put whatever angle a detector is moved to. It
        // is not a scoring volume and nothing is read out of it - it is here
        // purely as a scatterer, so that gammas which miss the crystals can
        // come back off it into them, which is the low-energy continuum a
        // setup on a real bench sees and one in a bare world does not.
        table_solid = new G4Box("table_solid", table_breadth_double*0.5, table_height_double*0.5, table_length_double*0.5);
        table_logic = new G4LogicalVolume(table_solid, wood_mat, "table_logic");
        table_phys  = new G4PVPlacement(0, table_position, table_logic, "table_phys", logicWorld, false, 0, true);
    }
    // Geometry summary relative to the origin, so the run log records where
    // every piece actually ended up - one block per detector, then the
    // source-side pieces they all share. Every OTHER placement here (a
    // detector's sourceDis, the wall, the ladder, the table) is measured from
    // the origin regardless of source_position, which only moves where GPS
    // actually emits from - so this line, and the plastic cover's below, are
    // the ones that can differ from (0, 0, 0).
    G4cout << "---- Geometry (relative to the origin, all in cm) ----" << G4endl;
    G4cout << "  source position      : " << source_position/cm << G4endl;
    G4cout << "  detectors            : " << gDetectors.size() << G4endl;
    for (size_t i = 0; i < gDetectors.size(); ++i)
    {
        const DetectorSpec& d = gDetectors[i];
        G4cout << "  -- detector " << (i+1) << " : " << d.shape << ", " << d.material << G4endl;
        G4cout << "     angle             : " << d.angle/deg
               << " deg from the beam (+z) axis, azimuth " << d.azimuth/deg
               << " deg about it (0 = the zx plane, towards +x)" << G4endl;
        if (d.roll != 0.)
            G4cout << "     roll              : " << d.roll/deg
                   << " deg about the detector's own axis" << G4endl;
        G4cout << "     axis              : " << DetectorAxis(i) << G4endl;
        G4cout << "     crystal centre    : " << DetectorTransform(i).getTranslation()/cm << G4endl;
        G4cout << "     source to centre  : " << d.sourceDis/cm << G4endl;
        G4cout << "     source to face    : " << (d.sourceDis - CrystalAxialHalfExtent(i))/cm << G4endl;
        if(d.alCover)
            G4cout << "     cover             : curved "
                   << CoverMaterial(d.alCurvedMaterial)->GetName() << " "
                   << d.alCurvedThickness/mm << " mm, front disc "
                   << CoverMaterial(d.alFrontMaterial)->GetName() << " "
                   << d.alFrontThickness/mm << " mm" << G4endl;
        if(d.alCover && d.shape == "cylinder")
            // The front disc is what this line is about - it is the piece on
            // the source-to-crystal line - so it is its thickness that counts.
            G4cout << "     source to cover   : "
                   << (d.sourceDis - d.length*0.5 - d.alGap - d.alFrontThickness)/cm << G4endl;
    }
    if(plastic_cover_status_string=="plastic_cover_ON")
    {
        G4cout << "  plastic cover centre : " << source_position/cm
               << " (diameter " << plastic_cover_dia_double/cm
               << ", thickness " << plastic_cover_thickness_double/cm << ")" << G4endl;
    }
    if(wall_disc_status_string=="wall_disc_ON")
    {
        G4cout << "  wall disc centres    : " << G4ThreeVector(wall_distance_double, 0., 0.)/cm
               << " and " << G4ThreeVector(-wall_distance_double, 0., 0.)/cm
               << " (the two vessel walls, on the +x / 90 deg and -x / azimuth 180 axes, "
               << wall_distance_double/cm << " either side of the source)" << G4endl;
    }
    if(table_status_string=="table_ON")
    {
        G4cout << "  wooden table centre  : " << table_position/cm
               << " (breadth x height x length "
               << table_breadth_double/cm << " x " << table_height_double/cm
               << " x " << table_length_double/cm << ", i.e. x by y by z)" << G4endl;
        G4cout << "  table top surface    : y = "
               << (table_position.y() + table_height_double*0.5)/cm
               << " (the source is at y = 0)" << G4endl;
    }
    G4cout << "  world half-size      : " << xWorld/cm << G4endl;
    G4cout << "---------------------------------------------------" << G4endl;

    if(rad_source_string=="rad_neutron")
    {
        G4double front_neutron_container_thickness_double = 5.0*mm;
        G4double front_neutron_container_inner_radius = 0.0*mm;
        G4double front_neutron_container_outer_radius = 5.0*mm + front_neutron_container_thickness_double;//mm
        G4double front_neutron_container_half_thickness_double = front_neutron_container_thickness_double*0.5;//mm
        G4cout << front_neutron_container_inner_radius <<"\t" <<front_neutron_container_outer_radius <<"\t" <<front_neutron_container_half_thickness_double << G4endl;
       // front_solid_neutron_container = new G4Tubs("front_solid_neutron_container", front_neutron_container_inner_radius, front_neutron_container_outer_radius, front_neutron_container_half_thickness_double, 0.0, 2.0*M_PI );
       // front_logic_neutron_container = new G4LogicalVolume(front_solid_neutron_container, steel, "front_logic_neutron_container");    
       // front_phys_neutron_container = new G4PVPlacement(0, G4ThreeVector(0.*mm, 0.*mm, 0.*mm ), front_logic_neutron_container, "front_phys_neutron_container", logicWorld, false, 0, true);
        
       /* //outer al cover
        G4double outer_neutron_container_cover_inner_radius = det_outer_radius_double + front_al_gap_double; // mm
        G4double outer_neutron_container_cover_outer_radius = outer_neutron_container_cover_inner_radius + front_neutron_container_thickness_double;//mm
        G4cout << outer_neutron_container_cover_inner_radius <<"\t" << outer_neutron_container_cover_outer_radius <<"\t" <<front_neutron_container_half_thickness_double << G4endl;
        outer_solid_neutron_container = new G4Tubs("outer_solid_neutron_container", outer_neutron_container_cover_inner_radius, outer_neutron_container_cover_outer_radius, det_length_double*0.5+front_neutron_container_gap_double, 0.0, 2.0*M_PI );
        outer_logic_neutron_container = new G4LogicalVolume(outer_solid_neutron_container, AlMat, "outer_logic_neutron_container");    
        outer_phys_neutron_container = new G4PVPlacement(0, G4ThreeVector(0.*m, 0.*m, 0.*m ), outer_logic_neutron_container, "outer_phys_neutron_container", logicWorld, false, 0, true);
        */
    }
    return physWorld;
}

void MyDetectorConstruction::ConstructSDandField()
{

}
