#pragma once
#include "class_declarations.h"

// Entries use the same 18px font as the labels, so the numbers match the field
// labels above them. The entry is grown to entry_row_height so the taller
// glyphs do not clip. Resolved once and cached.
FontStruct_t MyMainFrame::entry_font()
{
    static FontStruct_t f = gClient->GetFontByName(
        "-adobe-helvetica-medium-r-normal--18-*-*-*-p-*-iso8859-1");
    return f;
}

// Smaller than the 18px field font on purpose: the converted value is a
// reminder, not something you can edit, and the dimension rows only have the
// vertical room for a second line if that line is short.
FontStruct_t MyMainFrame::conversion_font()
{
    static FontStruct_t f = gClient->GetFontByName(
        "-adobe-helvetica-medium-r-normal--12-*-*-*-p-*-iso8859-1");
    return f;
}

// Left in the default text colour rather than the labels' blue, so the line
// reads as an annotation of the entry above it instead of as another field
// label.
void MyMainFrame::style_conversion_label(TGLabel* lbl)
{
    lbl->SetTextFont(conversion_font());
    lbl->Resize(lbl->GetDefaultWidth(), lbl->GetDefaultHeight());
}

// The 18px font every label and button in the app is styled with. Resolved
// once and cached, since set_style() is called once per widget during
// construction (dozens of times) and wrap_info_text() measures every word of
// the Control Info text against it - repeating the GetFontByName() lookup for
// the same string would be wasted work.
FontStruct_t MyMainFrame::label_font()
{
    static FontStruct_t f = gClient->GetFontByName(
        "-adobe-helvetica-medium-r-normal--18-*-*-*-p-*-iso8859-1");
    return f;
}

void MyMainFrame::set_style(TGFrame *widget)
{
    const FontStruct_t font_struct = label_font();

    if (auto *lbl = dynamic_cast<TGLabel*>(widget))
    {
        lbl->SetTextFont(font_struct);
        lbl->SetTextColor(kBlue);
        // TGLabel overrides GetDefaultWidth() to use font metrics — safe to call.
        lbl->Resize(lbl->GetDefaultWidth(), lbl->GetDefaultHeight());
    }
    else if (auto *ne = dynamic_cast<TGNumberEntry*>(widget))
    {
        // Entries use a slightly smaller font than the 18px labels: an 18px
        // glyph clips in the number entry's box, but 16px fits with the entry
        // grown to entry_row_height (see the Resize below and in CreateEntryRow).
        ne->GetNumberEntry()->SetFont(entry_font());
        ne->Resize(ne->GetWidth(), entry_row_height);
    }
    // Every TGCheckButton/TGRadioButton in the app is now icon-only (empty
    // label - see CreateLabeledCheckButton/CreateRadioGroup/CreateCheckGroup),
    // with its visible text drawn by a separate TGLabel next to it, so
    // set_style() never actually receives one; no dedicated branch needed.
    else if (auto *btn = dynamic_cast<TGTextButton*>(widget))
    {
        btn->SetFont(font_struct);
        btn->SetTextColor(kBlue);
        // TGTextButton::GetDefaultSize() computes both width AND height from
        // the label/font/margins every time the parent frame lays out its
        // children - it ignores whatever Resize() sets, so a plain
        // btn->Resize(w, button_row_height) (the previous approach here) has
        // no lasting effect: the very next Layout() pass asks the button for
        // its own default size again and gets the same font-derived height
        // back. Growing the top/bottom margins is what actually changes that
        // computed default, so the taller size sticks across relayouts.
        btn->SetMargins(btn->GetLeftMargin(), btn->GetRightMargin(),
                        button_row_v_margin, button_row_v_margin);
        btn->Resize(btn->GetDefaultWidth(), btn->GetDefaultHeight());
    }
}
