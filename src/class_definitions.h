#pragma once
#include <thread>
#include <iostream>

#include "class_declarations.h" // MyMainFrame, plus the GUI/std includes it pulls in
#include "TGLayout.h"           // TGLayoutHints, TGMatrixLayout
#include "TGButtonGroup.h"      // TGButtonGroup
#include "TSystem.h"            // gSystem

TGTextButton* MyMainFrame::CreateButton(TGCompositeFrame* parent,
                                        const char* label,
                                        const char* handler,
                                        bool lockout,
                                        std::function<bool()> can_disable,
                                        std::function<bool()> can_enable,
                                        const char* info)
{
    TGTextButton* button = new TGTextButton(parent, label);
    button->Connect("Clicked()", "MyMainFrame", this, handler);
    connect_button_info(button, info);
    set_style(button);
    if (lockout) lockout_buttons.push_back({button, can_disable, can_enable});
    return button;
}

// Label on the left, a fixed-width number entry on the right - the same shape as
// the dimension rows below, which pair an entry with its unit selector. Stacking
// the label above a full-width entry (the old layout) wasted vertical space and
// made every entry look like a text field.
TGHorizontalFrame* MyMainFrame::CreateEntryRow(TGCompositeFrame* parent,
                                               const char* label_text,
                                               TGLabel*& row_label,
                                               TGNumberEntry*& row_entry,
                                               Double_t init_value,
                                               Int_t digit_width,
                                               TGNumberFormat::EStyle entry_style,
                                               Int_t entry_width,
                                               const char* info)
{
    TGHorizontalFrame* row = new TGHorizontalFrame(parent);
    row_label = new TGLabel(row, label_text);
    set_style(row_label);
    row_entry = new TGNumberEntry(row, init_value, digit_width, -1, entry_style);
    row_entry->Resize(entry_width, entry_row_height);
    set_style(row_entry); // 16px entry font; keeps the width just set, grows height
    // Both halves of the row explain the same control, so both are clickable.
    if (info) { MakeInfoClickable(row_label, info); MakeInfoClickable(row_entry, info); }
    row->AddFrame(row_label, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    row->AddFrame(row_entry, new TGLayoutHints(kLHintsCenterY));
    return row;
}

// See the declaration comment: builds `entry` with the wrapper (not `row`) as
// its real parent, so the wrapper can be dropped into an ExpandX row exactly
// where the entry itself used to go - every dims-row column keeps lining up
// with its label above, while the visible box renders at a fixed, compact
// width instead of stretching to fill that column.
TGVerticalFrame* MyMainFrame::CreateNarrowEntry(TGCompositeFrame* row, TGNumberEntry*& entry,
                                                Double_t init_value, Int_t digit_width,
                                                TGNumberFormat::EStyle entry_style, Int_t width,
                                                const char* info, TGLabel** conv_label,
                                                const char* label_text, TGLabel** col_label)
{
    TGVerticalFrame* wrap = new TGVerticalFrame(row);
    if (label_text)
    {
        TGLabel* caption = new TGLabel(wrap, label_text);
        set_style(caption);
        caption->SetTextJustify(kTextCenterX);
        // Caption and entry explain the same control, so both are clickable.
        if (info) MakeInfoClickable(caption, info);
        wrap->AddFrame(caption, new TGLayoutHints(kLHintsCenterX, 0, 0, 0, 3));
        if (col_label) *col_label = caption;
    }
    entry = new TGNumberEntry(wrap, init_value, digit_width, -1, entry_style);
    entry->Resize(width, entry_row_height);
    set_style(entry);
    // These entries sit under a separate labels row, so the label is
    // registered by the caller with the same text this registers here.
    if (info) MakeInfoClickable(entry, info);
    wrap->AddFrame(entry, new TGLayoutHints(kLHintsCenterX | kLHintsCenterY));
    if (conv_label)
    {
        // Filled in by update_unit_conversions() once the caller has registered
        // it; built empty so nothing flashes before the first refresh.
        *conv_label = new TGLabel(wrap, "");
        style_conversion_label(*conv_label);
        // Same help text as the entry it belongs to, so clicking the line
        // explains the dimension rather than doing nothing.
        if (info) MakeInfoClickable(*conv_label, info);
        // Top padding so the line reads as a separate annotation rather than
        // as part of the entry box it hangs under.
        wrap->AddFrame(*conv_label, new TGLayoutHints(kLHintsCenterX, 0, 0, 5, 0));
    }
    return wrap;
}

// See the declaration comment: a caption that changes text has to be resized
// to the new text and its column re-laid-out to stay centred over its entry.
// The row above the column is relaid too - a longer caption can widen the
// column itself, which moves every column to its right.
void MyMainFrame::retitle_column_label(TGLabel* label, const char* text)
{
    label->SetText(text);
    label->Resize(label->GetDefaultSize());
    auto* wrap = dynamic_cast<TGCompositeFrame*>(const_cast<TGWindow*>(label->GetParent()));
    if (!wrap) return;
    wrap->Layout();
    if (auto* row = dynamic_cast<TGCompositeFrame*>(const_cast<TGWindow*>(wrap->GetParent())))
        row->Layout();
}

// Registers one entry/selector/label triple and keeps the line in step with
// the entry. ValueSet(Long_t) covers the spin arrows and Enter; the entry's
// text field reports plain typing separately as TextChanged(), and both are
// connected so the line never lags what is on screen.
void MyMainFrame::add_unit_conversion(TGNumberEntry* entry, UnitSelector* sel, TGLabel* label)
{
    unit_conversions.push_back({ entry, sel, label });
    entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_unit_conversions()");
    entry->GetNumberEntry()->Connect("TextChanged(char*)", "MyMainFrame", this,
                                     "update_unit_conversions()");
}

// Repaints every conversion line: inches while its selector is on mm or cm,
// centimetres while it is on in - the unit you are not currently typing in.
// Called on every unit click, on every edit of a registered entry, after a
// .gset load, and once at the end of the constructor.
void MyMainFrame::update_unit_conversions()
{
    for (const UnitConversionDef& c : unit_conversions)
    {
        const int unit_id = c.sel->GetSelected();
        const double value = c.entry->GetNumber();
        // 3 decimals for inches (a millimetre is ~0.04 in, so fewer would
        // round distinct millimetre settings onto the same line), 2 for the
        // coarser centimetres.
        const TString text = (unit_id == 3)
            ? TString::Format("= %s cm", format_dim(value * CM_PER_INCH, 2).c_str())
            : TString::Format("= %s in", format_dim(value * unit_id_to_inch(unit_id), 3).c_str());
        c.label->SetText(text);
        c.label->Resize(c.label->GetDefaultSize());
        // The line changes width as the digits do, so its wrapper has to be
        // re-laid-out to keep it centred under the entry - the same
        // SetText/Resize/Layout sequence show_control_info() uses. Only the
        // wrapper, not the whole window: this runs on every keystroke in a
        // dimension field, and at 12px the line stays narrower than the entry
        // above it, so nothing outside the wrapper moves.
        if (auto* wrap = dynamic_cast<TGCompositeFrame*>(const_cast<TGWindow*>(c.label->GetParent())))
            wrap->Layout();
    }
}

// Shared slot for every label next to a decoupled check/radio icon (see
// label_click_targets): a real click toggles the underlying button exactly
// as if the icon itself had been clicked, then re-emits Clicked() so the
// button's own Connect()ed handler (group slot or standalone *_clicked())
// runs normally. Radio buttons only ever go one way (kButtonDown) - clicking
// an already-on radio's label does nothing, matching normal radio semantics
// and letting the group's slot enforce exclusivity via set_radio_group().
void MyMainFrame::label_click_slot(Event_t *event)
{
    if (event->fType != kButtonPress) return;
    // A check/radio label is also an info target (see control_info_targets),
    // so clicking it both explains the control and toggles it. The info comes
    // first, so that a *disabled* control - which the toggle below bails out
    // of - still says what it is and, usually, what would re-enable it.
    control_info_label_clicked(event);
    auto it = label_click_targets.find(event->fWindow);
    if (it == label_click_targets.end()) return;
    TGButton *btn = it->second;
    if (btn->GetState() == kButtonDisabled) return;
    if (auto *rb = dynamic_cast<TGRadioButton*>(btn))
        rb->SetState(kButtonDown, kFALSE);
    else
        btn->SetState(btn->IsOn() ? kButtonUp : kButtonDown, kFALSE);
    btn->Clicked();
}

// Paints help_text into the Control Info panel, replacing whatever the last
// clicked control put there. The label is resized to its new text and the
// panel re-laid out, exactly as update_info_frame() does for the Information
// panel - the Analysis column is this panel's alone, so it has the height for
// even the longest help text.
//
// The stored texts (control_info_targets/control_info_by_id) are the raw
// prose, wrapped here rather than at registration: registration runs while the
// window is still being built, before the panel has a width to wrap to.
void MyMainFrame::show_control_info(const TString& help_text)
{
    if (!control_info_label) return;
    control_info_label->SetText(wrap_info_text(help_text));
    control_info_label->Resize(control_info_label->GetDefaultSize());
    control_info_frame->Layout();
    Layout();
}

// Shared slot for every widget registered via MakeInfoClickable(): shows that
// widget's help text in control_info_label. For a plain label that is all a
// click does; for a check/radio label label_click_slot() calls this first and
// then toggles the button as well.
void MyMainFrame::control_info_label_clicked(Event_t *event)
{
    if (event->fType != kButtonPress) return;
    auto it = control_info_targets.find(event->fWindow);
    if (it == control_info_targets.end()) return;
    show_control_info(it->second);
}

// Shared slot for the widgets whose help text is keyed by index rather than by
// window - the text buttons and the check/radio icons, connected to this with
// their index baked in as a default argument (see control_info_by_id).
void MyMainFrame::show_control_info_id(Int_t id)
{
    if (id < 0 || id >= (Int_t)control_info_by_id.size()) return;
    show_control_info(control_info_by_id[id]);
}

Int_t MyMainFrame::register_control_info(const TString& help_text)
{
    control_info_by_id.push_back(help_text);
    return (Int_t)control_info_by_id.size() - 1;
}

// Pressed(), not Clicked(): Clicked() fires on release, by which point a
// button whose handler blocks (Build, Run Simulation) has already started
// working, so the panel would only explain the button once it was done.
// Pressed() paints the panel first and the button's own handler still runs
// normally afterwards - this connection adds to it, it does not replace it.
void MyMainFrame::connect_button_info(TGButton* btn, const char* info)
{
    if (!info) return;
    btn->Connect("Pressed()", "MyMainFrame", this,
                 Form("show_control_info_id(=%d)", register_control_info(info)));
}

// Makes an already-built plain TGLabel clickable: clicking it shows help_text
// in the Control Info panel. Used both for labels that have no button of their
// own (the dimension/heading labels) and, from CreateRadioGroup/
// CreateCheckGroup/CreateLabeledCheckButton, for labels that additionally
// forward their click to a button.
void MyMainFrame::MakeInfoClickable(TGLabel* lbl, const TString& help_text)
{
    lbl->AddInput(kButtonPressMask);
    control_info_targets[lbl->GetId()] = help_text;
    lbl->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "control_info_label_clicked(Event_t*)");
}

// Same, for a number entry: the click has to be registered on the entry's own
// text field (the child window that actually receives it), not on the
// TGNumberEntry composite frame around it. The field already listens for
// button presses to place its cursor, so nothing needs AddInput() here and
// editing behaves exactly as before.
void MyMainFrame::MakeInfoClickable(TGNumberEntry* entry, const TString& help_text)
{
    TGTextEntry* field = entry->GetNumberEntry();
    if (!field) return;
    control_info_targets[field->GetId()] = help_text;
    field->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "control_info_label_clicked(Event_t*)");
}

// Usable text width of the Control Info panel: its laid-out width less the
// group frame's border on both sides and the label's own AddFrame() margins.
// Returns the fallback until the panel has a width to report, which is the
// case for everything measured before the constructor's final Layout().
Int_t MyMainFrame::measure_info_wrap_px() const
{
    if (!control_info_frame) return info_wrap_fallback_px;
    const Int_t px = (Int_t)control_info_frame->GetWidth()
                     - 2 * (group_border_width + frame_margin);
    // Anything narrower than the fallback means the panel has not been laid
    // out yet (a fresh frame reports a placeholder size), not that the user
    // has a very narrow window - the window has a 1400px floor.
    return (px > info_wrap_fallback_px) ? px : info_wrap_fallback_px;
}

// Word-wraps prose to `width_px` so the INFO_* strings (control_info_text.h)
// can be written as ordinary sentences instead of hand-broken lines. Newlines
// already in the text are hard breaks and are kept; a single word wider than
// `width_px` is left overlong rather than split.
//
// The label font is proportional, so lines are accumulated in pixels measured
// per word rather than in characters - a character count has to assume the
// widest plausible glyph and leaves a ragged margin of unused panel on the
// right for ordinary lower-case prose.
TString MyMainFrame::wrap_info_text(const TString& text, Int_t width_px) const
{
    if (width_px <= 0) width_px = (info_wrap_px > 0) ? info_wrap_px : info_wrap_fallback_px;

    const FontStruct_t font = label_font();
    const Int_t space_w = gVirtualX->TextWidth(font, " ", 1);

    TString out;
    Int_t   line_w = 0;
    TString word;

    // One pass over the text, flushing `word` at every space/newline. The
    // trailing '\0' iteration flushes the last word.
    for (Int_t i = 0; i <= text.Length(); ++i)
    {
        char c = (i < text.Length()) ? text[i] : '\0';
        if (c != ' ' && c != '\n' && c != '\0') { word += c; continue; }

        if (word.Length() > 0)
        {
            const Int_t word_w = gVirtualX->TextWidth(font, word.Data(), word.Length());
            if (line_w > 0 && line_w + space_w + word_w > width_px)
            {
                out += "\n";
                line_w = 0;
            }
            else if (line_w > 0)
            {
                out += " ";
                line_w += space_w;
            }
            out += word;
            line_w += word_w;
            word = "";
        }

        if (c == '\n') { out += "\n"; line_w = 0; }
    }
    return out;
}

// Control Info text for one isotope picker checkbox, built from
// isotope_table.h so a new isotope needs no new string anywhere: half-life
// first, then every gamma line with its emission probability per decay.
TString MyMainFrame::isotope_info_text(const IsotopeDef& iso) const
{
    TString text = TString::Format("%s:\nHalf-life %s. Gamma lines used for the "
                                   "photopeak efficiencies, per decay:\n",
                                   iso.name, iso.half_life);
    for (const IsotopePeak& peak : iso.peaks)
        text += TString::Format("%.1f keV, BR %.4g\n", peak.e_kev, peak.br);
    text += "\nTicked on its own it is the source; tick two or more isotopes to "
            "run one simulation per ticked isotope. Only meaningful while the "
            "Radioactive nuclei source is selected.";
    return text;
}

