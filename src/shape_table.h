#pragma once
// Single source of truth for the selectable detector shapes. Every other
// site that used to hand-duplicate this list (the picker's radio labels in
// class_definitions.h, the id->name switch in read_sim_params_from_gui.h, the
// short-tag ternaries in build_spec_filename.h and run_sim_button_clicked.h,
// the dimension-label text in det_shape_selected.h, and the shape name arrays in
// save/load_settings_button_clicked.h) now reads it from here instead.
// Array order is the radio group's order; radio button id = index + 1.
#include <cstring>

struct ShapeDef
{
    const char* name;               // radio button label, e.g. "Hexagonal prism"
    const char* sim_token;          // .gset det_shape= value & sim command-line token, e.g. "sphere"
    const char* short_tag;          // filename abbreviation, e.g. "sph" ("box" has no abbreviation)
    const char* length_label;       // det_length_label text for this shape
    const char* inner_radius_label; // det_inner_radius_label text (cylinder overrides for diameter mode)
    const char* outer_radius_label; // det_outer_radius_label text
    // "Control Info" panel text for this shape's radio button (see
    // control_info_text.h); prose, word-wrapped at registration time.
    const char* info;
    // Sides of the polygonal cross-section: 5 or 6 for the prisms and tapers,
    // 0 for the shapes that have none (cylinder, box, sphere). Nothing in the
    // GUI reads it since the overlap check went (see validate_config()) - the
    // sim keys off sim_token and builds its own G4Polyhedra - but it is part of
    // what this table says a shape IS, and the next thing that needs to know
    // whether a crystal is round should read it here rather than re-deriving it
    // from the shape id.
    int sides;
    // True for the truncated-pyramid crystals of a 4pi array: the two radius
    // entries are then the FRONT (source-facing) and BACK apothems of a solid
    // taper, not the inner and outer radii of a hollow prism.
    bool tapered;
};

static const ShapeDef shape_table[] = {
    { "Cylinder",                 "cylinder", "cyl", "Length",                  "In radius",          "Out radius",
      "A cylindrical crystal, its axis along the source-detector line. Inner radius 0 gives a solid "
      "cylinder, any larger value an annular one. The only shape with the Diameter toggle, which lets "
      "the two radius entries be read as diameters instead.", 0, false },
    { "Box",                      "box",      "box", "Length",                  "Breadth",            "Height",
      "A rectangular crystal. The two radius entries become its breadth and height instead, both "
      "transverse to the source-detector line, so the inner < outer rule does not apply to it.", 0, false },
    { "Sphere",                   "sphere",   "sph", "Length(unused)",          "In radius",          "Out radius",
      "A spherical crystal, or a spherical shell when the inner radius is non-zero. Detector length is "
      "unused for it - the outer radius sets the size in every direction.", 0, false },
    { "Hexagonal prism",          "hexagon",  "hex", "Length",                  "In radius(flat)",    "Out radius(flat)",
      "A hexagonal prism, its axis along the source-detector line - the shape of a close-packed array "
      "element. Its two radii are flat-to-centre (apothem) distances, not corner-to-centre ones.", 6, false },
    { "Pentagonal prism",         "pentagon", "pen", "Length",                  "In radius(flat)",    "Out radius(flat)",
      "A pentagonal prism, its axis along the source-detector line - the hexagonal prism's partner, "
      "the twelve odd faces a 4pi ball needs among its hexagons. Its two radii are flat-to-centre "
      "(apothem) distances, not corner-to-centre ones.", 5, false },
    { "Tapered hexagon",          "hexagon_taper",  "hxt", "Length",            "Front radius(flat)", "Back radius(flat)",
      "A hexagonal truncated pyramid: a solid crystal that grows from a small source-facing face to a "
      "larger back face, so its sides point at the source and a ring of them closes into a shell. The "
      "two radius entries are the FRONT and BACK flat-to-centre (apothem) distances - not inner and "
      "outer radii - and the crystal is always solid. Twenty of these are the hexagonal elements of a "
      "truncated-icosahedron 4pi array.", 6, true },
    { "Tapered pentagon",         "pentagon_taper", "pnt", "Length",            "Front radius(flat)", "Back radius(flat)",
      "A pentagonal truncated pyramid, the tapered hexagon's partner: same solid front-to-back growth, "
      "five sides instead of six. The two radius entries are the FRONT and BACK flat-to-centre "
      "(apothem) distances. Twelve of these are the pentagonal elements of a truncated-icosahedron "
      "4pi array.", 5, true },
};
static const int no_of_shapes_table = sizeof(shape_table) / sizeof(shape_table[0]);

// shape_table[i].sim_token lookup by token (e.g. .gset det_shape= entries); nullptr if not found.
inline const ShapeDef* find_shape(const char* sim_token)
{
    for (int i = 0; i < no_of_shapes_table; ++i)
        if (std::strcmp(shape_table[i].sim_token, sim_token) == 0) return &shape_table[i];
    return nullptr;
}

// The two shape questions asked all over the GUI, by 1-based radio id, so no
// site has to remember which index the tapers landed on.
inline bool shape_is_tapered(int shape_int)
{
    return shape_int >= 1 && shape_int <= no_of_shapes_table && shape_table[shape_int - 1].tapered;
}
inline int shape_sides(int shape_int)
{
    return (shape_int >= 1 && shape_int <= no_of_shapes_table) ? shape_table[shape_int - 1].sides : 0;
}
