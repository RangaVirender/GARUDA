#pragma once
#include "class_declarations.h"
#include "TMath.h"

TH1D* MyMainFrame::spec2gauss(const TH1D* hist, Double_t res_a, Double_t res_b) {
    // Named after the histogram it broadens rather than a fixed "hist_gaus":
    // with one broadened spectrum per detector, a shared name makes ROOT
    // replace the previous histogram in the current directory ("Replacing
    // existing TH1... potential memory leak") and leaves two live pointers
    // fighting over one name.
    TString gaus_name = TString(hist->GetName()) + "_gaus";
    TH1D* hist_gaus = new TH1D(gaus_name, "", no_of_bins_h1, min_bin_h1, max_bin_h1);

    for (Int_t i = 2; i < no_of_bins_h1; ++i) {
        Double_t count = hist->GetBinContent(i);
        if (count == 0.0) continue;                  // skip empty bins

        // 1 bin = 1 keV, so the bin number doubles as the energy in keV.
        Double_t sigma = TMath::Sqrt(res_a + res_b * i);
        if (sigma <= 0.0) continue;                   // degenerate for TMath::Gaus below

        Int_t window = (Int_t)(4.0 * sigma + 1);       // ±4σ in bin units
        Int_t jMin = std::max(1,               i - window);
        Int_t jMax = std::min(no_of_bins_h1,  i + window);
        for (Int_t j = jMin; j <= jMax; ++j) {
            Double_t w = count * TMath::Gaus(j, i, sigma, kTRUE);
            hist_gaus->AddBinContent(j, w);
        }
    }
    return hist_gaus;
}