// Control Info text for one material picker checkbox, built from
// material_table.h for the same reason as isotope_info_text() above.
TString MyMainFrame::material_info_text(const MaterialDef& mat) const
{
    return TString::Format(
        // \xB3 is latin-1 superscript three, which the labels' iso8859-1 font
        // draws directly - written as an escape because this file is UTF-8, in
        // which a literal cubic sign is two bytes that font would show as
        // garbage. Same for \xB0 (degree) on the detector angle caption.
        "%s:\nDensity %.2f g/cm\xB3, light yield %s, resolution %s. The Gaussian "
        "broadening of the green curve in Plot spectrum is derived from this "
        "resolution.\nTicked on its own it is the crystal material; tick two or "
        "more materials to run one simulation per ticked material, crossed with "
        "the ticked isotopes.",
        mat.name, mat.density, mat.light_yield, mat.fwhm_662);
}

// Builds a standalone check button (Al casing, plastic/wall cover,
// visualisation options, batch mode) whose on/off icon is a separate, small
// widget from its label instead of the button's own built-in text - the
// icon's fixed size clips an 18px label drawn as the button's own text. Returns
// the row to add to the caller's layout; out_button is the checkbox itself,
// unchanged from the caller's point of view (SetState()/Connect("Clicked()")
// on it work exactly as before).
TGHorizontalFrame* MyMainFrame::CreateLabeledCheckButton(TGCompositeFrame* parent,
                                                         const char* label_text,
                                                         TGCheckButton*& out_button,
                                                         const char* info,
                                                         bool latex_label)
{
    TGHorizontalFrame *row = new TGHorizontalFrame(parent);
    out_button = new TGCheckButton(row, "");
    out_button->Resize(out_button->GetDefaultWidth(), entry_row_height);
    // Clicking the icon shows the same help text as clicking the label does.
    connect_button_info(out_button, info);
    row->AddFrame(out_button, new TGLayoutHints(kLHintsCenterY, 0, 2, 0, 0));

    // Same LaTeX path the isotope and material pickers use, for the one
    // standalone tick whose caption carries a symbol the label font has no
    // glyph for (2#pi) - see CreateLatexLabel.
    if (latex_label)
    {
        row->AddFrame(CreateLatexLabel(row, label_text, out_button, info),
                      new TGLayoutHints(kLHintsCenterY, 0, 5, 0, 0));
        return row;
    }

    TGLabel *lbl = new TGLabel(row, label_text);
    set_style(lbl);
    lbl->AddInput(kButtonPressMask);
    label_click_targets[lbl->GetId()] = out_button;
    if (info) control_info_targets[lbl->GetId()] = info;
    lbl->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "label_click_slot(Event_t*)");
    // Not ExpandX: sized to its own text so it sits directly after the icon
    // instead of centering across the row's full remaining width.
    row->AddFrame(lbl, new TGLayoutHints(kLHintsCenterY, 0, 5, 0, 0));

    return row;
}

// Titled grid of exclusive radio buttons - the GUI's replacement for
// TGComboBox selectors (the combo popup keeps reverting to ~100px on this
// ROOT build and hides longer lists behind a scrollbar). Deliberately NOT a
// TGButtonGroup: its TGMatrixLayout sizes cells from TGRadioButton's default
// size, which is measured with the wrong font and clips the labels no matter
// how the buttons are resized afterwards. Here the buttons sit in plain
// horizontal rows with kLHintsExpandX, so the layout hints - not the buttons'
// own measurements - dictate the widths. Exclusivity is manual: every button's
// Clicked() is connected to click_slot with its 1-based id (array order,
// matching the old combo entry ids) baked in as a default argument, and each
// group's slot re-asserts the group state via set_radio_group().
TGGroupFrame* MyMainFrame::CreateRadioGroup(TGCompositeFrame* parent, const char* title,
                                            UInt_t cols,
                                            const char* const* labels, Int_t n,
                                            TGRadioButton** btns,
                                            Int_t default_id, const char* click_slot,
                                            const char* const* infos)
{
    TGGroupFrame* gf = new GroupFrame(parent, title);
    FillRadioButtons(gf, cols, labels, n, btns, default_id, click_slot, infos);
    return gf;
}

// See the declaration: the same buttons with no titled box around them.
TGVerticalFrame* MyMainFrame::CreateRadioRows(TGCompositeFrame* parent,
                                              UInt_t cols,
                                              const char* const* labels, Int_t n,
                                              TGRadioButton** btns,
                                              Int_t default_id, const char* click_slot,
                                              const char* const* infos)
{
    TGVerticalFrame* vf = new TGVerticalFrame(parent);
    FillRadioButtons(vf, cols, labels, n, btns, default_id, click_slot, infos);
    return vf;
}

void MyMainFrame::FillRadioButtons(TGCompositeFrame* container,
                                   UInt_t cols,
                                   const char* const* labels, Int_t n,
                                   TGRadioButton** btns,
                                   Int_t default_id, const char* click_slot,
                                   const char* const* infos)
{
    TGHorizontalFrame* row = nullptr;
    for (Int_t i = 0; i < n; ++i)
    {
        if (i % (Int_t)cols == 0)
        {
            row = new TGHorizontalFrame(container);
            container->AddFrame(row, new TGLayoutHints(kLHintsExpandX));
        }
        // Icon-only button (empty label) plus a separate, normal 18px label -
        // see the comment on label_click_targets for why these two widgets
        // are decoupled instead of using the button's own built-in text.
        btns[i] = new TGRadioButton(row, "");
        btns[i]->Resize(btns[i]->GetDefaultWidth(), entry_row_height);
        row->AddFrame(btns[i], new TGLayoutHints(kLHintsCenterY, 2, 2, 2, 2));
        btns[i]->Connect("Clicked()", "MyMainFrame", this, Form("%s(=%d)", click_slot, i + 1));
        // Clicking the icon shows the same help text as clicking the label.
        if (infos) connect_button_info(btns[i], infos[i]);

        TGLabel *lbl = new TGLabel(row, labels[i]);
        set_style(lbl);
        lbl->AddInput(kButtonPressMask);
        label_click_targets[lbl->GetId()] = btns[i];
        if (infos && infos[i]) control_info_targets[lbl->GetId()] = infos[i];
        lbl->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "label_click_slot(Event_t*)");
        // Not ExpandX - see the comment in CreateLabeledCheckButton.
        row->AddFrame(lbl, new TGLayoutHints(kLHintsCenterY, 2, 5, 2, 2));
    }
    btns[default_id - 1]->SetState(kButtonDown);
}

// Same titled grid as CreateRadioGroup, but with independent check buttons -
// no exclusivity, so any combination can be ticked. Used by the isotope
// picker, where two or more ticked boxes mean "run once per ticked isotope".
TGGroupFrame* MyMainFrame::CreateCheckGroup(TGCompositeFrame* parent, const char* title,
                                            UInt_t cols,
                                            const char* const* labels, Int_t n,
                                            TGCheckButton** btns,
                                            Int_t default_id, const char* click_slot,
                                            const char* const* infos,
                                            bool latex_labels)
{
    TGGroupFrame* gf = new GroupFrame(parent, title);
    TGHorizontalFrame* row = nullptr;
    for (Int_t i = 0; i < n; ++i)
    {
        if (i % (Int_t)cols == 0)
        {
            row = new TGHorizontalFrame(gf);
            gf->AddFrame(row, new TGLayoutHints(kLHintsExpandX));
        }
        // See the matching comment in CreateRadioGroup.
        btns[i] = new TGCheckButton(row, "");
        btns[i]->Resize(btns[i]->GetDefaultSize().fWidth, entry_row_height);
        // Tighter horizontal padding than the radio grid: this grid carries the
        // widest rows in the app (5 isotopes / 4 materials across), and the
        // spare pixels are what keep the last label in a row from clipping.
        row->AddFrame(btns[i], new TGLayoutHints(kLHintsCenterY, 1, 1, 2, 2));
        btns[i]->Connect("Clicked()", "MyMainFrame", this, Form("%s(=%d)", click_slot, i + 1));
        // Clicking the icon shows the same help text as clicking the label.
        if (infos) connect_button_info(btns[i], infos[i]);

        // The isotope and material pickers draw their labels with TLatex, so a
        // nuclide reads as ^{137}Cs and a formula as LaBr_{3}:Ce; every other
        // check group keeps the plain TGLabel.
        if (latex_labels)
        {
            TRootEmbeddedCanvas* cell =
                CreateLatexLabel(row, labels[i], btns[i], infos ? infos[i] : nullptr);
            // Same hints the TGLabel below gets, so the two paths lay out alike.
            row->AddFrame(cell, new TGLayoutHints(kLHintsCenterY, 1, 3, 2, 2));
            continue;
        }

        TGLabel *lbl = new TGLabel(row, labels[i]);
        set_style(lbl);
        lbl->AddInput(kButtonPressMask);
        label_click_targets[lbl->GetId()] = btns[i];
        if (infos && infos[i]) control_info_targets[lbl->GetId()] = infos[i];
        lbl->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "label_click_slot(Event_t*)");
        // Not ExpandX - see the comment in CreateLabeledCheckButton.
        row->AddFrame(lbl, new TGLayoutHints(kLHintsCenterY, 1, 3, 2, 2));
    }
    btns[default_id - 1]->SetState(kButtonDown);
    return gf;
}

// The GUI's frame background, as a ROOT colour index a pad can be filled with.
// Taken from the resource pool rather than hard-coded, so a label canvas keeps
// matching its surroundings if the GUI's colours ever change. Resolved once:
// TColor::GetColor() allocates a colour the first time it sees one.
Color_t MyMainFrame::gui_background_color()
{
    static const Color_t c = TColor::GetColor(
        TColor::PixelAsHexString(gClient->GetResourcePool()->GetFrameBgndColor()));
    return c;
}

// The blue the rest of the app's labels are painted in.
//
// Not ROOT's kBlue, despite set_style() naming it: TGLabel::SetTextColor()
// takes a Pixel_t, so `SetTextColor(kBlue)` passes kBlue's numeric value (600)
// as a pixel rather than as a colour index, and every label in the app is
// really drawn in whatever colour pixel 600 is - a dark navy, not the pure
// #0000ff a pad means by kBlue. A TLatex asked for kBlue therefore came out
// visibly brighter than the labels next to it.
//
// TColor::GetColor(Pixel_t) is the exact inverse of that: it turns the pixel
// the labels are painted with back into a colour index a pad can draw in, so
// the two match by construction and keep matching if set_style() ever changes
// its colour.
Color_t MyMainFrame::latex_label_text_color()
{
    static const Color_t c = TColor::GetColor((Pixel_t)kBlue);
    return c;
}

// A TLatex only reports its extent once it has been painted, so the width is
// measured on a throwaway canvas built in batch mode - batch so no window
// flashes up while the picker is being built, and thrown away so nothing is
// left holding a canvas named after a label.
UInt_t MyMainFrame::measure_latex_width(const char* latex_text) const
{
    const Bool_t was_batch = gROOT->IsBatch();
    gROOT->SetBatch(kTRUE);
    TCanvas measure("latex_label_measure", "", 200, 60);
    TLatex probe(latex_label_x, latex_label_y, latex_text);
    probe.SetTextFont(latex_label_font);
    probe.SetTextSize(latex_label_text_size);
    probe.SetNDC();
    probe.Draw();
    measure.Update();
    UInt_t w = 0, h = 0;
    probe.GetBoundingBox(w, h);
    gROOT->SetBatch(was_batch);
    return w;
}

// A label cell that draws LaTeX. The canvas is filled with the GUI's own
// background and carries nothing but the text, so it reads as a label rather
// than as a plot: no frame, no margins, no axes.
//
// Why an embedded canvas and not a picture: a TGLabel can only draw a font the
// X server has, and a mass number needs a raised, smaller glyph. Rendering the
// same TLatex to a file and loading it as a TGPicture does not work either - a
// TCanvas with a window reserves ~28px for its menu and status bars, so a
// label-height canvas prints an empty strip. An embedded canvas has neither
// bar and gives its full height to the drawing.
TRootEmbeddedCanvas* MyMainFrame::CreateLatexLabel(TGCompositeFrame* parent,
                                                   const char* latex_text,
                                                   TGButton* btn,
                                                   const char* info)
{
    // Sized to its own text: ^{14}O is some 17px narrower than ^{137}Cs, and a
    // width wide enough for both would space this grid out noticeably.
    const UInt_t w = measure_latex_width(latex_text) + latex_label_pad_width;

    // The name is what TRootEmbeddedCanvas names its TCanvas after, and it
    // must be given (with none it builds no canvas at all) and unique (two
    // canvases of one name confuse gROOT's list). Nothing looks these up by
    // name - the click plumbing keys on the TCanvas pointer - so a counter is
    // enough. 0 as the options: no sunken border, which would draw a box
    // around the text that no other label in the app has.
    static Int_t cell_no = 0;
    TRootEmbeddedCanvas* cell = new TRootEmbeddedCanvas(Form("latex_label_%d", cell_no++),
                                                        parent, w, latex_label_height, 0);
    TCanvas* c = cell->GetCanvas();
    if (!c) return cell;
    const Color_t bg = gui_background_color();
    c->SetFillColor(bg);
    c->SetFrameFillColor(bg);
    c->SetBorderMode(0);
    c->SetMargin(0, 0, 0, 0);

    TLatex* text = new TLatex(latex_label_x, latex_label_y, latex_text);
    text->SetTextFont(latex_label_font);
    text->SetTextSize(latex_label_text_size);
    text->SetTextColor(latex_label_text_color()); // the colour every other label is drawn in
    text->SetNDC();
    text->Draw();
    c->Modified();
    c->Update();

    // Clicking the cell does what clicking a TGLabel here would - see
    // latex_label_click_slot() and latex_label_targets.
    if (btn) latex_label_targets[c] = btn;
    if (info) latex_label_infos[c] = info;
    c->Connect("ProcessedEvent(Int_t,Int_t,Int_t,TObject*)", "MyMainFrame", this,
               "latex_label_click_slot(Int_t,Int_t,Int_t,TObject*)");
    return cell;
}

// label_click_slot()'s counterpart for those cells, and deliberately the same
// sequence: help text first (so a disabled control still explains itself),
// then the toggle, then Clicked() so the picker's own slot runs. The click
// arrives as a canvas event rather than as an Event_t, so the sender is the
// TCanvas - gTQSender, the object that emitted the signal being handled.
void MyMainFrame::latex_label_click_slot(Int_t event, Int_t, Int_t, TObject*)
{
    if (event != kButton1Down) return;
    TCanvas* c = dynamic_cast<TCanvas*>((TObject*)gTQSender);
    if (!c) return;

    auto info = latex_label_infos.find(c);
    if (info != latex_label_infos.end()) show_control_info(info->second);

    auto it = latex_label_targets.find(c);
    if (it == latex_label_targets.end()) return;
    TGButton* btn = it->second;
    if (btn->GetState() == kButtonDisabled) return;
    btn->SetState(btn->IsOn() ? kButtonUp : kButtonDown, kFALSE);
    btn->Clicked();
}

