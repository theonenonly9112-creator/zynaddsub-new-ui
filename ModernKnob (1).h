// ModernKnob.h - flat, modern rotary knob for ZynAddSubFX (FLTK 1.3 / NTK)
//
// Look:   dark body, darker "socket", neon green value arc (starts bottom-left and sweeps
//         clockwise to bottom-right), white pointer.
// Input:  drag up = increase, drag down = decrease (Shift / Ctrl = fine control),
//         mouse wheel, double-click = reset to the default value.
//         (identical to the stock dial, because the behaviour is inherited.)
//
// IMPORTANT - why this derives from Fl_Osc_Dial instead of Fl_Widget:
//   In ZynAddSubFX the engine connection (init("Pvolume"), oscWrite() -> transmitMsg,
//   MIDI-learn, reset_value, tooltip, rebase, integer/rounding behaviour) lives in
//   Fl_Osc_Dial.  A plain Fl_Widget knob would draw fine but never talk to the audio
//   engine.  ModernKnob therefore keeps ALL of that and only replaces draw().
//
// Use in a .fl file:   class ModernKnob      (instead of  class Fl_Osc_Dial)
// Use in C++:          ModernKnob *k = new ModernKnob(x, y, 48, 48, "CUTOFF");
//                      k->init("Pfreq");   // same as Fl_Osc_Dial
#ifndef MODERN_KNOB_H
#define MODERN_KNOB_H

#include "Fl_Osc_Dial.H"

class ModernKnob : public Fl_Osc_Dial
{
public:
    ModernKnob(int x, int y, int w, int h, const char *label = 0);

    // convenience names from the original standalone ModernKnob
    void   range(double minimum_, double maximum_) { bounds(minimum_, maximum_); }
    void   default_value(double v) { reset_value = (float)v; }
    double default_value() const   { return reset_value; }

protected:
    void draw();
};

#endif
