#pragma once
#include "class_declarations.h"
#include "TF1.h"
#include "TMath.h"
#include "TFitResult.h" // the fit's validity, which its status code does not give

// Fits one energy window of a plotted spectrum with one or two Gaussians over
// a polynomial baseline, draws the result on the spectrum and records the
// numbers for the Information panel.
//
// The model is the one a gamma spectrum asks for and no more: a peak is a
// Gaussian, and what runs under it over a window a few FWHM wide is a straight
// line (Compton continuum, locally) or, when the window sits on the shoulder
// of a bigger structure, a parabola. Two Gaussians share ONE baseline rather
// than being fitted one at a time, which is the point of the two-peak option:
// a doublet's members sit on each other's tails, and fitting them separately
// hands each one the other's counts.
//
// The window comes in, and the centroids and widths go out, in MeV - the
// spectrum's own axis unit (see no_of_bins_h1/max_bin_h1: 0-10 MeV in 1 keV
// bins). Nothing is converted anywhere along the way, so a number typed in the
// Fit range boxes is read off the plot's x axis directly and the fitted
// centroid can be checked against it by eye.
bool MyMainFrame::fit_peak_in_spectrum(TH1D* hist, int det_index,
                                       double min_mev, double max_mev,
                                       bool two_peaks, bool quad_baseline)
{
    if (!hist) return false;

    // The name a message about this spectrum uses - "Det 3" or "the summed
    // spectrum", since the sum belongs to no detector.
    const TString who = (det_index == SUM_SPECTRUM_INDEX)
                      ? TString("the summed spectrum")
                      : detector_label(det_index);

    const double lo = min_mev, hi = max_mev; // the histogram axis' own unit
    const int    b_lo = hist->FindBin(lo);
    const int    b_hi = hist->FindBin(hi);
    // Enough bins to have more of them than parameters, or the fit is not a
    // measurement. Six parameters at most (two Gaussians and a pol2), so ten
    // bins is the floor - the bins are 1 keV, so a window under 0.01 MeV wide
    // is a typo.
    if (b_hi - b_lo < 10)
    {
        cout << "\033[33m" << "Note: the peak-fit window is only "
             << (b_hi - b_lo) << " bins wide - too narrow to fit. Widen it."
             << "\033[0m" << endl;
        return false;
    }

    // Seeds. A Gaussian fit finds the peak nearest where it is told to look,
    // so these are what decides whether the fit lands on the peak or on the
    // continuum beside it - they are taken from the data rather than left at
    // ROOT's defaults.
    //
    // The baseline first, from the ends of the window: the outermost few bins
    // on each side are the part of it the peaks contribute least to.
    const int edge = std::max(1, (b_hi - b_lo)/10);
    double base_lo = 0.0, base_hi = 0.0;
    for (int b = b_lo; b < b_lo + edge; ++b) base_lo += hist->GetBinContent(b);
    for (int b = b_hi - edge + 1; b <= b_hi; ++b) base_hi += hist->GetBinContent(b);
    base_lo /= edge;
    base_hi /= edge;
    const double x_lo = hist->GetBinCenter(b_lo + edge/2);
    const double x_hi = hist->GetBinCenter(b_hi - edge/2);
    const double base_slope = (x_hi > x_lo) ? (base_hi - base_lo)/(x_hi - x_lo) : 0.0;
    const double base_const = base_lo - base_slope*x_lo;

    // The baseline under a given bin, as seeded - what a peak's height is
    // measured above while looking for it.
    auto baseline_at = [&](int b) { return base_const + base_slope*hist->GetBinCenter(b); };

    // The tallest bin above that baseline, ignoring the bins already claimed
    // by a peak found earlier (excluded_bin/excluded_half, in bins; 0 = none).
    auto find_peak_bin = [&](int excluded_bin, int excluded_half) -> int
    {
        int    best_bin = 0;
        double best     = 0.0;
        for (int b = b_lo; b <= b_hi; ++b)
        {
            if (excluded_bin > 0 && std::abs(b - excluded_bin) <= excluded_half) continue;
            const double height = hist->GetBinContent(b) - baseline_at(b);
            if (height > best) { best = height; best_bin = b; }
        }
        return best_bin;
    };

    // Half-width at half maximum of the structure around a bin, walked out
    // from it until the counts fall below half its height - a width measured
    // off the spectrum rather than guessed from the window, which matters
    // because the window is usually much wider than the peak in it.
    auto sigma_seed = [&](int peak_bin) -> double
    {
        const double height = hist->GetBinContent(peak_bin) - baseline_at(peak_bin);
        if (height <= 0.0) return hist->GetBinWidth(1)*3.0;
        int left = peak_bin, right = peak_bin;
        while (left  > b_lo && hist->GetBinContent(left)  - baseline_at(left)  > 0.5*height) --left;
        while (right < b_hi && hist->GetBinContent(right) - baseline_at(right) > 0.5*height) ++right;
        const double fwhm = (right - left)*hist->GetBinWidth(1);
        const double sigma = fwhm/FWHM_TO_SIGMA;
        // Never zero (a one-bin spike would give one), never wider than the
        // window itself.
        return std::min(std::max(sigma, hist->GetBinWidth(1)), (hi - lo)/2.0);
    };

    const int peak1_bin = find_peak_bin(0, 0);
    if (peak1_bin == 0)
    {
        cout << "\033[33m" << "Note: no peak above the baseline in "
             << min_mev << "-" << max_mev << " MeV for " << who
             << " - nothing to fit there." << "\033[0m" << endl;
        return false;
    }
    const double sigma1 = sigma_seed(peak1_bin);

    // The second peak, when asked for: the tallest bin left once the first
    // peak's own core is out of the way, so a doublet's smaller member is
    // found rather than the big one's summit again.
    //
    // 1.5 sigma of exclusion. Wider (3 sigma was the first try) reaches past
    // the partner of any pair that is close for its resolution and seeds the
    // second Gaussian on whatever bump is left at the far end of the window -
    // on a 7%-resolution pair 38 keV apart it seeded 742 keV for a peak at
    // 700. Narrower lands on the first peak's own flank instead: at 1 sigma a
    // cleanly resolved pair seeded both Gaussians on the same line.
    int    peak2_bin = 0;
    double sigma2    = sigma1;
    if (two_peaks)
    {
        peak2_bin = find_peak_bin(peak1_bin, (int)(1.5*sigma1/hist->GetBinWidth(1)) + 1);
        if (peak2_bin == 0)
        {
            cout << "\033[33m" << "Note: only one peak found in "
                 << min_mev << "-" << max_mev << " MeV for " << who
                 << " - fitting a single peak there." << "\033[0m" << endl;
            two_peaks = false;
        }
        else
        {
            sigma2 = sigma_seed(peak2_bin);
        }
    }

    const int n_peaks   = two_peaks ? 2 : 1;
    const int base_par  = 3*n_peaks;             // where the baseline's parameters start

    TString formula = "gaus(0)";
    if (two_peaks)     formula += "+gaus(3)";
    formula += TString::Format(quad_baseline ? "+pol2(%d)" : "+pol1(%d)", base_par);

    // Named after the spectrum it belongs to: several fits live on one canvas
    // when several detectors are plotted, and a shared name has ROOT replace
    // the previous function - the same reason spec2gauss() names its output
    // after its input.
    const TString fit_name = TString::Format("peakfit_%s", hist->GetName());
    TF1* fit = new TF1(fit_name, formula, lo, hi);
    fit->SetParameter(0, hist->GetBinContent(peak1_bin) - baseline_at(peak1_bin));
    fit->SetParameter(1, hist->GetBinCenter(peak1_bin));
    fit->SetParameter(2, sigma1);
    if (two_peaks)
    {
        fit->SetParameter(3, hist->GetBinContent(peak2_bin) - baseline_at(peak2_bin));
        fit->SetParameter(4, hist->GetBinCenter(peak2_bin));
        fit->SetParameter(5, sigma2);
    }
    fit->SetParameter(base_par,     base_const);
    fit->SetParameter(base_par + 1, base_slope);
    if (quad_baseline) fit->SetParameter(base_par + 2, 0.0);

    // NO parameter limits, deliberately. Minuit does not enforce a limit by
    // clipping: it reparametrises the variable through an arcsin, and that
    // transformation costs convergence. With limits on the amplitude, the
    // centroid and the width, this fit returned a NaI photopeak of known 7.00%
    // resolution as 3.4%, 4.2%, 4.6%, 6.4% or 7.9% depending only on where the
    // window edges were put, landing in a local minimum with a chi2/ndf up to
    // 8; with the same seeds and no limits it returns 6.9-7.0% in every one of
    // those windows, with a chi2/ndf of 1e-6. Fitting twice does not help - a
    // second pass from the bad minimum stays in it.
    //
    // What the limits were there to prevent - a Gaussian collapsing onto one
    // bin, or wandering off the window - is caught after the fit instead, by
    // the checks below. A test on the result costs the minimiser nothing,
    // where a constraint on the way in cost it the answer.

    // "Q" - the fit log goes nowhere near the terminal, which carries the
    // numbers below instead; "R" - over the window, not the whole spectrum.
    //
    // "N" - ROOT neither keeps nor draws the fitted function, because it does
    // not keep the one it is given: TH1::Fit attaches a COPY of it to the
    // histogram and paints that. So the pad was carrying a second curve nobody
    // here had styled - ROOT's default red, over the same window as ours - and
    // every SetLineColor() below landed on the object that was never drawn.
    // With "N" there is one function, this one, drawn by the line at the end
    // of this block in the colour it was given.
    //
    // A plain chi-squared fit with sqrt(N) errors. The broadened spectrum's
    // bins are sums of Gaussian-weighted counts rather than independent Poisson
    // draws, so those errors are approximate and the chi2/ndf below is
    // indicative - the centroid and width, which is what this is for, do not
    // depend on that.
    // "S" returns the result object, whose IsValid() is read below. Neither it
    // nor the plain status code can be a gate on its own: a fit that collapsed
    // onto a one-bin spike comes back valid with status 0, and an exact fit of
    // a smooth curve comes back INVALID because a near-zero chi-squared leaves
    // HESSE nothing to invert - which is the ordinary case here, the broadened
    // spectrum being a smoothed one. So the numbers are judged below by where
    // the parameters landed, and IsValid() only qualifies the uncertainties.
    TFitResultPtr result = hist->Fit(fit, "QRNS");
    if (fit->GetNDF() <= 0)
    {
        cout << "\033[33m" << "Note: the peak fit for " << who << " in "
             << min_mev << "-" << max_mev << " MeV had no degrees of freedom left "
             << "- widen the window." << "\033[0m" << endl;
        return false;
    }

    // What the fit came back with has to look like a peak in this window
    // before it is quoted as one. Unconstrained, a fit that finds nothing to
    // fit can return a Gaussian narrower than a bin (a spike through one
    // point), one wider than the window (the baseline fitted twice), a
    // centroid outside the range it was given, or a negative amplitude - none
    // of which is a measurement, and all of which Minuit is happy to call
    // converged.
    for (int p = 0; p < n_peaks; ++p)
    {
        const double amp   = fit->GetParameter(3*p);
        const double mean  = fit->GetParameter(3*p + 1);
        const double sigma = std::fabs(fit->GetParameter(3*p + 2));

        const char* wrong = nullptr;
        if (amp <= 0.0)                       wrong = "no peak above the baseline";
        else if (sigma < hist->GetBinWidth(1)) wrong = "a peak narrower than one bin";
        else if (sigma > (hi - lo)/2.0)        wrong = "a peak wider than the window";
        else if (mean < lo || mean > hi)       wrong = "a peak outside the window";
        if (wrong)
        {
            cout << "\033[33m" << "Note: the peak fit for " << who << " in "
                 << min_mev << "-" << max_mev << " MeV came back with " << wrong
                 << " - no numbers from it. Check that the window is around the "
                 << "peak you meant" << (two_peaks ? ", and that there really are two." : ".")
                 << "\033[0m" << endl;
            return false;
        }
    }

    // The fit landed somewhere, but the errors on it may be worthless: said
    // once, here, rather than left for the reader to infer from a suspiciously
    // round uncertainty. On a smooth curve this is routine and harmless; on a
    // pair of peaks too close to separate it comes with a chi2/ndf in the
    // hundreds below, which is the real warning.
    const bool errors_reliable = (result.Get() != nullptr) && result->IsValid();

    // Drawn in violet, solid and a little heavier than the spectra: no
    // detector curve uses it and neither does the summed one (red), so the fit
    // cannot be mistaken for one more spectrum.
    fit->SetLineColor(kViolet + 1);
    fit->SetLineWidth(2);
    fit->SetNpx(500);
    // Owned by the pad, so deleting the canvas at the top of the next plot
    // frees it - the same arrangement the caption and the legend have.
    fit->SetBit(kCanDelete);
    fit->Draw("SAME");

    // The baseline alone, dashed, under the fitted curve: it is the part of
    // the model that is NOT the peak, and the peak counts quoted below are the
    // area between the two. Drawn, it can be checked by eye - a baseline that
    // clearly does not follow the continuum at the window's ends is why a
    // count came out wrong, and no number in the panel would show that.
    //
    // Its parameters are the fitted ones, read straight out of the fit, so the
    // dashed line is the fit's own baseline and not a re-estimate of it.
    TF1* base = new TF1(TString::Format("peakfitbase_%s", hist->GetName()),
                        quad_baseline ? "pol2" : "pol1", lo, hi);
    for (int i = 0; i < (quad_baseline ? 3 : 2); ++i)
        base->SetParameter(i, fit->GetParameter(base_par + i));
    // Same violet as the curve it belongs to, dashed - one fit, two lines,
    // rather than a second colour to account for on a canvas that already
    // gives every detector one.
    base->SetLineColor(kViolet + 1);
    base->SetLineStyle(2);
    base->SetLineWidth(2);
    base->SetNpx(500);
    base->SetBit(kCanDelete);
    base->Draw("SAME");

    const double ndf  = (fit->GetNDF() > 0) ? fit->GetNDF() : 1;
    const double chi2 = fit->GetChisquare()/ndf;
    const double bin_width = hist->GetBinWidth(1); // MeV per bin; the area below is in counts*MeV

    std::vector<PeakFitResult> found;
    for (int p = 0; p < n_peaks; ++p)
    {
        const double amp       = fit->GetParameter(3*p);
        const double amp_err   = fit->GetParError(3*p);
        const double mean      = fit->GetParameter(3*p + 1);
        const double mean_err  = fit->GetParError(3*p + 1);
        const double sigma     = std::fabs(fit->GetParameter(3*p + 2));
        const double sigma_err = fit->GetParError(3*p + 2);

        PeakFitResult r;
        r.det_index        = det_index;
        r.centroid_mev     = mean;
        r.centroid_err_mev = mean_err;
        r.fwhm_mev         = FWHM_TO_SIGMA*sigma;
        r.fwhm_err_mev     = FWHM_TO_SIGMA*sigma_err;
        r.resolution_pct   = (r.centroid_mev > 0.0) ? 100.0*r.fwhm_mev/r.centroid_mev : 0.0;
        // Counts in the peak and not in the baseline under it: the Gaussian's
        // own area, divided by the bin width because the fit integrates over
        // energy while the histogram counts per bin.
        r.counts           = amp*sigma*TMath::Sqrt(TMath::TwoPi())/bin_width;
        // Amplitude and width are correlated in a Gaussian fit, so this is the
        // uncorrelated combination and therefore a lower limit on the error -
        // quoted as an indication of the counting precision, not as a
        // covariance-grade uncertainty.
        r.counts_err       = (amp > 0.0 && sigma > 0.0)
                           ? r.counts*TMath::Sqrt(TMath::Power(amp_err/amp, 2)
                                                + TMath::Power(sigma_err/sigma, 2))
                           : 0.0;
        r.chi2_per_ndf     = chi2;
        found.push_back(r);
    }
    // In energy order, so a doublet reads left to right as it does on the plot
    // - which of the two Gaussians the fitter happened to call the first is an
    // implementation detail of the seeding above.
    std::sort(found.begin(), found.end(),
              [](const PeakFitResult& a, const PeakFitResult& b)
              { return a.centroid_mev < b.centroid_mev; });

    cout << "Peak fit on " << who << ", " << min_mev << "-" << max_mev << " MeV ("
         << (quad_baseline ? "quadratic" : "linear") << " baseline, chi2/ndf "
         << TString::Format("%.3g", chi2) << "):" << endl;
    if (!errors_reliable)
        cout << "\033[33m" << "  (the fit's error matrix is not reliable - the "
             << "uncertainties below are indicative only)" << "\033[0m" << endl;
    // A chi-squared this far from 1 is the model failing to describe the
    // window, and with two peaks it usually means they are closer together
    // than they can be separated.
    if (chi2 > 20.0)
        cout << "\033[33m" << "  (chi2/ndf is far from 1 - the fitted curve does "
             << "not describe this window well"
             << (two_peaks ? "; two peaks less than about one FWHM apart cannot be "
                             "separated, so try a single peak.)"
                           : "; check the window and the baseline.)")
             << "\033[0m" << endl;
    for (const PeakFitResult& r : found)
    {
        cout << "  centroid " << TString::Format("%.4f +- %.4f MeV", r.centroid_mev, r.centroid_err_mev)
             << ", FWHM "     << TString::Format("%.4f +- %.4f MeV", r.fwhm_mev, r.fwhm_err_mev)
             << ", resolution " << TString::Format("%.2f %%", r.resolution_pct)
             << ", counts "   << TString::Format("%.4g +- %.2g", r.counts, r.counts_err) << endl;
        last_peak_fits.push_back(r);
    }
    return true;
}