// Enables/disables every button of a radio group - the manual-group
// equivalent of TGButtonGroup::SetState(). TGButton::SetEnabled()/SetState()
// wipe the checked flag, so the group's selection (tracked in a member int,
// since a disabled button forgets it was on) is re-asserted on enable.
void MyMainFrame::set_radio_group_enabled(TGRadioButton* const* btns, Int_t n,
                                          Bool_t on, Int_t selected_id)
{
    for (Int_t i = 0; i < n; ++i)
        btns[i]->SetState(!on ? kButtonDisabled
                              : (i + 1 == selected_id) ? kButtonDown
                                                       : kButtonUp,
                          kFALSE);
}

// Check-group equivalent of set_radio_group_enabled(): on disable every box
// is greyed out (which wipes its checked flag), on enable the ticks are
// restored from the durable bool array kept alongside the buttons.
void MyMainFrame::set_check_group_enabled(TGCheckButton* const* btns, Int_t n,
                                          Bool_t on, const bool* checked)
{
    for (Int_t i = 0; i < n; ++i)
        btns[i]->SetState(!on ? kButtonDisabled
                              : checked[i] ? kButtonDown
                                           : kButtonUp,
                          kFALSE);
}

// 1-based id of the checked button in a radio array (1 if none, matching each
// group's default) - the radio-group equivalent of TGComboBox::GetSelected().
Int_t MyMainFrame::radio_group_selected(TGRadioButton* const* btns, Int_t n) const
{
    for (Int_t i = 0; i < n; ++i)
        if (btns[i]->IsOn()) return i + 1;
    return 1;
}

// Checks button `id` and unchecks the rest without emitting signals - the
// radio-group equivalent of TGComboBox::Select(id, kFALSE).
void MyMainFrame::set_radio_group(TGRadioButton* const* btns, Int_t n, Int_t id)
{
    for (Int_t i = 0; i < n; ++i)
        btns[i]->SetState((i + 1 == id) ? kButtonDown : kButtonUp, kFALSE);
}

MyMainFrame::MyMainFrame(const TGWindow *p, UInt_t w, UInt_t h) : TGMainFrame(p, w, h)
{
    // kLHintsCenterX: Aligns the widget horizontally to the center of its parent frame.
    // The four numbers after it are margins around the widget, in the order
    // left, right, top, bottom (in pixels). Container AddFrame() calls pass
    // frame_margin (class_declarations.h) for these rather than a literal, so
    // the layout's spacing has one dial.

    
    //'this' Refers to the parent frame or window that the composite frame belongs to. 
    //It likely represents the current instance of the main frame or another GUI container.
    //70, 10: These are the width and height of the composite frame, in pixels.
    //kHorizontalFrame: A flag indicating how the frame organizes its child components. In this case, it arranges them horizontally.

    
    fTab = new TGTab(this);
    // Recursively delete every widget nested under fTab (number entries,
    // unit selectors, labels, the grid_frame_2..4/det_frame groups and their
    // children) when this frame is destroyed, instead of leaking them.
    fTab->SetCleanup(kDeepCleanup);

    // Setup page: Simulation Parameters and Detector side by side, as the
    // two columns used to be - both get edited together while setting up a
    // run, so splitting them across pages would just add clicking. A tab
    // page defaults to a vertical layout, so setup_row stands in for the old
    // global_frame to keep the two columns side by side instead of stacked.
    TGCompositeFrame *setup_tab = fTab->AddTab("Setup");
    TGHorizontalFrame *setup_row = new TGHorizontalFrame(setup_tab);

    grid_frame_2 = new GroupFrame(setup_row, "Simulation Parameters");

    det_frame = new GroupFrame(setup_row, "Detector");

    // Source picker as a radio group (see CreateRadioGroup); one per row -
    // "Radioactive nuclei" at the 18px entry font truncates ("Radioactive n")
    // when it has to share a row/column with another button.
    const char* rad_source_names[4] = {"Radioactive nuclei", "Gamma",
                                       "Proton", "Neutron"};
    const char* rad_source_infos[4] = {INFO_RAD_SOURCE_NUCLEI, INFO_RAD_SOURCE_GAMMA,
                                       INFO_RAD_SOURCE_PROTON, INFO_RAD_SOURCE_NEUTRON};
    rad_source_bgroup = CreateRadioGroup(grid_frame_2, "Radiation source", 2,
                                         rad_source_names, 4, rad_source_rbtn,
                                         1, "rad_source_radio_clicked", rad_source_infos);

    // How the chosen source emits - the primary energy and the half-sphere
    // tick - on one row underneath the four source buttons. Both describe
    // the source rather than any geometry piece, so they belong in this frame
    // and neither one fills a line on its own. Appending a row to the group
    // frame works because CreateRadioGroup builds its grid as plain horizontal
    // rows in the frame's own vertical layout (no TGMatrixLayout), so one more
    // row simply lands underneath them.
    TGHorizontalFrame *source_opts_row = new TGHorizontalFrame(rad_source_bgroup);

    // Half-sphere emission: throws every primary into the 2pi hemisphere the
    // detector is in rather than over the full 4pi, so no time is spent
    // tracking the half of an isotropic source that leaves in the opposite
    // direction. Off by default - the full-4pi behaviour every earlier run
    // used. Greyed out for the nuclei source by rad_source_selected(), which
    // is the one case it cannot help with. Sits at the right end of the row at
    // its natural width; the energy row beside it takes the leftover space.
    // "2#pi" is TLatex's spelling of 2pi - the label font has no pi glyph
    // (latin-1 has degree and the cubic sign, but no Greek), so this caption
    // is drawn on a canvas like the picker labels are.
    TGHorizontalFrame *emit_2pi_row = CreateLabeledCheckButton(source_opts_row, "Emit into 2#pi only", emit_2pi_checkbox, INFO_EMIT_2PI, true);
    emit_2pi_checkbox->SetState(kButtonUp); // default: full 4pi
    emit_2pi_status_string = "emit_4pi";
    emit_2pi_checkbox->Connect("Clicked()", "MyMainFrame", this, "emit_2pi_checkbox_clicked()");

    // Primary energy, ignored for the nuclei source (whose energies come from
    // the isotope's decay scheme) - rad_source_selected() greys the entry out
    // there just as it does the tick beside it.
    TGHorizontalFrame *particle_energy_row = CreateEntryRow(source_opts_row, "Energy(keV)",
                                                            particle_energy_label, particle_energy_entry,
                                                            662, 5, TGNumberFormat::kNESReal, 110,
                                                            INFO_PARTICLE_ENERGY);
    particle_energy_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    source_opts_row->AddFrame(particle_energy_row, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    source_opts_row->AddFrame(emit_2pi_row, new TGLayoutHints(kLHintsCenterY, 0, 0, 0, 0));
    // Same hints the radio rows above get, plus a little top padding to set it
    // apart from the last source button.
    rad_source_bgroup->AddFrame(source_opts_row, new TGLayoutHints(kLHintsExpandX, 0, 0, 4, 0));

    // Isotope picker is a multi-select check group: tick one isotope for a
    // single run, tick several for one run per ticked isotope (see
    // run_sim_button_clicked).
    // Each box's Control Info text is generated from isotope_table.h - see
    // isotope_info_text(). isotope_info_strings holds those TStrings alive for
    // as long as the const char* array below points into them; CreateCheckGroup
    // copies the text it is given, so they can go out of scope after the call.
    // The picker spells its labels ^{137}Cs, drawn with TLatex (the `true`
    // below); isotope_latex_strings holds those TStrings for the same reason
    // isotope_info_strings does, since the array points into them. Only the
    // labels change - isotope_table[i].name is still what the sim, the .gset
    // file and every lookup elsewhere use.
    const char* isotope_names[no_of_isotopes];
    std::vector<TString> isotope_latex_strings;
    std::vector<TString> isotope_info_strings;
    isotope_latex_strings.reserve(no_of_isotopes);
    for (int i = 0; i < no_of_isotopes; ++i) isotope_latex_strings.push_back(isotope_to_latex(isotope_table[i].name));
    for (int i = 0; i < no_of_isotopes; ++i) isotope_names[i] = isotope_latex_strings[i].Data();
    isotope_info_strings.reserve(no_of_isotopes);
    for (int i = 0; i < no_of_isotopes; ++i) isotope_info_strings.push_back(isotope_info_text(isotope_table[i]));
    const char* isotope_infos[no_of_isotopes];
    for (int i = 0; i < no_of_isotopes; ++i) isotope_infos[i] = isotope_info_strings[i].Data();
    rad_nuclei_bgroup = CreateCheckGroup(grid_frame_2, "Isotope(s)", 5,
                                         isotope_names, no_of_isotopes, rad_nuclei_cbtn,
                                         1, "rad_nuclei_checkbox_clicked", isotope_infos, true);

    // The plastic cover goes straight into the Radiation source frame as one
    // more row, with no titled frame of its own: it is the disc the source
    // sits in, so it reads as part of the source rather than as a separate
    // piece.
    //
    // The source-to-crystal-centre distance used to sit here too, for the same
    // reason - it was the source's own distance while there was only ever one
    // detector to measure it to. It now belongs to each detector individually
    // and lives in the Detector column's Dimensions frame, next to that
    // detector's angle.

    // Plastic disc dimensions (defaults match the previously hardcoded
    // 15 mm radius / 4 mm thickness). The two entries sit on one row and share
    // a single unit selector; each carries its own caption at the top of its
    // column, so the caption is centred over its entry and not over the column
    // share the entry happens to be given.
    TGHorizontalFrame *plastic_dims_row = new TGHorizontalFrame(rad_source_bgroup);

    // The on/off tick shares that row rather than sitting on a line of its
    // own above it: it is one short widget, and the dimensions it enables are
    // right next to it. Built with plastic_dims_row as its parent so it is a
    // child of the row it is added to. It reads "Plastic cover" rather than
    // "Enabled" now that there is no frame title left to name the piece.
    TGHorizontalFrame *plastic_cover_row = CreateLabeledCheckButton(plastic_dims_row, "Plastic cover", plastic_cover_checkbox, INFO_PLASTIC_COVER);
    plastic_cover_checkbox->SetState(kButtonDown); // default: cover on
    plastic_cover_status_string = "plastic_cover_ON";
    plastic_cover_checkbox->Connect("Clicked()", "MyMainFrame", this, "plastic_cover_checkbox_clicked()");

    TGLabel *plastic_dia_conv = nullptr;
    TGVerticalFrame *plastic_dia_wrap = CreateNarrowEntry(plastic_dims_row, plastic_dia_entry, 30, 5, TGNumberFormat::kNESReal, 80, INFO_PLASTIC_DIA, &plastic_dia_conv, "Dia", &plastic_dia_label);
    plastic_dia_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    TGLabel *plastic_thickness_conv = nullptr;
    TGVerticalFrame *plastic_thickness_wrap = CreateNarrowEntry(plastic_dims_row, plastic_thickness_entry, 4, 5, TGNumberFormat::kNESReal, 80, INFO_PLASTIC_THICKNESS, &plastic_thickness_conv, "Thickness", &plastic_thickness_label);
    plastic_thickness_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    plastic_unit_sel = make_unit_selector(plastic_dims_row, 1); // mm, applies to both
    add_unit_conversion(plastic_dia_entry, plastic_unit_sel, plastic_dia_conv);
    add_unit_conversion(plastic_thickness_entry, plastic_unit_sel, plastic_thickness_conv);

    plastic_dims_row->AddFrame(plastic_cover_row, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    plastic_dims_row->AddFrame(plastic_dia_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    plastic_dims_row->AddFrame(plastic_thickness_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    plastic_dims_row->AddFrame(plastic_unit_sel, new TGLayoutHints(kLHintsCenterY));

    // Same hints as the rows already in that frame (energy/2pi above them).
    rad_source_bgroup->AddFrame(plastic_dims_row, new TGLayoutHints(kLHintsExpandX, 0, 0, 4, 0));

    // The source's own X/Y/Z position entries live on the "Source distance"
    // row in the Detector column instead of here (see det_source_dis_row
    // below) - the two are naturally read together even though one is global
    // and the other per-detector.

    import_energy_dis_file_button = CreateButton(grid_frame_2, "Import energy dist. file", "import_energy_dis_file_button_clicked()",
                                                 true, nullptr, nullptr, INFO_IMPORT_ENERGY_DIST);
    
    // How many detectors the setup has, and which one this column's widgets
    // are editing. One set of widgets serves them all: everything below -
    // shape, material, dimensions, source distance, angle, Al casing - belongs
    // to the selected detector, and the others' settings wait in det_cfg (see
    // store_active_detector()/load_active_detector()). Repeating the whole
    // column per detector was the alternative, and would have widened the
    // window by a column for each one.
    TGHorizontalFrame *no_of_det_row = CreateEntryRow(det_frame, "Number of detectors",
                                                      no_of_det_label, no_of_det_entry,
                                                      1, 2, TGNumberFormat::kNESInteger, 60,
                                                      INFO_NO_OF_DETECTORS);
    no_of_det_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 1, MAX_DETECTORS);
    no_of_det_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "no_of_detectors_changed()");

    // One button per possible detector; those past the current count are
    // greyed out rather than hidden, so the grid does not change size as the
    // count is typed. Eight per row keeps all MAX_DETECTORS of them to four
    // lines, and the labels are bare numbers rather than detector_label()'s
    // "Det N" - at this many buttons the repeated "Det" is what would push the
    // grid past the column width, and the group's own caption already says
    // what the numbers are.
    const char* det_select_names[MAX_DETECTORS];
    std::vector<TString> det_select_name_strings;
    det_select_name_strings.reserve(MAX_DETECTORS);
    for (int i = 0; i < MAX_DETECTORS; ++i) det_select_name_strings.push_back(TString::Format("%d", i + 1));
    for (int i = 0; i < MAX_DETECTORS; ++i) det_select_names[i] = det_select_name_strings[i].Data();
    const char* det_select_infos[MAX_DETECTORS];
    for (int i = 0; i < MAX_DETECTORS; ++i) det_select_infos[i] = INFO_DET_SELECT;
    det_select_bgroup = CreateRadioGroup(det_frame, "Editing detector", 8,
                                         det_select_names, MAX_DETECTORS, det_select_rbtn,
                                         1, "det_select_radio_clicked", det_select_infos);

    // Shape and material are stacked as two full-width radio groups (see
    // CreateRadioGroup for why these are not combo boxes) - material gets its
    // own line so the list can grow as new materials are added.
    // 2 per row - "Hexagonal prism" may run close to the column width at the
    // 18px entry font.
    const char* det_shape_names[no_of_shapes];
    const char* det_shape_infos[no_of_shapes];
    for (int i = 0; i < no_of_shapes; ++i) det_shape_names[i] = shape_table[i].name;
    for (int i = 0; i < no_of_shapes; ++i) det_shape_infos[i] = shape_table[i].info;
    det_shape_bgroup = CreateRadioGroup(det_frame, "Shape", 2,
                                        det_shape_names, no_of_shapes, det_shape_rbtn,
                                        1, "det_shape_radio_clicked", det_shape_infos);

    // Material picker is a multi-select check group like the isotope one:
    // several ticked materials mean one run per material (crossed with the
    // ticked isotopes when the nuclei source is selected). 4 per row.
    // Per-material Control Info text, generated from material_table.h - see
    // the isotope picker above for why the TStrings are kept in a vector.
    // Labels are drawn with TLatex like the isotope picker's (the `true`
    // below), so a formula reads as LaBr_{3}:Ce; material_latex_strings holds
    // them for the same reason the info strings are held.
    const char* det_mat_names[no_of_materials];
    std::vector<TString> material_latex_strings;
    std::vector<TString> material_info_strings;
    material_latex_strings.reserve(no_of_materials);
    for (int i = 0; i < no_of_materials; ++i) material_latex_strings.push_back(material_to_latex(material_table[i].name));
    for (int i = 0; i < no_of_materials; ++i) det_mat_names[i] = material_latex_strings[i].Data();
    material_info_strings.reserve(no_of_materials);
    for (int i = 0; i < no_of_materials; ++i) material_info_strings.push_back(material_info_text(material_table[i]));
    const char* det_mat_infos[no_of_materials];
    for (int i = 0; i < no_of_materials; ++i) det_mat_infos[i] = material_info_strings[i].Data();
    det_mat_bgroup = CreateCheckGroup(det_frame, "Material(s)", 4,
                                      det_mat_names, no_of_materials, det_mat_cbtn,
                                      1, "det_mat_checkbox_clicked", det_mat_infos, true);

    // Each dimension gets its own unit selector (mm/cm/in) next to the
    // number entry; defaults match the units the labels used to hardcode.
    // The two radii sit on one row under their own label row and share a unit
    // selector. The trailing spacer keeps the labels centred over the entries
    // rather than over the unit selector. Both labels are retitled per shape by
    // det_shape_selected().
    // Cylinder-only: lets the inner/outer radius entries below be read as
    // diameters instead. Disabled (and reset) for every other shape by
    // det_shape_selected().
    // The crystal's own size - the diameter tick and the three dimension
    // entries - in one titled frame, so it reads as the crystal's geometry
    // rather than as loose rows between the Material picker and the Al casing.
    TGGroupFrame *det_dims_frame = new GroupFrame(det_frame, "Dimensions");

    TGHorizontalFrame *det_dia_row = CreateLabeledCheckButton(det_dims_frame, "Diameter", det_dia_checkbox, INFO_DET_DIA_CHECKBOX);
    det_dia_checkbox->Connect("Clicked()", "MyMainFrame", this, "det_dia_checkbox_clicked()");

    // Length and the two radii sit on one combined row, entry columns first
    // (length, inner radius, outer radius) then a single trailing unit
    // selector shared by all three - length is still independently
    // sweepable in batch mode, it just shares its unit choice with the
    // radii rather than owning a separate selector. Each column carries its
    // own caption at its top, so a caption stays centred over its entry
    // whatever width the column ends up with.
    TGHorizontalFrame *det_dims_row = new TGHorizontalFrame(det_dims_frame);

    // The three captions' text is rewritten per shape by det_shape_selected(),
    // but their windows (and so their Control Info registrations, which are
    // keyed by window id) survive that - hence one help text per label,
    // covering every shape, rather than one per shape.
    TGLabel *det_length_conv = nullptr;
    TGVerticalFrame *det_length_wrap = CreateNarrowEntry(det_dims_row, det_length_entry, 1, 5, TGNumberFormat::kNESReal, 80, INFO_DET_LENGTH, &det_length_conv, "Detector length", &det_length_label);
    det_length_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    TGLabel *det_inner_radius_conv = nullptr;
    TGVerticalFrame *det_inner_radius_wrap = CreateNarrowEntry(det_dims_row, det_inner_radius_entry, 0, 5, TGNumberFormat::kNESReal, 80, INFO_DET_INNER_RADIUS, &det_inner_radius_conv, "Inner radius", &det_inner_radius_label);
    det_inner_radius_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    TGLabel *det_outer_radius_conv = nullptr;
    TGVerticalFrame *det_outer_radius_wrap = CreateNarrowEntry(det_dims_row, det_outer_radius_entry, 1, 5, TGNumberFormat::kNESReal, 80, INFO_DET_OUTER_RADIUS, &det_outer_radius_conv, "Outer radius", &det_outer_radius_label);
    det_outer_radius_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    det_radius_unit_sel = make_unit_selector(det_dims_row, 3); // inch, shared by length and both radii
    add_unit_conversion(det_length_entry, det_radius_unit_sel, det_length_conv);
    add_unit_conversion(det_inner_radius_entry, det_radius_unit_sel, det_inner_radius_conv);
    add_unit_conversion(det_outer_radius_entry, det_radius_unit_sel, det_outer_radius_conv);
    // Info panel quotes these values live, so refresh it on every change.
    // (The selector's own clicks refresh it via unit_selector_clicked().)
    det_length_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    det_inner_radius_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    det_outer_radius_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    det_dims_row->AddFrame(det_length_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    det_dims_row->AddFrame(det_inner_radius_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    det_dims_row->AddFrame(det_outer_radius_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    det_dims_row->AddFrame(det_radius_unit_sel, new TGLayoutHints(kLHintsCenterY));

    // Where this detector sits, as seen from the source: how far away its
    // crystal centre is, and at what angle from the beam (+z) axis, measured
    // in the zx plane. 90 deg (the default) puts it on +x, square-on to the
    // chamber wall - the geometry this program started with; 0 would put it
    // downstream along the beam itself, 135 at a backward angle. The distance
    // is unaffected by the angle: the detector moves along an arc of that
    // radius around the source, and nothing else moves with it.
    //
    // Both belong to the SELECTED detector, which is why the distance sits
    // here rather than in the Radiation source frame where it used to live -
    // with several detectors there is no single source distance any more.
    // Label left, entry and unit selector right - the row shape CreateEntryRow
    // uses, built by hand because that helper has no place for a trailing unit
    // selector.
    TGHorizontalFrame *det_source_dis_row = new TGHorizontalFrame(det_dims_frame);

    det_source_dis_label = new TGLabel(det_source_dis_row, "Source distance");
    set_style(det_source_dis_label);
    MakeInfoClickable(det_source_dis_label, INFO_DET_SOURCE_DIS);

    TGLabel *det_source_dis_conv = nullptr;
    TGVerticalFrame *det_source_dis_wrap = CreateNarrowEntry(det_source_dis_row, det_source_dis_entry, 1, 5, TGNumberFormat::kNESReal, 80, INFO_DET_SOURCE_DIS, &det_source_dis_conv);
    det_source_dis_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    // Info panel quotes this value live, so refresh it on every change.
    // (The selector's own clicks refresh it via unit_selector_clicked().)
    det_source_dis_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    // Top-aligned: the entry carries its converted value underneath, so the
    // label would otherwise sit half a line low against it.
    det_source_dis_row->AddFrame(det_source_dis_label, new TGLayoutHints(kLHintsExpandX | kLHintsTop, 0, 5, 6, 0));
    det_source_dis_row->AddFrame(det_source_dis_wrap, new TGLayoutHints(kLHintsTop, 0, 5, 0, 0));

    // Where the source itself sits, sharing this row with the distance it is
    // measured from even though - unlike that distance - it is global, not
    // per-detector: one source position applies to every detector, and moving
    // between "Editing detector" selections leaves these two untouched. It
    // has its own unit selector, and defaults to the origin (0,0,0), which is
    // what every run before this control existed used. Moving it only
    // changes where Geant4 actually emits primaries from - the detector,
    // chamber wall, target ladder and wooden table all keep whatever position
    // they are otherwise given, still measured from the origin.
    //
    // No X entry: with the default single on-axis detector (angle 90, azimuth
    // 0, i.e. on +x) an X offset of the source is equivalent to changing that
    // detector's own Source distance just to its left, so it would add a
    // second way to say the same thing. Y and Z are the offsets that actually
    // move the source TRANSVERSE to that line - source_pos_x_double/string
    // stay at a fixed 0 (see read_sim_params_from_gui()).
    TGLabel *source_pos_y_conv = nullptr;
    TGVerticalFrame *source_pos_y_wrap = CreateNarrowEntry(det_source_dis_row, source_pos_y_entry, 0, 6, TGNumberFormat::kNESReal, 70, INFO_SOURCE_POS_Y, &source_pos_y_conv, "Src Y", &source_pos_y_label);
    source_pos_y_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -1e5, 1e5);

    TGLabel *source_pos_z_conv = nullptr;
    TGVerticalFrame *source_pos_z_wrap = CreateNarrowEntry(det_source_dis_row, source_pos_z_entry, 0, 6, TGNumberFormat::kNESReal, 70, INFO_SOURCE_POS_Z, &source_pos_z_conv, "Src Z", &source_pos_z_label);
    source_pos_z_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -1e5, 1e5);

    // One selector for all three: source distance above and both coordinates
    // here, rather than a separate mm/cm/in group for each.
    source_unit_sel = make_unit_selector(det_source_dis_row, 2); // cm
    add_unit_conversion(det_source_dis_entry, source_unit_sel, det_source_dis_conv);
    add_unit_conversion(source_pos_y_entry, source_unit_sel, source_pos_y_conv);
    add_unit_conversion(source_pos_z_entry, source_unit_sel, source_pos_z_conv);
    // Info panel quotes the offset live, so refresh it on every change.
    source_pos_y_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    source_pos_z_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    det_source_dis_row->AddFrame(source_pos_y_wrap, new TGLayoutHints(kLHintsTop, 0, 6, 0, 0));
    det_source_dis_row->AddFrame(source_pos_z_wrap, new TGLayoutHints(kLHintsTop, 0, 5, 0, 0));
    det_source_dis_row->AddFrame(source_unit_sel, new TGLayoutHints(kLHintsTop));

    // The three angles share one row, each under its own caption: they are one
    // piece of information - how the detector is placed - and reading them
    // apart invites setting one and forgetting the others.
    //
    // Angle is the polar angle from the beam; azimuth turns that direction
    // about the beam axis. Azimuth 0 is the zx plane on the +x side, which is
    // where every detector was before the azimuth existed, so leaving it at 0
    // reproduces the old single-plane geometry exactly. 180 puts the detector
    // on the far side of the source, 90 straight out of that plane. Roll then
    // turns the detector about its own axis without moving it, which matters
    // only for a crystal that is not round.
    //
    // "\xB0" is latin-1 degree - see the material info text for why it is an
    // escape rather than a literal.
    TGHorizontalFrame *det_angle_row = new TGHorizontalFrame(det_dims_frame);

    TGVerticalFrame *det_angle_wrap = CreateNarrowEntry(det_angle_row, det_angle_entry, 90, 5, TGNumberFormat::kNESReal, 72, INFO_DET_ANGLE, nullptr, "Angle(\xB0)", &det_angle_label);
    det_angle_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -180.0, 180.0);

    TGVerticalFrame *det_azimuth_wrap = CreateNarrowEntry(det_angle_row, det_azimuth_entry, 0, 5, TGNumberFormat::kNESReal, 72, INFO_DET_AZIMUTH, nullptr, "Azimuth(\xB0)", &det_azimuth_label);
    det_azimuth_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -360.0, 360.0);

    TGVerticalFrame *det_roll_wrap = CreateNarrowEntry(det_angle_row, det_roll_entry, 0, 5, TGNumberFormat::kNESReal, 72, INFO_DET_ROLL, nullptr, "Roll(\xB0)", &det_roll_label);
    det_roll_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -360.0, 360.0);

    // Info panel quotes all three values live, so refresh it on every change.
    det_angle_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    det_azimuth_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    det_roll_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    // Three columns where there used to be two, so each entry is a little
    // narrower and the gaps between them a little tighter - the row keeps the
    // width it had rather than pushing the Detector column wider.
    det_angle_row->AddFrame(det_angle_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 6, 0, 0));
    det_angle_row->AddFrame(det_azimuth_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 6, 0, 0));
    det_angle_row->AddFrame(det_roll_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));

    // The casing's tick and its dimensions in one titled frame, same as the
    // crystal's Dimensions above and the plastic cover in Simulation
    // Parameters. The tick reads "Enabled" because the title names the piece.
    //
    // The casing is two pieces - the curved cover around the crystal's sides
    // and the front disc facing the source - and each one carries its own
    // material and its own thickness, so they get a row each below the shared
    // crystal gap. The title no longer says "Aluminium": either piece can be
    // lead.
    TGGroupFrame *al_cover_frame = new GroupFrame(det_frame, "Detector cover");

    // Row 1: the tick, the crystal gap both pieces stand off by, and the unit
    // selector - which serves the two thicknesses on the rows below as well,
    // so the casing is described in one unit throughout.
    TGHorizontalFrame *al_dims_row = new TGHorizontalFrame(al_cover_frame);

    // The "Enabled" tick shares that row rather than taking a line of its own
    // above it, same as the plastic cover's. Built with al_dims_row as its
    // parent so it is a child of the row it is added to.
    TGHorizontalFrame *al_cover_row = CreateLabeledCheckButton(al_dims_row, "Enabled", al_cover_checkbox, INFO_AL_COVER);
    al_cover_checkbox->SetState(kButtonDown); // default: casing on
    al_cover_status_string = "al_cover_ON";
    al_cover_checkbox->Connect("Clicked()", "MyMainFrame", this, "al_cover_checkbox_clicked()");

    TGLabel *al_gap_conv = nullptr;
    TGVerticalFrame *al_gap_wrap = CreateNarrowEntry(al_dims_row, al_gap_entry, 1, 5, TGNumberFormat::kNESReal, 80, INFO_AL_GAP, &al_gap_conv, "Crystal gap", &al_gap_label);
    al_gap_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);

    al_unit_sel = make_unit_selector(al_dims_row, 1); // mm, applies to the gap and both thicknesses
    add_unit_conversion(al_gap_entry, al_unit_sel, al_gap_conv);
    // Info panel quotes these values live, so refresh it on every change.
    al_gap_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    al_dims_row->AddFrame(al_cover_row, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    al_dims_row->AddFrame(al_gap_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    al_dims_row->AddFrame(al_unit_sel, new TGLayoutHints(kLHintsCenterY));

    // One row per casing piece: what it is, how thick it is, what it is made
    // of. The material pickers have no titled box of their own - the row's own
    // caption names the piece, exactly as the chamber wall's material picker
    // is captioned by the plain label beside it.
    const char* cover_material_names[no_of_cover_materials] =
        { cover_material_name(1), cover_material_name(2) };
    const char* al_curved_material_infos[no_of_cover_materials] =
        { INFO_AL_CURVED_MATERIAL_ALUMINIUM, INFO_AL_CURVED_MATERIAL_LEAD };
    const char* al_front_material_infos[no_of_cover_materials] =
        { INFO_AL_FRONT_MATERIAL_ALUMINIUM, INFO_AL_FRONT_MATERIAL_LEAD };

    TGHorizontalFrame *al_curved_row = new TGHorizontalFrame(al_cover_frame);
    al_curved_material_label = new TGLabel(al_curved_row, "Curved cover");
    set_style(al_curved_material_label);
    MakeInfoClickable(al_curved_material_label, INFO_AL_CURVED_COVER);

    TGLabel *al_curved_thickness_conv = nullptr;
    TGVerticalFrame *al_curved_thickness_wrap = CreateNarrowEntry(al_curved_row, al_curved_thickness_entry, 1, 5, TGNumberFormat::kNESReal, 80, INFO_AL_CURVED_THICKNESS, &al_curved_thickness_conv, "Thickness", &al_curved_thickness_label);
    al_curved_thickness_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    add_unit_conversion(al_curved_thickness_entry, al_unit_sel, al_curved_thickness_conv);
    al_curved_thickness_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    TGVerticalFrame *al_curved_material_btns = CreateRadioRows(al_curved_row, no_of_cover_materials,
                                                               cover_material_names, no_of_cover_materials,
                                                               al_curved_material_rbtn,
                                                               1, "al_curved_material_radio_clicked",
                                                               al_curved_material_infos); // default: aluminium

    al_curved_row->AddFrame(al_curved_material_label, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    al_curved_row->AddFrame(al_curved_thickness_wrap, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    al_curved_row->AddFrame(al_curved_material_btns, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));

    TGHorizontalFrame *al_front_row = new TGHorizontalFrame(al_cover_frame);
    al_front_material_label = new TGLabel(al_front_row, "Front disc");
    set_style(al_front_material_label);
    MakeInfoClickable(al_front_material_label, INFO_AL_FRONT_DISC);

    TGLabel *al_front_thickness_conv = nullptr;
    TGVerticalFrame *al_front_thickness_wrap = CreateNarrowEntry(al_front_row, al_front_thickness_entry, 1, 5, TGNumberFormat::kNESReal, 80, INFO_AL_FRONT_THICKNESS, &al_front_thickness_conv, "Thickness", &al_front_thickness_label);
    al_front_thickness_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    add_unit_conversion(al_front_thickness_entry, al_unit_sel, al_front_thickness_conv);
    al_front_thickness_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    TGVerticalFrame *al_front_material_btns = CreateRadioRows(al_front_row, no_of_cover_materials,
                                                              cover_material_names, no_of_cover_materials,
                                                              al_front_material_rbtn,
                                                              1, "al_front_material_radio_clicked",
                                                              al_front_material_infos); // default: aluminium

    al_front_row->AddFrame(al_front_material_label, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    al_front_row->AddFrame(al_front_thickness_wrap, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    al_front_row->AddFrame(al_front_material_btns, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));

    // Target ladder: a square plate with a central hole (where the target
    // sits) placed at the source position, hole axis perpendicular to the
    // detector axis - so the plate stands edge-on to the detector and
    // gammas emitted from the hole centre toward the detector are partially
    // blocked by the ladder material around the hole. Off by default.
    //
    // Target ladder, chamber wall and wooden table are grouped together under
    // one "Experimental Setup" box: all three are fixtures of the lab frame
    // rather than of any one detector - they sit at (or around) the source
    // and stay put whatever the detector does - so they belong with each
    // other, as their own third column on the Setup page, rather than among
    // either Simulation Parameters' or the Detector's own controls.
    TGGroupFrame *experimental_setup_frame = new GroupFrame(setup_row, "Experimental Setup");

    TGGroupFrame *target_ladder_frame = new GroupFrame(experimental_setup_frame, "Target ladder");

    TGHorizontalFrame *target_ladder_row = CreateLabeledCheckButton(target_ladder_frame, "Enabled", target_ladder_checkbox, INFO_TARGET_LADDER);
    target_ladder_checkbox->SetState(kButtonUp); // default: off
    target_ladder_status_string = "target_ladder_OFF";
    target_ladder_checkbox->Connect("Clicked()", "MyMainFrame", this, "target_ladder_checkbox_clicked()");

    const char* target_ladder_material_names[3] = {"Copper", "Aluminium", "Tantalum"};
    const char* target_ladder_material_infos[3] = {INFO_LADDER_MATERIAL_COPPER,
                                                   INFO_LADDER_MATERIAL_ALUMINIUM,
                                                   INFO_LADDER_MATERIAL_TANTALUM};
    target_ladder_material_bgroup = CreateRadioGroup(target_ladder_frame, "Ladder material", 3,
                                                     target_ladder_material_names, 3, target_ladder_material_rbtn,
                                                     3, "target_ladder_material_radio_clicked",
                                                     target_ladder_material_infos); // default: Tantalum
    set_radio_group_enabled(target_ladder_material_rbtn, 3, kFALSE, target_ladder_material_int); // enabled only while the ladder is on

    // Side, hole diameter and thickness sit on one row and share a unit
    // selector, same layout as the Al/plastic/wall dimension rows - each entry
    // under its own caption. Defaults: 25 mm side, 20 mm hole diameter,
    // 2 mm thickness.
    TGHorizontalFrame *target_ladder_dims_row = new TGHorizontalFrame(target_ladder_frame);

    TGLabel *target_ladder_side_conv = nullptr;
    TGVerticalFrame *target_ladder_side_wrap = CreateNarrowEntry(target_ladder_dims_row, target_ladder_side_entry, 25, 5, TGNumberFormat::kNESReal, 80, INFO_LADDER_SIDE, &target_ladder_side_conv, "Side", &target_ladder_side_label);
    target_ladder_side_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    target_ladder_side_entry->SetState(kFALSE); // disabled until the ladder is enabled

    TGLabel *target_ladder_hole_dia_conv = nullptr;
    TGVerticalFrame *target_ladder_hole_dia_wrap = CreateNarrowEntry(target_ladder_dims_row, target_ladder_hole_dia_entry, 20, 5, TGNumberFormat::kNESReal, 80, INFO_LADDER_HOLE_DIA, &target_ladder_hole_dia_conv, "Hole dia.", &target_ladder_hole_dia_label);
    target_ladder_hole_dia_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    target_ladder_hole_dia_entry->SetState(kFALSE);

    TGLabel *target_ladder_thickness_conv = nullptr;
    TGVerticalFrame *target_ladder_thickness_wrap = CreateNarrowEntry(target_ladder_dims_row, target_ladder_thickness_entry, 2, 5, TGNumberFormat::kNESReal, 80, INFO_LADDER_THICKNESS, &target_ladder_thickness_conv, "Thickness", &target_ladder_thickness_label);
    target_ladder_thickness_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    target_ladder_thickness_entry->SetState(kFALSE);

    target_ladder_unit_sel = make_unit_selector(target_ladder_dims_row, 1); // mm, applies to all three
    add_unit_conversion(target_ladder_side_entry, target_ladder_unit_sel, target_ladder_side_conv);
    add_unit_conversion(target_ladder_hole_dia_entry, target_ladder_unit_sel, target_ladder_hole_dia_conv);
    add_unit_conversion(target_ladder_thickness_entry, target_ladder_unit_sel, target_ladder_thickness_conv);
    // Info panel quotes these values live, so refresh it on every change.
    target_ladder_side_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    target_ladder_hole_dia_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    target_ladder_thickness_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    target_ladder_dims_row->AddFrame(target_ladder_side_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    target_ladder_dims_row->AddFrame(target_ladder_hole_dia_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    target_ladder_dims_row->AddFrame(target_ladder_thickness_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    target_ladder_dims_row->AddFrame(target_ladder_unit_sel, new TGLayoutHints(kLHintsCenterY));

    // Reaction-chamber wall: an optional steel or aluminium disc placed on the
    // source-detector line, its face parallel to the detector face. Off by
    // default.
    // Built under Experimental Setup, alongside the target ladder and wooden
    // table (see the comment there): the wall is a fixed part of the chamber
    // the source sits in (see construction.cc - it stays on +x whatever the
    // detector does), not among the detector's own pieces.
    TGGroupFrame *wall_disc_frame = new GroupFrame(experimental_setup_frame, "Chamber wall");

    TGHorizontalFrame *wall_disc_row = CreateLabeledCheckButton(wall_disc_frame, "Enabled", wall_disc_checkbox, INFO_WALL_DISC);
    wall_disc_checkbox->SetState(kButtonUp); // default: off
    wall_disc_status_string = "wall_disc_OFF";
    wall_disc_checkbox->Connect("Clicked()", "MyMainFrame", this, "wall_disc_checkbox_clicked()");

    // Material picker without a titled box of its own - two buttons did not
    // warrant a frame inside a frame. A plain "Material" label at the left of
    // the row carries the caption the frame title used to (see CreateRadioRows).
    const char* wall_material_names[2] = {"Steel", "Aluminium"};
    const char* wall_material_infos[2] = {INFO_WALL_MATERIAL_STEEL, INFO_WALL_MATERIAL_ALUMINIUM};
    TGHorizontalFrame *wall_material_row = new TGHorizontalFrame(wall_disc_frame);

    wall_material_label = new TGLabel(wall_material_row, "Material");
    set_style(wall_material_label);
    MakeInfoClickable(wall_material_label, INFO_WALL_DISC); // no per-material text fits the caption itself

    TGVerticalFrame *wall_material_btns = CreateRadioRows(wall_material_row, 2,
                                                          wall_material_names, 2, wall_material_rbtn,
                                                          1, "wall_material_radio_clicked", wall_material_infos);
    set_radio_group_enabled(wall_material_rbtn, 2, kFALSE, wall_material_int); // enabled only while the wall is on

    wall_material_row->AddFrame(wall_material_label, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    wall_material_row->AddFrame(wall_material_btns, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));

    // Thickness, radius and distance-from-source sit on one row and share a
    // single unit selector (default mm), each under its own caption. Defaults:
    // 5 mm thickness, 50 mm radius, 5 mm distance from the source.
    TGHorizontalFrame *wall_dims_row = new TGHorizontalFrame(wall_disc_frame);

    TGLabel *wall_thickness_conv = nullptr;
    TGVerticalFrame *wall_thickness_wrap = CreateNarrowEntry(wall_dims_row, wall_thickness_entry, 5, 5, TGNumberFormat::kNESReal, 80, INFO_WALL_THICKNESS, &wall_thickness_conv, "Thickness", &wall_thickness_label);
    wall_thickness_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    wall_thickness_entry->SetState(kFALSE); // disabled until the wall is enabled

    TGLabel *wall_radius_conv = nullptr;
    TGVerticalFrame *wall_radius_wrap = CreateNarrowEntry(wall_dims_row, wall_radius_entry, 50, 5, TGNumberFormat::kNESReal, 80, INFO_WALL_RADIUS, &wall_radius_conv, "Radius", &wall_radius_label);
    wall_radius_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    wall_radius_entry->SetState(kFALSE);

    TGLabel *wall_distance_conv = nullptr;
    TGVerticalFrame *wall_distance_wrap = CreateNarrowEntry(wall_dims_row, wall_distance_entry, 5, 5, TGNumberFormat::kNESReal, 80, INFO_WALL_DISTANCE, &wall_distance_conv, "Distance", &wall_distance_label);
    wall_distance_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    wall_distance_entry->SetState(kFALSE); // disabled until the wall is enabled

    wall_unit_sel = make_unit_selector(wall_dims_row, 1); // mm, shared by thickness/radius/distance
    add_unit_conversion(wall_thickness_entry, wall_unit_sel, wall_thickness_conv);
    add_unit_conversion(wall_radius_entry, wall_unit_sel, wall_radius_conv);
    add_unit_conversion(wall_distance_entry, wall_unit_sel, wall_distance_conv);
    // Info panel quotes these values live, so refresh it on every change.
    wall_thickness_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    wall_radius_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    wall_distance_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    wall_dims_row->AddFrame(wall_thickness_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    wall_dims_row->AddFrame(wall_radius_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    wall_dims_row->AddFrame(wall_distance_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    wall_dims_row->AddFrame(wall_unit_sel, new TGLayoutHints(kLHintsCenterY));

    // Wooden table: one solid slab under the whole setup - the bench
    // everything stands on - as a scatterer. Off by default.
    // Built under Experimental Setup for the same reason the chamber wall is:
    // it is a fixture of the lab that every detector shares, not a part of
    // any one detector's assembly.
    TGGroupFrame *table_frame = new GroupFrame(experimental_setup_frame, "Wooden table");

    TGHorizontalFrame *table_row = CreateLabeledCheckButton(table_frame, "Enabled", table_checkbox, INFO_TABLE);
    table_checkbox->SetState(kButtonUp); // default: off
    table_status_string = "table_OFF";
    table_checkbox->Connect("Clicked()", "MyMainFrame", this, "table_checkbox_clicked()");

    // Two rows, each three captioned entries plus a unit selector, laid out
    // exactly like the wall's dimension row: the slab's size, then where its
    // centre sits. They get a unit selector each (see the table_pos_x comment
    // in class_declarations.h) - both default to cm, the scale a bench is
    // actually quoted in, rather than the mm the smaller pieces use.
    TGHorizontalFrame *table_dims_row = new TGHorizontalFrame(table_frame);

    TGLabel *table_length_conv = nullptr;
    TGVerticalFrame *table_length_wrap = CreateNarrowEntry(table_dims_row, table_length_entry, 100, 6, TGNumberFormat::kNESReal, 80, INFO_TABLE_LENGTH, &table_length_conv, "Length", &table_length_label);
    table_length_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    table_length_entry->SetState(kFALSE); // disabled until the table is enabled

    TGLabel *table_breadth_conv = nullptr;
    TGVerticalFrame *table_breadth_wrap = CreateNarrowEntry(table_dims_row, table_breadth_entry, 60, 6, TGNumberFormat::kNESReal, 80, INFO_TABLE_BREADTH, &table_breadth_conv, "Breadth", &table_breadth_label);
    table_breadth_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    table_breadth_entry->SetState(kFALSE);

    TGLabel *table_height_conv = nullptr;
    TGVerticalFrame *table_height_wrap = CreateNarrowEntry(table_dims_row, table_height_entry, 5, 6, TGNumberFormat::kNESReal, 80, INFO_TABLE_HEIGHT, &table_height_conv, "Height", &table_height_label);
    table_height_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    table_height_entry->SetState(kFALSE);

    table_unit_sel = make_unit_selector(table_dims_row, 2); // cm, applies to all three dimensions
    add_unit_conversion(table_length_entry, table_unit_sel, table_length_conv);
    add_unit_conversion(table_breadth_entry, table_unit_sel, table_breadth_conv);
    add_unit_conversion(table_height_entry, table_unit_sel, table_height_conv);
    // Info panel quotes these values live, so refresh it on every change.
    table_length_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    table_breadth_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    table_height_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    table_dims_row->AddFrame(table_length_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    table_dims_row->AddFrame(table_breadth_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    table_dims_row->AddFrame(table_height_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    table_dims_row->AddFrame(table_unit_sel, new TGLayoutHints(kLHintsCenterY));

    // Position of the slab's centre from the source at the origin. Unlike
    // every other dimension entry in the GUI these may be negative - the
    // default y is - so the limits are two-sided rather than 0..1e5.
    TGHorizontalFrame *table_pos_row = new TGHorizontalFrame(table_frame);

    TGLabel *table_pos_x_conv = nullptr;
    TGVerticalFrame *table_pos_x_wrap = CreateNarrowEntry(table_pos_row, table_pos_x_entry, 0, 6, TGNumberFormat::kNESReal, 80, INFO_TABLE_POS_X, &table_pos_x_conv, "X", &table_pos_x_label);
    table_pos_x_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -1e5, 1e5);
    table_pos_x_entry->SetState(kFALSE);

    TGLabel *table_pos_y_conv = nullptr;
    TGVerticalFrame *table_pos_y_wrap = CreateNarrowEntry(table_pos_row, table_pos_y_entry, -30, 6, TGNumberFormat::kNESReal, 80, INFO_TABLE_POS_Y, &table_pos_y_conv, "Y", &table_pos_y_label);
    table_pos_y_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -1e5, 1e5);
    table_pos_y_entry->SetState(kFALSE);

    TGLabel *table_pos_z_conv = nullptr;
    TGVerticalFrame *table_pos_z_wrap = CreateNarrowEntry(table_pos_row, table_pos_z_entry, 0, 6, TGNumberFormat::kNESReal, 80, INFO_TABLE_POS_Z, &table_pos_z_conv, "Z", &table_pos_z_label);
    table_pos_z_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, -1e5, 1e5);
    table_pos_z_entry->SetState(kFALSE);

    table_pos_unit_sel = make_unit_selector(table_pos_row, 2); // cm, applies to all three coordinates
    add_unit_conversion(table_pos_x_entry, table_pos_unit_sel, table_pos_x_conv);
    add_unit_conversion(table_pos_y_entry, table_pos_unit_sel, table_pos_y_conv);
    add_unit_conversion(table_pos_z_entry, table_pos_unit_sel, table_pos_z_conv);
    table_pos_x_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    table_pos_y_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");
    table_pos_z_entry->Connect("ValueSet(Long_t)", "MyMainFrame", this, "update_info_frame()");

    table_pos_row->AddFrame(table_pos_x_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    table_pos_row->AddFrame(table_pos_y_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    table_pos_row->AddFrame(table_pos_z_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    table_pos_row->AddFrame(table_pos_unit_sel, new TGLayoutHints(kLHintsCenterY));


    // CPU cores, number of events and Load Settings in one titled frame, all
    // three on a single row: two captioned entry columns, and the button beside
    // them (it needs no caption of its own). The button is bottom-aligned so it
    // lines up with the entries rather than centring against the taller
    // caption+entry columns.
    TGGroupFrame *run_setup_frame = new GroupFrame(grid_frame_2, "Run setup");

    TGHorizontalFrame *run_size_row = new TGHorizontalFrame(run_setup_frame);

    TGVerticalFrame *no_of_threads_wrap = CreateNarrowEntry(run_size_row, no_of_threads_entry, 4, 2, TGNumberFormat::kNESInteger, 50, INFO_CPU_CORES, nullptr, "CPU Cores", &no_of_threads_label);
    // Wider than the other entries: the limit is 1e8, and a long event count
    // plus the up/down spinner did not fit the 90px this used to be. The digit
    // width stays at 9 so the full 100000000 can still be typed and held - only
    // the rendered box is one digit narrower, which scrolls the longest values
    // rather than rejecting them.
    TGVerticalFrame *no_of_events_wrap = CreateNarrowEntry(run_size_row, no_of_events_entry, 1, 9, TGNumberFormat::kNESInteger, 124, INFO_NO_OF_EVENTS, nullptr, "No of events", &no_of_events_label);

    // Built here rather than with the other Analysis-column buttons further
    // down, so it can sit on this row; nothing else about it changes.
    load_settings_button = CreateButton(run_size_row, "Load Settings", "load_settings_button_clicked()", false,
                                        nullptr, nullptr, INFO_LOAD_SETTINGS);

    run_size_row->AddFrame(no_of_threads_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 10, 0, 0));
    run_size_row->AddFrame(no_of_events_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    run_size_row->AddFrame(load_settings_button, new TGLayoutHints(kLHintsBottom));

    // Physical cores are the default thread count: a Geant4 MT run is CPU-bound,
    // so hyperthreads give sharply diminishing returns. Pair (physical id, core
    // id) so multi-socket machines aren't undercounted (core id repeats per
    // socket). Logical processors become the *upper* limit, letting a user
    // oversubscribe on purpose without the default doing so.
    no_of_cores_string = gSystem->GetFromPipe(
        "awk '/^physical id/{p=$NF} /^core id/{print p\":\"$NF}' /proc/cpuinfo | sort -u | wc -l");
    //cout << "No of physical cores in CPU: " << no_of_cores_string << endl;
    no_of_cores_int = no_of_cores_string.Atoi();

    int no_of_logical_cores_int = std::thread::hardware_concurrency();

    // Fall back sanely if either probe failed (empty pipe, unknown concurrency),
    // which would otherwise set an invalid limit or default of 0.
    if (no_of_cores_int <= 0)         no_of_cores_int = no_of_logical_cores_int;
    if (no_of_cores_int <= 0)         no_of_cores_int = 1;
    if (no_of_logical_cores_int <= 0) no_of_logical_cores_int = no_of_cores_int;

    no_of_threads_entry->SetNumber(no_of_cores_int);
    no_of_threads_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 1, no_of_logical_cores_int);

    no_of_events_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 1, 1e8);

    // Second row: the random seed. 0 = a fresh seed every run (see
    // read_sim_params_from_gui()); the label beside it shows the seed the last
    // run actually used, and Reuse copies that into the entry to repeat it.
    TGHorizontalFrame *seed_row = new TGHorizontalFrame(run_setup_frame);
    TGVerticalFrame *seed_wrap = CreateNarrowEntry(seed_row, seed_entry, 0, 10, TGNumberFormat::kNESInteger, 124, INFO_SEED, nullptr, "Seed (0 = random)", &seed_label);
    seed_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0, 2147483647);

    last_seed_label = new TGLabel(seed_row, "Last seed: -");
    set_style(last_seed_label);
    MakeInfoClickable(last_seed_label, INFO_LAST_SEED);

    reuse_seed_button = CreateButton(seed_row, "Reuse", "reuse_seed_button_clicked()", false,
                                     nullptr, nullptr, INFO_LAST_SEED);

    seed_row->AddFrame(seed_wrap, new TGLayoutHints(kLHintsCenterY, 0, 10, 0, 0));
    seed_row->AddFrame(last_seed_label, new TGLayoutHints(kLHintsExpandX | kLHintsBottom, 0, 5, 0, 4));
    seed_row->AddFrame(reuse_seed_button, new TGLayoutHints(kLHintsBottom));

    run_setup_frame->AddFrame(run_size_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    run_setup_frame->AddFrame(seed_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_2->AddFrame(run_setup_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_2->AddFrame(rad_source_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_2->AddFrame(rad_nuclei_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, 0));
    // Import sits with the source controls it belongs to - the file it reads is
    // the source's energy distribution - rather than at the foot of the column
    // below the surroundings.
    grid_frame_2->AddFrame(import_energy_dis_file_button, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));

    experimental_setup_frame->AddFrame(target_ladder_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    experimental_setup_frame->AddFrame(wall_disc_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    experimental_setup_frame->AddFrame(table_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    setup_row->AddFrame(experimental_setup_frame, new TGLayoutHints(kLHintsTop, frame_margin, frame_margin, frame_margin, frame_margin));


    // Detector count and the "which one am I editing" selector first: they
    // decide what everything under them refers to.
    det_frame->AddFrame(no_of_det_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    det_frame->AddFrame(det_select_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    det_frame->AddFrame(det_shape_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, 0));
    det_frame->AddFrame(det_mat_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, 0));
    det_dims_frame->AddFrame(det_dia_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    det_dims_frame->AddFrame(det_dims_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    det_dims_frame->AddFrame(det_source_dis_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    det_dims_frame->AddFrame(det_angle_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    det_frame->AddFrame(det_dims_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));

    al_cover_frame->AddFrame(al_dims_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    al_cover_frame->AddFrame(al_curved_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    al_cover_frame->AddFrame(al_front_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    det_frame->AddFrame(al_cover_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));

    target_ladder_frame->AddFrame(target_ladder_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    target_ladder_frame->AddFrame(target_ladder_material_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, 0));
    target_ladder_frame->AddFrame(target_ladder_dims_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));

    wall_disc_frame->AddFrame(wall_disc_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    wall_disc_frame->AddFrame(wall_material_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, 0));
    wall_disc_frame->AddFrame(wall_dims_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));

    table_frame->AddFrame(table_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    table_frame->AddFrame(table_dims_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    table_frame->AddFrame(table_pos_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    // Not kLHintsExpandX: TGHorizontalLayout does not hand an ExpandX frame its
    // own width plus a share of the slack - it divides the leftover width
    // equally and *assigns* that to every expandable frame, so Simulation
    // Parameters and Detector would come out the same width regardless of what
    // they actually needed - and both carry dimension rows with three captioned
    // entry columns and a unit selector, so an equal half was losing the ends
    // of their captions. kLHintsTop instead gives each its natural width.
    setup_row->AddFrame(grid_frame_2, new TGLayoutHints(kLHintsTop, frame_margin, frame_margin, frame_margin, frame_margin));

    setup_row->AddFrame(det_frame, new TGLayoutHints(kLHintsTop, frame_margin, frame_margin, frame_margin, frame_margin));
    setup_tab->AddFrame(setup_row, new TGLayoutHints(kLHintsTop, 0, 0, 0, 0));
//*******************    
    // The default (Cylinder) is checked by CreateRadioGroup; run the slot by
    // hand to set the shape-dependent labels, since SetState doesn't emit.
    det_shape_selected(1);
//*******************

    // Build & Run page: Primary functions, with the Information panel
    // stacked underneath it in the spare space below rather than sharing the
    // Plot & Export page - the Control Info panel there needs that page to
    // itself, since it resizes to whichever help text is showing. info_frame
    // is added to functions_col further down, once it has been built - the
    // final MapSubwindows()/Layout() picks it up.
    TGCompositeFrame *build_tab = fTab->AddTab("Build & Run");
    TGVerticalFrame *functions_col = new TGVerticalFrame(build_tab);

    grid_frame_3 = new GroupFrame(functions_col, "Primary functions");
    // The two build-folder buttons share one row (same pairing as the Analysis
    // column's), each with kLHintsExpandX so they split the column width.
    TGHorizontalFrame *build_button_row = new TGHorizontalFrame(grid_frame_3);

    // Create clear build button
    clear_build_button = CreateButton(build_button_row, "Clear build folder", "clear_build_button_clicked()",
                                      true, nullptr, nullptr, INFO_CLEAR_BUILD);

    // Create build button (runs cmake then make)
    build_button = CreateButton(build_button_row, "Build (CMAKE + MAKE)", "build_button_clicked()",
                                true, nullptr, nullptr, INFO_BUILD);

    // The build button keeps its natural width and the clear button expands
    // into whatever is left, rather than the two splitting the row evenly:
    // this column is laid out at the width it asks for (see where
    // functions_col is added to build_tab), and an even split gives the
    // longer caption half a row that the shorter one only needs a third of -
    // which cut "Build (CMAKE + MAKE)" off at both ends.
    build_button_row->AddFrame(clear_build_button, new TGLayoutHints(kLHintsExpandX, 0, 5, 0, 0));
    build_button_row->AddFrame(build_button, new TGLayoutHints(kLHintsTop, 0, 0, 0, 0));

    vis_mode_frame = new GroupFrame(grid_frame_3, "Visualisation");

    // Two per row: the five options are paired up so the Visualisation box
    // stays short. Each pair frame is the parent of its two checkbox rows, and
    // both get kLHintsExpandX so the two columns split the width evenly; the
    // odd one out is padded with an empty label to keep its column aligned.
    TGHorizontalFrame *vis_pair_row_1 = new TGHorizontalFrame(vis_mode_frame);
    TGHorizontalFrame *vis_pair_row_2 = new TGHorizontalFrame(vis_mode_frame);
    TGHorizontalFrame *vis_pair_row_3 = new TGHorizontalFrame(vis_mode_frame);

    TGHorizontalFrame *vis_mode_row = CreateLabeledCheckButton(vis_pair_row_1, "Visualisation", vis_mode_checkbox, INFO_VIS_MODE);
    vis_mode_checkbox->SetState(kButtonDown); // default: visualisation on
    vis_mode_checkbox->Connect("Clicked()", "MyMainFrame", this, "vis_mode_checkbox_clicked()");

    TGHorizontalFrame *show_axes_row = CreateLabeledCheckButton(vis_pair_row_1, "Show axes", show_axes_checkbox, INFO_SHOW_AXES);
    show_axes_checkbox->SetState(kButtonDown); // default: axes shown

    // Ticked = wireframe, unticked = solid (the previous default).
    // The world volume is always wireframe and has no checkbox.
    // One "Wireframe:" heading instead of repeating the word in all three
    // labels - two columns of "... wireframe" would not fit the column width.
    wireframe_heading_label = new TGLabel(vis_mode_frame, "Wireframe:");
    set_style(wireframe_heading_label);
    MakeInfoClickable(wireframe_heading_label, INFO_WIREFRAME_HEADING);
    TGHorizontalFrame *det_wireframe_row     = CreateLabeledCheckButton(vis_pair_row_2, "Detector", det_wireframe_checkbox, INFO_DET_WIREFRAME);
    TGHorizontalFrame *al_wireframe_row      = CreateLabeledCheckButton(vis_pair_row_2, "Det. cover", al_wireframe_checkbox, INFO_AL_WIREFRAME);
    TGHorizontalFrame *plastic_wireframe_row = CreateLabeledCheckButton(vis_pair_row_3, "Plastic cover", plastic_wireframe_checkbox, INFO_PLASTIC_WIREFRAME);
    TGLabel *vis_pair_spacer = new TGLabel(vis_pair_row_3, "");

    vis_pair_row_1->AddFrame(vis_mode_row, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));
    vis_pair_row_1->AddFrame(show_axes_row, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));
    vis_pair_row_2->AddFrame(det_wireframe_row, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));
    vis_pair_row_2->AddFrame(al_wireframe_row, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));
    vis_pair_row_3->AddFrame(plastic_wireframe_row, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));
    vis_pair_row_3->AddFrame(vis_pair_spacer, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY));

    vis_mode_frame->AddFrame(vis_pair_row_1, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    vis_mode_frame->AddFrame(wireframe_heading_label, new TGLayoutHints(kLHintsLeft, frame_margin, frame_margin, frame_margin, 0));
    vis_mode_frame->AddFrame(vis_pair_row_2, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, 0));
    vis_mode_frame->AddFrame(vis_pair_row_3, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));

    TGHorizontalFrame *batch_mode_row = CreateLabeledCheckButton(grid_frame_3, "Batch mode", batch_mode_checkbox, INFO_BATCH_MODE);
    batch_mode_checkbox->Connect("Clicked()", "MyMainFrame", this, "batch_mode_checkbox_clicked()");

    // Isotope/material batches are driven by their picker checkboxes, so the
    // sweep offers only the numeric quantities.
    const char* batch_quantity_names[no_of_batch_quantities] = {"Particle energy", "Source distance",
                                           "Detector length", "Source Y", "Source Z"};
    const char* batch_quantity_infos[no_of_batch_quantities] = {INFO_BATCH_QUANTITY_ENERGY,
                                           INFO_BATCH_QUANTITY_DISTANCE,
                                           INFO_BATCH_QUANTITY_LENGTH,
                                           INFO_BATCH_QUANTITY_SOURCE_Y,
                                           INFO_BATCH_QUANTITY_SOURCE_Z};
    batch_quantity_bgroup = CreateRadioGroup(grid_frame_3, "Batch quantity to sweep", 2,
                                             batch_quantity_names, no_of_batch_quantities, batch_quantity_rbtn,
                                             1, "batch_quantity_radio_clicked", batch_quantity_infos);
    set_radio_group_enabled(batch_quantity_rbtn, no_of_batch_quantities, kFALSE, batch_quantity_int); // enabled only while batch mode is on

    // Generic min/max/step entries shared by all three sweepable quantities;
    // their label text is switched to the right units in
    // update_batch_ui_state() whenever the selected quantity changes. All
    // three sit on one row under their own labels row - the same shape as the
    // dimension rows in the Detector column, and three times shorter than the
    // label-beside-entry rows they replace, which matters in this column
    // because the Information panel now shares it.
    TGHorizontalFrame *batch_range_row = new TGHorizontalFrame(grid_frame_3);

    // Captions live inside their entry's column (see CreateNarrowEntry), so
    // they stay centred over the entries; the unit in each caption is rewritten
    // per swept quantity by batch_mode_checkbox_clicked().
    TGVerticalFrame *batch_min_wrap = CreateNarrowEntry(batch_range_row, batch_min_entry, 100, 6, TGNumberFormat::kNESReal, 90, INFO_BATCH_MIN, nullptr, "Min(keV)", &batch_min_label);
    batch_min_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    batch_min_entry->SetState(kFALSE);

    TGVerticalFrame *batch_max_wrap = CreateNarrowEntry(batch_range_row, batch_max_entry, 1000, 6, TGNumberFormat::kNESReal, 90, INFO_BATCH_MAX, nullptr, "Max(keV)", &batch_max_label);
    batch_max_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.0, 1e5);
    batch_max_entry->SetState(kFALSE);

    TGVerticalFrame *batch_step_wrap = CreateNarrowEntry(batch_range_row, batch_step_entry, 100, 6, TGNumberFormat::kNESReal, 90, INFO_BATCH_STEP, nullptr, "Step(keV)", &batch_step_label);
    batch_step_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.001, 1e5);
    batch_step_entry->SetState(kFALSE);

    batch_range_row->AddFrame(batch_min_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    batch_range_row->AddFrame(batch_max_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));
    batch_range_row->AddFrame(batch_step_wrap, new TGLayoutHints(kLHintsExpandX | kLHintsCenterY, 0, 5, 0, 0));

    // Populated here (rather than alongside init_geometry_fields()/
    // init_optional_components() further below) because rad_source_selected(1)
    // right below drives update_batch_ui_state(), which needs this table
    // already filled in.
    init_batch_quantities();

    /////////////////////////////
    // The default (Radioactive nuclei) is already checked by CreateRadioGroup,
    // but SetState doesn't emit Clicked(), so run the slot by hand. It drives
    // update_batch_ui_state(), which touches the batch widgets, so this must
    // stay below their construction.
    rad_source_selected(1);
    //////////////////////////////////

    // Create run simulation button (relabels itself "Stop Batch" during a sweep)
    // While a run is in flight run_sim_button is the Stop button, so it has
    // to stay clickable - can_disable skips disabling it in that case
    // (disabling it here would make the run unstoppable).
    run_sim_button = CreateButton(grid_frame_3, "Run Simulation", "run_sim_button_clicked()",
                                  true, [this]{ return !sim_running; }, nullptr, INFO_RUN_SIM);

    // Help sits under Run Simulation at the foot of this column rather than at
    // the foot of Simulation Parameters: it documents the whole window, not
    // that one column.
    parameters_help_button = CreateButton(grid_frame_3, "Help", "parameters_help_button_clicked()",
                                          true, nullptr, nullptr, INFO_HELP_BUTTON);

    grid_frame_3->AddFrame(build_button_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_3->AddFrame(vis_mode_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_3->AddFrame(batch_mode_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_3->AddFrame(batch_quantity_bgroup, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_3->AddFrame(batch_range_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_3->AddFrame(run_sim_button, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_3->AddFrame(parameters_help_button, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, 0, frame_margin));
    functions_col->AddFrame(grid_frame_3, new TGLayoutHints(kLHintsExpandX, 0, 0, 0, 0));
    // kLHintsTop, not kLHintsExpandX: this column asks for the width its
    // buttons and the batch min/max/step row need and no more, rather than
    // stretching to the page's full width.
    build_tab->AddFrame(functions_col, new TGLayoutHints(kLHintsTop, frame_margin, frame_margin, frame_margin, frame_margin));

    // Plot & Export page: Analysis and the Control Info panel stack
    // vertically in one column.
    TGCompositeFrame *analysis_tab = fTab->AddTab("Plot & Export");
    TGVerticalFrame *analysis_col = new TGVerticalFrame(analysis_tab);

    grid_frame_4 = new GroupFrame(analysis_col, "Analysis");
    status_label = new TGLabel(grid_frame_4, "  Ready  ");
    set_style(status_label);
    status_label->SetTextColor(kGreen + 2);
    MakeInfoClickable(status_label, INFO_STATUS_LABEL);

    
    // Two buttons per row instead of one per line: the pairs belong together
    // (plot then export what was plotted; save the parameters then leave), and
    // this column is the one with vertical space to spare. Each button keeps
    // kLHintsExpandX inside its row, so the pair splits the column width.
    TGHorizontalFrame *spectrum_button_row = new TGHorizontalFrame(grid_frame_4);
    TGHorizontalFrame *session_button_row  = new TGHorizontalFrame(grid_frame_4);

    // The plot's detector-number boxes with a caption beside it: `slots` of
    // them, `cols` to a row. The caption sits to the left of the whole block
    // rather than on its first row, which is what keeps a multi-row block
    // aligned under itself without spacers.
    //
    // Typed numbers here and ticks in the sum block below, because the two
    // selections are not the same question. The plot draws its detectors in
    // the ORDER they are named and at most six of them, which is a short
    // ordered list - what a row of number boxes is. The sum is an unordered
    // set of any size, which is what a row of ticks is (see sum_det_cbtn).
    //
    // Still a lambda rather than inline code: it is the only caller now, but
    // the loop is the fiddly part of the block and reads better named.
    // Read at plot time by plot_spec_button_clicked(), not on change - nothing
    // redraws until the button is pressed.
    //
    // No caption over the individual boxes: they are boxes of one kind, named
    // once by the label to their left, and a caption each would only repeat it.
    auto build_det_selection = [this](const char* caption, TGNumberEntry** entries,
                                      const char* info, int slots, int cols)
    {
        TGHorizontalFrame *outer = new TGHorizontalFrame(grid_frame_4);
        TGLabel *lbl = new TGLabel(outer, caption);
        set_style(lbl);
        MakeInfoClickable(lbl, info);
        outer->AddFrame(lbl, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));

        TGVerticalFrame *grid = new TGVerticalFrame(outer);
        for (int i = 0; i < slots; i += cols)
        {
            TGHorizontalFrame *row = new TGHorizontalFrame(grid);
            for (int c = 0; c < cols && i + c < slots; ++c)
            {
                TGVerticalFrame *wrap = CreateNarrowEntry(row, entries[i + c], 0, 2,
                                                          TGNumberFormat::kNESInteger, 42,
                                                          info);
                entries[i + c]->SetLimits(TGNumberFormat::kNELLimitMinMax, 0, MAX_DETECTORS);
                row->AddFrame(wrap, new TGLayoutHints(kLHintsCenterY, 0, 3, 0, 0));
            }
            grid->AddFrame(row, new TGLayoutHints(kLHintsLeft, 0, 0, 0, 2));
        }
        outer->AddFrame(grid, new TGLayoutHints(kLHintsCenterY, 0, 0, 0, 0));
        return outer;
    };

    // Which detectors the plot draws - any six of the array, in any order.
    // Comparing detector 2 against detector 5 is as ordinary a question as
    // plotting the first two. All boxes at 0 and the block asks for nothing,
    // so the file's detectors are plotted, up to the same six.
    TGHorizontalFrame *plot_det_row = build_det_selection("Plot detectors (0 = all, max 6)",
                                                          plot_det_entry, INFO_PLOT_DET_SELECT,
                                                          PLOT_DET_SLOTS, PLOT_DET_COLS);
    // Under the plot selection and above the two frames below it, because it
    // applies to every curve on the canvas - each detector's, and the summed
    // one - rather than to the sum or the gate in particular: draw the
    // resolution-broadened spectra only and leave the raw ones out (see
    // broadened_only_checkbox). Off by default, so the plot is the raw and
    // broadened pair it has always been.
    TGHorizontalFrame *broadened_only_row =
        CreateLabeledCheckButton(grid_frame_4, "Plot only broadened spec",
                                 broadened_only_checkbox, INFO_BROADENED_ONLY);
    broadened_only_checkbox->SetState(kButtonUp);

    // Beside it, since both say how the curves are drawn rather than which
    // ones: the y axis linear instead of logarithmic (see
    // linear_scale_checkbox). Off by default - the spectrum keeps the log axis
    // it has always had.
    {
        TGHorizontalFrame *lin_row = CreateLabeledCheckButton(broadened_only_row, "linear y scale",
                                                              linear_scale_checkbox, INFO_LINEAR_SCALE);
        linear_scale_checkbox->SetState(kButtonUp);
        broadened_only_row->AddFrame(lin_row, new TGLayoutHints(kLHintsCenterY, 20, 0, 0, 0));
    }

    // Directly under the boxes it applies to, on a row of its own: ticked, the
    // detectors named above also get one further curve between them, of what
    // they collected together in each event (see sum_dets_checkbox). Off by
    // default, so the plot is the set of singles spectra it has always been
    // until the add-back is asked for.
    //
    // Its own row rather than the end of the block above because this column is
    // as wide as the window leaves it - a row of boxes and their label already
    // fill that width, and anything after them is simply off the edge of the
    // screen. The same is why the gate below takes two rows.
    //
    // The sum and the coincidence gate get a titled frame each, under the plot
    // selection they both act on. They are two independent questions - which
    // detectors are added together into one more curve, and which events are
    // plotted at all - and read as one undifferentiated stack of four rows
    // when they sat loose in the column together. Each frame's title names
    // what the rows inside it do, so neither needs a caption repeating it.
    TGGroupFrame *sum_frame   = new GroupFrame(grid_frame_4, "Detector sum");
    TGGroupFrame *coinc_frame = new GroupFrame(grid_frame_4, "Coincidence gate");

    TGHorizontalFrame *sum_row = CreateLabeledCheckButton(sum_frame, "Sum detectors",
                                                          sum_dets_checkbox, INFO_SUM_DETS);
    sum_dets_checkbox->SetState(kButtonUp);
    // Beside it, and short enough to share the row: draw the sum alone,
    // without the detectors' own curves under it (see sum_only_checkbox).
    {
        TGHorizontalFrame *only_row = CreateLabeledCheckButton(sum_row, "plot only sum spec",
                                                               sum_only_checkbox, INFO_SUM_ONLY);
        sum_only_checkbox->SetState(kButtonUp);
        sum_row->AddFrame(only_row, new TGLayoutHints(kLHintsCenterY, 20, 0, 0, 0));
    }

    // Which detectors that sum runs over: one tick per detector the setup can
    // hold, captioned with its number, SUM_DET_COLS to a row. None ticked
    // means every detector in the file (see sum_det_cbtn).
    //
    // Laid out like the plot block above - caption to the left of a grid of
    // rows - but built here rather than through build_det_selection(), which
    // makes number entries. The cells follow CreateCheckGroup: an icon-only
    // TGCheckButton with its number in a TGLabel beside it, the label
    // forwarding its clicks to the button, so the number is as clickable as
    // the tick. Not CreateCheckGroup() itself, which puts its caption in a
    // titled frame above the grid and checks one button by default; this
    // block's caption belongs beside it and its default is nothing ticked.
    TGHorizontalFrame *sum_det_row = new TGHorizontalFrame(sum_frame);
    {
        TGLabel *sum_det_label = new TGLabel(sum_det_row, "Sum these (none = all)");
        set_style(sum_det_label);
        MakeInfoClickable(sum_det_label, INFO_SUM_DET_SELECT);
        sum_det_row->AddFrame(sum_det_label, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));

        TGVerticalFrame *grid = new TGVerticalFrame(sum_det_row);
        for (int i = 0; i < SUM_DET_SLOTS; i += SUM_DET_COLS)
        {
            TGHorizontalFrame *row = new TGHorizontalFrame(grid);
            for (int c = 0; c < SUM_DET_COLS && i + c < SUM_DET_SLOTS; ++c)
            {
                const int k = i + c;
                sum_det_cbtn[k] = new TGCheckButton(row, "");
                sum_det_cbtn[k]->SetState(kButtonUp); // default: none ticked
                connect_button_info(sum_det_cbtn[k], INFO_SUM_DET_SELECT);
                row->AddFrame(sum_det_cbtn[k], new TGLayoutHints(kLHintsCenterY, 1, 1, 2, 2));

                // The detector's number, as its caption. TGLabel copies the
                // string, so the temporary is fine.
                TGLabel *num = new TGLabel(row, TString::Format("%d", k + 1));
                set_style(num);
                num->AddInput(kButtonPressMask);
                label_click_targets[num->GetId()] = sum_det_cbtn[k];
                control_info_targets[num->GetId()] = INFO_SUM_DET_SELECT;
                num->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "label_click_slot(Event_t*)");
                row->AddFrame(num, new TGLayoutHints(kLHintsCenterY, 1, 6, 2, 2));
            }
            grid->AddFrame(row, new TGLayoutHints(kLHintsLeft, 0, 0, 0, 2));
        }
        sum_det_row->AddFrame(grid, new TGLayoutHints(kLHintsCenterY, 0, 0, 0, 0));
    }

    // Coincidence gate, in its own frame: which detector must ALSO have fired
    // for an event to be plotted, and the deposit in it above which it counts
    // as having fired. 0 in the first box is no gate at all, which is the
    // singles spectrum this column has always drawn. Both are read at plot
    // time, like the boxes above - there is nothing to redraw until the button
    // is pressed.
    //
    // Deliberately no window/resolving-time entry beside them: see the
    // coinc_det_entry declaration for why one event already IS the window.
    TGHorizontalFrame *coinc_row = new TGHorizontalFrame(coinc_frame);
    TGLabel *coinc_det_label = new TGLabel(coinc_row, "Coincidence with det (0 = off)");
    set_style(coinc_det_label);
    MakeInfoClickable(coinc_det_label, INFO_COINC_DET);
    coinc_row->AddFrame(coinc_det_label, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));
    {
        TGVerticalFrame *wrap = CreateNarrowEntry(coinc_row, coinc_det_entry, 0, 2,
                                                  TGNumberFormat::kNESInteger, 42,
                                                  INFO_COINC_DET);
        coinc_det_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0, MAX_DETECTORS);
        coinc_row->AddFrame(wrap, new TGLayoutHints(kLHintsCenterY, 0, 12, 0, 0));
    }
    // The gate's energy window on that detector, on the row below it: a lower
    // edge, and an upper edge that is off when left at 0 - so the gate reads
    // as the plain threshold it was until an upper limit is typed, and a
    // window around a peak is a matter of filling the second box.
    //
    // Under the detector rather than beside it because this column has only
    // the width the window can spare it, and a row of three labels and three
    // entries runs off the right of the screen (see the sum row above).
    TGHorizontalFrame *gate_row = new TGHorizontalFrame(coinc_frame);
    TGLabel *coinc_thresh_label = new TGLabel(gate_row, "Energy gating window, min (MeV)");
    set_style(coinc_thresh_label);
    MakeInfoClickable(coinc_thresh_label, INFO_COINC_THRESH);
    gate_row->AddFrame(coinc_thresh_label, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));
    {
        // kNESReal - free-format, showing exactly what was typed - rather than
        // a fixed number of decimals. This is a window on the spectrum's own
        // axis, in MeV binned to the keV: 0.5 is the ordinary case and should
        // read as 0.5, but 0.6617 has to survive being typed, and any FIXED
        // width rounds one of those two away.
        TGVerticalFrame *wrap = CreateNarrowEntry(gate_row, coinc_thresh_entry, 0, 6,
                                                  TGNumberFormat::kNESReal, 70,
                                                  INFO_COINC_THRESH);
        coinc_thresh_entry->SetLimits(TGNumberFormat::kNELLimitMin, 0);
        gate_row->AddFrame(wrap, new TGLayoutHints(kLHintsCenterY, 0, 12, 0, 0));
    }
    TGLabel *coinc_thresh_hi_label = new TGLabel(gate_row, "max (MeV, 0 = off)");
    set_style(coinc_thresh_hi_label);
    MakeInfoClickable(coinc_thresh_hi_label, INFO_COINC_THRESH_HI);
    gate_row->AddFrame(coinc_thresh_hi_label, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));
    {
        TGVerticalFrame *wrap = CreateNarrowEntry(gate_row, coinc_thresh_hi_entry, 0, 6,
                                                  TGNumberFormat::kNESReal, 70,
                                                  INFO_COINC_THRESH_HI);
        coinc_thresh_hi_entry->SetLimits(TGNumberFormat::kNELLimitMin, 0);
        gate_row->AddFrame(wrap, new TGLayoutHints(kLHintsCenterY, 0, 3, 0, 0));
    }

    // Peak fit, under the gate: an energy window on the plotted spectrum and
    // what to fit inside it. Its own titled frame for the same reason the sum
    // and the gate have one each - it is a third independent question (which
    // part of the spectrum to measure), and the three read as one undivided
    // stack of rows without their titles.
    //
    // Below the gate rather than above it because it acts on the spectrum the
    // rows above produce: the gate decides which events are plotted, and the
    // fit measures a peak of whatever came out.
    TGGroupFrame *fit_frame = new GroupFrame(grid_frame_4, "Peak fit");

    TGHorizontalFrame *fit_row = CreateLabeledCheckButton(fit_frame, "Fit peak",
                                                          fit_peak_checkbox, INFO_FIT_PEAK);
    fit_peak_checkbox->SetState(kButtonUp);
    // The model, on the same row as the tick that switches the fit on: both
    // are short, and all three together say what will be fitted in one line.
    {
        TGHorizontalFrame *two_row = CreateLabeledCheckButton(fit_row, "two peaks",
                                                              fit_two_peaks_checkbox, INFO_FIT_TWO_PEAKS);
        fit_two_peaks_checkbox->SetState(kButtonUp);
        fit_row->AddFrame(two_row, new TGLayoutHints(kLHintsCenterY, 20, 0, 0, 0));

        TGHorizontalFrame *quad_row = CreateLabeledCheckButton(fit_row, "quad. baseline",
                                                               fit_quad_baseline_checkbox, INFO_FIT_QUAD_BASELINE);
        fit_quad_baseline_checkbox->SetState(kButtonUp);
        fit_row->AddFrame(quad_row, new TGLayoutHints(kLHintsCenterY, 20, 0, 0, 0));
    }

    // The window itself, on the row below - laid out like the gate's window
    // above it, which is the same question asked of a different thing, so the
    // two rows are read the same way.
    TGHorizontalFrame *fit_range_row = new TGHorizontalFrame(fit_frame);
    TGLabel *fit_min_label = new TGLabel(fit_range_row, "Fit range, min (MeV)");
    set_style(fit_min_label);
    MakeInfoClickable(fit_min_label, INFO_FIT_RANGE);
    fit_range_row->AddFrame(fit_min_label, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));
    {
        TGVerticalFrame *wrap = CreateNarrowEntry(fit_range_row, fit_min_entry, 0, 6,
                                                  TGNumberFormat::kNESReal, 70,
                                                  INFO_FIT_RANGE);
        fit_min_entry->SetLimits(TGNumberFormat::kNELLimitMin, 0);
        fit_range_row->AddFrame(wrap, new TGLayoutHints(kLHintsCenterY, 0, 12, 0, 0));
    }
    TGLabel *fit_max_label = new TGLabel(fit_range_row, "max (MeV)");
    set_style(fit_max_label);
    MakeInfoClickable(fit_max_label, INFO_FIT_RANGE);
    fit_range_row->AddFrame(fit_max_label, new TGLayoutHints(kLHintsCenterY, 0, 8, 0, 0));
    {
        TGVerticalFrame *wrap = CreateNarrowEntry(fit_range_row, fit_max_entry, 0, 6,
                                                  TGNumberFormat::kNESReal, 70,
                                                  INFO_FIT_RANGE);
        fit_max_entry->SetLimits(TGNumberFormat::kNELLimitMin, 0);
        fit_range_row->AddFrame(wrap, new TGLayoutHints(kLHintsCenterY, 0, 3, 0, 0));
    }

    // Below the fit and above the buttons that need it: Export's Geometric
    // fraction (Omega/4pi) column defaults to the run's own simulated photon
    // hits on the crystal (see export_spec_button_clicked.h), falling back to
    // the analytic on-axis solid-disc formula only when the output.root has
    // no hit data. Tick this to force that analytic formula always, e.g. to
    // compare the two or when the simulated hits are known to be unreliable
    // for an annular, tilted, tapered or polygonal crystal (see its info
    // text). Off by default, so exports behave exactly as they always have.
    TGHorizontalFrame *geom_frac_method_row =
        CreateLabeledCheckButton(grid_frame_4, "Use analytic formula for geometric fraction",
                                 geom_frac_analytic_checkbox, INFO_GEOM_FRAC_METHOD);
    geom_frac_analytic_checkbox->SetState(kButtonUp);

    // The green curve's broadening is derived automatically from the
    // detector material (see plot_spec_button_clicked()) rather than entered
    // here, so there is nothing to configure in this column for it.
    plot_spec_button = CreateButton(spectrum_button_row, "Plot spectrum", "plot_spec_button_clicked()",
                                    true, nullptr, nullptr, INFO_PLOT_SPEC);
    plot_spec_button->SetTextColor(kGreen + 2);

    // Export needs the spectra built by plot_spec_button_clicked() - one per
    // detector; until they exist there is nothing to export, so can_enable
    // keeps it disabled even when everything else is re-enabled.
    export_spec_button = CreateButton(spectrum_button_row, "Export to ASCII file", "export_spec_button_clicked()",
                                      true, nullptr, [this]{ return !h1.empty(); }, INFO_EXPORT_SPEC);
    export_spec_button->SetTextColor(kGreen + 2);
    // Export needs the spectra (h1) that plot_spec_button_clicked() builds
    // from the merged output.root, so it starts disabled and is only enabled
    // once a spectrum has been plotted.
    export_spec_button->SetState(kButtonDisabled);

    save_settings_button = CreateButton(session_button_row, "Save Settings", "save_settings_button_clicked()", false,
                                        nullptr, nullptr, INFO_SAVE_SETTINGS);

    exit_button = CreateButton(session_button_row, "Exit", "exit_button_clicked()",
                               true, nullptr, nullptr, INFO_EXIT);
    exit_button->SetTextColor(kRed);

    spectrum_button_row->AddFrame(plot_spec_button, new TGLayoutHints(kLHintsExpandX, 0, 5, 0, 0));
    spectrum_button_row->AddFrame(export_spec_button, new TGLayoutHints(kLHintsExpandX, 0, 0, 0, 0));
    session_button_row->AddFrame(save_settings_button, new TGLayoutHints(kLHintsExpandX, 0, 5, 0, 0));
    session_button_row->AddFrame(exit_button, new TGLayoutHints(kLHintsExpandX, 0, 0, 0, 0));

    grid_frame_4->AddFrame(status_label, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_4->AddFrame(plot_det_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_4->AddFrame(broadened_only_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));

    sum_frame->AddFrame(sum_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    sum_frame->AddFrame(sum_det_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_4->AddFrame(sum_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));

    coinc_frame->AddFrame(coinc_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    coinc_frame->AddFrame(gate_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_4->AddFrame(coinc_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));

    fit_frame->AddFrame(fit_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    fit_frame->AddFrame(fit_range_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_4->AddFrame(fit_frame, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_4->AddFrame(geom_frac_method_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, 0));
    grid_frame_4->AddFrame(spectrum_button_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));
    grid_frame_4->AddFrame(session_button_row, new TGLayoutHints(kLHintsExpandX, frame_margin, frame_margin, frame_margin, frame_margin));

    // Source-to-object distances panel; its text is maintained by
    // update_info_frame() and is shown at all times, including while a batch
    // is pending or running.
    // It sits under the Primary functions column (functions_col), not in the
    // Analysis column - see the comment where functions_col is created.
    info_frame = new GroupFrame(functions_col, "Information");
    info_label = new TGLabel(info_frame, "");
    set_style(info_label);
    info_label->SetTextJustify(kTextLeft | kTextTop);
    info_frame->AddFrame(info_label, new TGLayoutHints(kLHintsExpandX | kLHintsExpandY, frame_margin, frame_margin, frame_margin, frame_margin));

    // On-demand help panel: blank until the user clicks a control label
    // registered via MakeInfoClickable(), which then shows that label's
    // help text here - independent of info_frame's always-on summary above.
    control_info_frame = new GroupFrame(analysis_col, "Control Info");
    // Wrapped to info_wrap_fallback_px for now - the panel has no width to
    // measure until the window below is laid out, which is why the Resize()
    // there re-shows this text at the real width.
    control_info_label = new TGLabel(control_info_frame, wrap_info_text(INFO_PANEL_INTRO).Data());
    set_style(control_info_label);
    control_info_label->SetTextJustify(kTextLeft | kTextTop);
    control_info_frame->AddFrame(control_info_label, new TGLayoutHints(kLHintsExpandX | kLHintsExpandY, frame_margin, frame_margin, frame_margin, frame_margin));

    functions_col->AddFrame(info_frame, new TGLayoutHints(kLHintsExpandX | kLHintsExpandY, 0, 0, 5, 0));

    analysis_col->AddFrame(grid_frame_4, new TGLayoutHints(kLHintsExpandX, 0, 0, 0, 0));
    analysis_col->AddFrame(control_info_frame, new TGLayoutHints(kLHintsExpandX | kLHintsExpandY, 0, 0, 5, 0));
    // kLHintsTop, not kLHintsExpandX: this page is laid out at the width its
    // own widest row needs (see the Resize() below), not stretched to fill a
    // window wider than its controls.
    analysis_tab->AddFrame(analysis_col, new TGLayoutHints(kLHintsTop, frame_margin, frame_margin, frame_margin, frame_margin));

    init_geometry_fields(); // registry consumed by save/load_settings_button_clicked()
    init_optional_components(); // registry consumed by the al_cover/plastic_cover/wall_disc checkbox slots and save/load_settings_button_clicked()
    // init_batch_quantities() already ran earlier, right after the batch
    // min/max/step entries were constructed (see note there).

    // Every detector starts as a copy of what the widgets were just built
    // with, so detector 1 is exactly the default setup this program has always
    // opened with and the others are that same detector until they are edited.
    // Taken from the widgets rather than from DetectorConfig's own member
    // initialisers so the two can never drift apart: the constructor above is
    // the single place a default is written.
    store_active_detector();
    for (int i = 1; i < MAX_DETECTORS; ++i) det_cfg[i] = det_cfg[0];
    no_of_detectors_changed(); // grey out "Det 2".."Det 6" at the default count of 1

    update_info_frame(); // fill in the defaults (Cs137 / NaI:Tl)
    update_unit_conversions(); // fill in the "= x in"/"= x cm" lines under the dimensions
    

    // The columns carry their own 2px margins (and each is a captioned group
    // frame with its own border), so the window edge needs nothing beyond
    // them - anything here is spacing on top of spacing.
    AddFrame(fTab, new TGLayoutHints(kLHintsExpandX | kLHintsExpandY, 0, 0, 0, 0));
       
    // Set up the main frame
    SetWindowName("GARUDA : Geant4 And Root-based Utility for Detection and Analysis");
    MapSubwindows();
    Layout();
    UInt_t dw = GetDefaultWidth();
    UInt_t dh = GetDefaultHeight();
    // Every column is laid out at its own natural width now (kLHintsTop, all
    // four), so the default width is exactly what the controls need and any
    // window wider than it is grey space between the last column and the
    // frame - which is what the slack this used to add became once the
    // columns stopped stretching into it. Opened at the default, and never
    // wider than the display.
    //
    // No minimum: a narrower window than the 1400 this once forced is a
    // narrower window that still shows every control, which is the only thing
    // the minimum was protecting.
    UInt_t screen_w  = gClient->GetDisplayWidth();
    UInt_t max_w     = (screen_w > window_screen_margin) ? screen_w - window_screen_margin : screen_w;
    UInt_t want_w    = dw;
    if (want_w > max_w) want_w = max_w;
    Resize(want_w, dh);

    // Only now does the Control Info panel have its final width, so this is
    // where the wrap width is taken (see info_wrap_px for why it is taken once
    // and kept). The opening text was wrapped to the fallback width while the
    // panel was being built; re-show it so it fills the panel like every text
    // clicked afterwards will.
    Layout();
    info_wrap_px = measure_info_wrap_px();
    show_control_info(INFO_PANEL_INTRO);

    MapWindow();
}

MyMainFrame::~MyMainFrame() {
    // c1 is deleted first (while the histograms are still valid), then f1
    // which owns them. The vectors only hold pointers into that file, so
    // clearing them is all that is left to do here.
    if (c1) { delete c1; c1 = nullptr; }
    if (f1) { f1->Close(); delete f1; f1 = nullptr; }
    h1.clear();
    h1_gaus.clear();

    // fTab has kDeepCleanup set, so this recursively deletes every widget
    // nested under it (number entries, unit selectors, labels, buttons, and
    // the grid_frame_2..4/det_frame groups themselves) — no manual
    // per-widget delete list needed.
    Cleanup();
}
