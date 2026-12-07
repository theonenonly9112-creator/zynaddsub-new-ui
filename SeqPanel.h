#pragma once
// SeqPanel.h - ZYNNM XT SEQUENCE tab > SEQUENCER sub-tab
// Helm GraphicalStepSequencer & StepSequencerSection math (zero JUCE/mopo) + Eclipsis 32-step grid
// + Black-key row shading, Scale row highlighting (Major/Minor/Dorian/Arabic/Kumoi), and .seq pattern Save/Load

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Menu_Item.H>
#include <FL/fl_draw.H>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "Fl_Osc_Pane.H"
#include "Fl_Osc_Widget.H"
#include "Fl_Osc_Check.H"
#include "Fl_Osc_Choice.H"
#include "Fl_Osc_Counter.H"
#include "Fl_Osc_Slider.H"

// Constants from Helm step_sequencer_section.cpp
#define SEQ_CONTROL_SECTION_WIDTH 45
#define SEQ_TEXT_HEIGHT           16
#define SEQ_TEXT_WIDTH            42
#define SEQ_SLIDER_WIDTH          36

class SeqGridWidget : public Fl_Widget, public Fl_Osc_Widget
{
public:
    int semi[32];
    int oct[32];
    int gate[32];
    int num_steps_;
    int scale_;        // 0=Default(Piano), 1=Major, 2=Minor, 3=Dorian, 4=Arabic, 5=Kumoi
    int last_step_;
    int highlighted_step_;
    int last_edit_x_;
    int last_edit_y_;
    int dragZone_;     // 0=semi, 1=oct, 2=gate
    bool show_feedback_;

    SeqGridWidget(int X, int Y, int W, int H)
        : Fl_Widget(X, Y, W, H), Fl_Osc_Widget(this),
          num_steps_(16), scale_(0), last_step_(-1), highlighted_step_(-1),
          last_edit_x_(0), last_edit_y_(0), dragZone_(-1), show_feedback_(true)
    {
        for(int i = 0; i < 32; ++i) {
            semi[i] = 0;
            oct[i]  = 0;
            gate[i] = (i % 2 == 0) ? 100 : 80;
        }
        Fl::add_timeout(0.05, timer_cb, this);
    }

    ~SeqGridWidget() override
    {
        Fl::remove_timeout(timer_cb, this);
    }

    void initPorts()
    {
        oscRegister("Pseq_steps");
        oscRegister("Pseq_cur_step");
        oscRegister("Pseq_scale");
        char p[48];
        for(int i = 0; i < 32; ++i) {
            std::snprintf(p, sizeof(p), "Pseq_semi%d", i); oscRegister(p);
            std::snprintf(p, sizeof(p), "Pseq_oct%d", i);  oscRegister(p);
            std::snprintf(p, sizeof(p), "Pseq_gate%d", i); oscRegister(p);
        }
    }

    static bool isBlackKey(int semiVal)
    {
        int pc = ((semiVal % 12) + 12) % 12;
        return (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10);
    }

    static bool isInScale(int scaleIdx, int semiVal)
    {
        if(scaleIdx <= 0) return false;
        int pc = ((semiVal % 12) + 12) % 12;
        static const unsigned short kMasks[6] = {
            0x0FFF, // 0: Default (unused here)
            0x0AB5, // 1: C Major  {0,2,4,5,7,9,11} -> bits 0,2,4,5,7,9,11
            0x05AD, // 2: C Minor  {0,2,3,5,7,8,10} -> bits 0,2,3,5,7,8,10
            0x06AD, // 3: C Dorian {0,2,3,5,7,9,10} -> bits 0,2,3,5,7,9,10
            0x09B3, // 4: C Arabic {0,1,4,5,7,8,11} -> bits 0,1,4,5,7,8,11
            0x028D  // 5: C Kumoi  {0,2,3,7,9}      -> bits 0,2,3,7,9
        };
        if(scaleIdx >= 6) return false;
        return ((kMasks[scaleIdx] >> pc) & 1) != 0;
    }

    void showRealtimeFeedback(bool show_feedback = true)
    {
        show_feedback_ = show_feedback;
        if(!show_feedback_) {
            last_step_ = -1;
            redraw();
        }
    }

    // Helm GraphicalStepSequencer::getHoveredStep math
    int getHoveredStep(int mx) const
    {
        const int W = w() > 0 ? w() : 1;
        int s = ((mx - x()) * 32) / W;
        if(s < 0) s = 0;
        if(s > 31) s = 31;
        return s;
    }

    // Helm GraphicalStepSequencer::updateHover math
    void updateHover(int step_index)
    {
        if(highlighted_step_ != step_index) {
            highlighted_step_ = step_index;
            redraw();
        }
    }

    void setSemi(int s, int v)
    {
        if(s < 0 || s >= 32) return;
        if(v < -12) v = -12;
        if(v > 12)  v = 12;
        semi[s] = v;
        char p[48];
        std::snprintf(p, sizeof(p), "Pseq_semi%d", s);
        oscWrite(p, "i", v);
        redraw();
    }

    void setOct(int s, int v)
    {
        if(s < 0 || s >= 32) return;
        if(v < -2) v = -2;
        if(v > 2)  v = 2;
        oct[s] = v;
        char p[48];
        std::snprintf(p, sizeof(p), "Pseq_oct%d", s);
        oscWrite(p, "i", v);
        redraw();
    }

    void setGate(int s, int v)
    {
        if(s < 0 || s >= 32) return;
        if(v < 0)   v = 0;
        if(v > 100) v = 100;
        gate[s] = v;
        char p[48];
        std::snprintf(p, sizeof(p), "Pseq_gate%d", s);
        oscWrite(p, "i", v);
        redraw();
    }

    void OSC_value(int v, const char *name) override
    {
        if(!name) return;
        if(std::strstr(name, "Pseq_cur_step")) {
            if(v != last_step_) {
                last_step_ = v;
                redraw();
            }
            return;
        }
        if(std::strstr(name, "Pseq_scale")) {
            scale_ = (v < 0) ? 0 : ((v > 5) ? 5 : v);
            redraw();
            return;
        }
        if(const char *p = std::strstr(name, "Pseq_semi")) {
            int idx = std::atoi(p + 9);
            if(idx >= 0 && idx < 32) { semi[idx] = v; redraw(); }
            return;
        }
        if(const char *p = std::strstr(name, "Pseq_oct")) {
            int idx = std::atoi(p + 8);
            if(idx >= 0 && idx < 32) { oct[idx] = v; redraw(); }
            return;
        }
        if(const char *p = std::strstr(name, "Pseq_gate")) {
            int idx = std::atoi(p + 9);
            if(idx >= 0 && idx < 32) { gate[idx] = v; redraw(); }
            return;
        }
        if(std::strstr(name, "Pseq_steps")) {
            if(v < 1) v = 1;
            if(v > 32) v = 32;
            num_steps_ = v;
            redraw();
        }
    }

    void update() override
    {
        if(!osc) return;
        oscWrite("Pseq_steps", "");
        oscWrite("Pseq_cur_step", "");
        oscWrite("Pseq_scale", "");
        char p[48];
        for(int i = 0; i < 32; ++i) {
            std::snprintf(p, sizeof(p), "Pseq_semi%d", i); oscWrite(p, "");
            std::snprintf(p, sizeof(p), "Pseq_oct%d", i);  oscWrite(p, "");
            std::snprintf(p, sizeof(p), "Pseq_gate%d", i); oscWrite(p, "");
        }
    }

    // Helm GraphicalStepSequencer::changeStep + zero-snap math
    void changeStepAt(int s, int ry, bool isPush)
    {
        const int bodyH = h() - 18;
        const int semiH = (bodyH * 55) / 100;
        const int octH  = (bodyH * 14) / 100;
        const int gateY = y() + semiH + octH;
        const int gateH = bodyH - semiH - octH;

        if(dragZone_ == 0) {
            double frac = 1.0 - (double)(ry - y()) / (double)(semiH > 1 ? semiH : 1);
            double raw = frac * 24.0 - 12.0;
            // Helm snapToValue(true, 0.0)
            if(std::fabs(raw) < 0.35) raw = 0.0;
            int val = (int)(raw >= 0.0 ? raw + 0.5 : raw - 0.5);
            setSemi(s, val);
        } else if(dragZone_ == 1) {
            if(isPush) {
                int next = oct[s] + (Fl::event_button() == FL_RIGHT_MOUSE ? -1 : 1);
                if(next > 2) next = -2;
                if(next < -2) next = 2;
                setOct(s, next);
            }
        } else if(dragZone_ == 2) {
            double frac = 1.0 - (double)(ry - gateY) / (double)(gateH > 1 ? gateH : 1);
            int val = (int)(frac * 100.0 + 0.5);
            setGate(s, val);
        }
    }

    int handle(int ev) override
    {
        const int bodyH = h() - 18;
        const int semiH = (bodyH * 55) / 100;
        const int octH  = (bodyH * 14) / 100;
        const int gateY = y() + semiH + octH;

        if(ev == FL_MOVE) {
            updateHover(getHoveredStep(Fl::event_x()));
            return 1;
        }
        if(ev == FL_LEAVE) {
            updateHover(-1);
            return 1;
        }
        if(ev == FL_PUSH) {
            int ex = Fl::event_x();
            int ey = Fl::event_y();
            if(ey < y() + semiH) dragZone_ = 0;
            else if(ey < gateY)  dragZone_ = 1;
            else                 dragZone_ = 2;

            int s = getHoveredStep(ex);
            updateHover(s);
            changeStepAt(s, ey, true);
            last_edit_x_ = ex;
            last_edit_y_ = ey;
            return 1;
        }
        if(ev == FL_DRAG) {
            int ex = Fl::event_x();
            int ey = Fl::event_y();
            int from_step = getHoveredStep(last_edit_x_);
            int to_step   = getHoveredStep(ex);
            int dir  = (to_step >= from_step) ? 1 : -1;
            int span = (to_step - from_step) * dir;
            for(int i = 0; i <= span; ++i) {
                int s = from_step + i * dir;
                double t = (span > 0) ? (double)i / (double)span : 1.0;
                int interp_y = (int)(last_edit_y_ + t * (double)(ey - last_edit_y_) + 0.5);
                changeStepAt(s, interp_y, false);
            }
            updateHover(to_step);
            last_edit_x_ = ex;
            last_edit_y_ = ey;
            return 1;
        }
        return Fl_Widget::handle(ev);
    }

    void draw() override
    {
        const int X = x(), Y = y(), W = w(), H = h();
        const int footerH = 18;
        const int bodyH   = H - footerH;
        const int semiH   = (bodyH * 55) / 100;
        const int octH    = (bodyH * 14) / 100;
        const int gateY   = Y + semiH + octH;
        const int gateH   = bodyH - semiH - octH;

        fl_color(fl_rgb_color(10, 20, 28));
        fl_rectf(X, Y, W, H);

        for(int s = 0; s < 32; ++s) {
            const int sx = X + (s * W) / 32;
            const int sw = X + ((s + 1) * W) / 32 - sx;
            const bool active  = (s < num_steps_);
            const bool hovered = (s == highlighted_step_);
            const bool playing = show_feedback_ && (s == last_step_);

            if(playing)
                fl_color(fl_rgb_color(24, 84, 92));
            else if(hovered)
                fl_color(active ? fl_rgb_color(20, 68, 78) : fl_rgb_color(16, 32, 44));
            else
                fl_color(active ? fl_rgb_color(16, 52, 62) : fl_rgb_color(12, 24, 34));
            fl_rectf(sx, Y, sw - 1, bodyH);

            // 25 semitone rows (+12 down to -12): black-key default shade + scale row highlight
            for(int rowIdx = 0; rowIdx < 25; ++rowIdx) {
                const int rowSemi = 12 - rowIdx;
                const int ry0 = Y + (rowIdx * semiH) / 25;
                const int ry1 = Y + ((rowIdx + 1) * semiH) / 25;
                const bool blk = isBlackKey(rowSemi);
                const bool inSc = isInScale(scale_, rowSemi);

                if(inSc) {
                    if(blk)
                        fl_color(active ? fl_rgb_color(18, 86, 98) : fl_rgb_color(14, 48, 58));
                    else
                        fl_color(active ? fl_rgb_color(26, 108, 118) : fl_rgb_color(18, 56, 66));
                    fl_rectf(sx, ry0, sw - 1, ry1 - ry0);
                } else if(blk) {
                    // Default distinct shade for black-key rows
                    fl_color(active ? fl_rgb_color(10, 32, 44) : fl_rgb_color(8, 18, 28));
                    fl_rectf(sx, ry0, sw - 1, ry1 - ry0);
                }
            }

            // Zero-line reference in semitone grid
            const int zeroY = Y + (12 * semiH) / 25;
            fl_color(fl_rgb_color(44, 96, 108));
            fl_line(sx, zeroY, sx + sw - 1, zeroY);

            // Semitone cell (25 rows: +12 down to -12)
            const int rowH = semiH / 25;
            const int rowIdx = 12 - semi[s];
            const int cy = Y + (rowIdx * semiH) / 25;
            fl_color(active ? fl_rgb_color(0, 185, 165) : fl_rgb_color(24, 60, 68));
            fl_rectf(sx + 1, cy, sw - 3, rowH > 10 ? rowH : 10);

            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d", semi[s]);
            fl_font(FL_HELVETICA_BOLD, 9);
            fl_color(active ? fl_rgb_color(240, 255, 250) : fl_rgb_color(90, 120, 130));
            fl_draw(buf, sx + 1, cy, sw - 3, rowH > 10 ? rowH : 10, FL_ALIGN_CENTER);

            // Octave lane
            fl_color(fl_rgb_color(24, 42, 54));
            fl_line(sx, Y + semiH, sx + sw - 1, Y + semiH);
            std::snprintf(buf, sizeof(buf), "%+d", oct[s]);
            if(oct[s] == 0) std::strcpy(buf, "0");
            fl_color(active ? fl_rgb_color(120, 230, 220) : fl_rgb_color(60, 85, 95));
            fl_draw(buf, sx, Y + semiH, sw - 1, octH, FL_ALIGN_CENTER);

            // Gate / Dynamics bar
            fl_color(fl_rgb_color(24, 42, 54));
            fl_line(sx, gateY, sx + sw - 1, gateY);
            const int gh = (gate[s] * (gateH - 14)) / 100;
            if(gh > 0) {
                fl_color(active ? fl_rgb_color(0, 215, 115) : fl_rgb_color(20, 75, 55));
                fl_rectf(sx + 2, gateY + gateH - gh, sw - 5, gh);
            }
            std::snprintf(buf, sizeof(buf), "%d", gate[s]);
            fl_font(FL_HELVETICA, 8);
            fl_color(active ? fl_rgb_color(200, 255, 220) : fl_rgb_color(70, 95, 105));
            fl_draw(buf, sx, gateY + 1, sw - 1, 12, FL_ALIGN_CENTER);

            // Step number footer
            std::snprintf(buf, sizeof(buf), "%d", s + 1);
            fl_font(FL_HELVETICA_BOLD, 9);
            fl_color(playing ? fl_rgb_color(0, 255, 140) : (active ? fl_rgb_color(210, 240, 235) : fl_rgb_color(70, 90, 100)));
            fl_draw(buf, sx, Y + bodyH, sw - 1, footerH, FL_ALIGN_CENTER);
        }
    }

private:
    static void timer_cb(void *d)
    {
        SeqGridWidget *g = static_cast<SeqGridWidget*>(d);
        if(g->show_feedback_ && g->visible_r() && g->osc)
            g->oscWrite("Pseq_cur_step", "");
        Fl::repeat_timeout(0.05, timer_cb, d);
    }
};

class SeqPanel : public Fl_Osc_Group
{
public:
    SeqGridWidget *grid;
    Fl_Osc_Choice *scaleChoice;
    Fl_Osc_Counter *stepsCounter;
    Fl_Osc_Choice *rateChoice;
    Fl_Osc_Choice *syncChoice;
    Fl_Osc_Choice *retrigChoice;
    Fl_Osc_Slider *freqSlider;
    Fl_Osc_Slider *slideSlider;

    SeqPanel(int X, int Y, int W, int H, Fl_Osc_Interface *osc_)
        : Fl_Osc_Group(X, Y, W, H)
    {
        osc  = osc_;
        base = "/";
        box(FL_FLAT_BOX);
        color(fl_rgb_color(16, 24, 32));

        const int pad  = 8;
        const int sideW = 228;
        const int gridW = W - sideW - 3 * pad;
        const int gridH = H - 2 * pad;

        grid = new SeqGridWidget(X + pad, Y + pad, gridW, gridH);
        grid->initPorts();

        const int sx = X + pad + gridW + pad;
        int sy = Y + pad;

        Fl_Box *hdr = new Fl_Box(sx, sy, sideW, 18, "GLOBAL SETUP");
        hdr->box(FL_NO_BOX);
        hdr->labelfont(FL_HELVETICA_BOLD);
        hdr->labelsize(11);
        hdr->labelcolor(fl_rgb_color(0, 215, 120));
        hdr->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
        sy += 20;

        Fl_Osc_Check *en = new Fl_Osc_Check(sx, sy, 110, 22, "Sequencer On");
        en->labelsize(11);
        en->init("Pseq_enabled");

        static const Fl_Menu_Item syncs[] = {
            {"Tempo"}, {"Free Hz"}, {0}
        };
        syncChoice = new Fl_Osc_Choice(sx + 114, sy, sideW - 114, 22);
        syncChoice->textsize(11);
        syncChoice->menu(syncs);
        syncChoice->init("Pseq_sync", 0);
        sy += 26;

        static const Fl_Menu_Item rates[] = {
            {"1/1"}, {"1/2"}, {"1/4"}, {"1/4T"}, {"1/8"}, {"1/8T"},
            {"1/16"}, {"1/16T"}, {"1/32"}, {"1/64"}, {0}
        };
        rateChoice = new Fl_Osc_Choice(sx + 48, sy, 82, 22, "Rate");
        rateChoice->align(FL_ALIGN_LEFT);
        rateChoice->labelsize(11);
        rateChoice->textsize(11);
        rateChoice->menu(rates);
        rateChoice->init("Pseq_rate", 0);

        stepsCounter = new Fl_Osc_Counter(sx + 168, sy, sideW - 168, 22, "Steps");
        stepsCounter->align(FL_ALIGN_LEFT);
        stepsCounter->labelsize(11);
        stepsCounter->textsize(11);
        stepsCounter->bounds(1, 32);
        stepsCounter->step(1);
        stepsCounter->lstep(4);
        stepsCounter->value(16);
        stepsCounter->init("Pseq_steps", 'i', 0);
        stepsCounter->callback(steps_cb, this);
        sy += 26;

        static const Fl_Menu_Item retrigs[] = {
            {"Off"}, {"Note On"}, {"Loop"}, {0}
        };
        retrigChoice = new Fl_Osc_Choice(sx + 48, sy, 82, 22, "Retrig");
        retrigChoice->align(FL_ALIGN_LEFT);
        retrigChoice->labelsize(11);
        retrigChoice->textsize(11);
        retrigChoice->menu(retrigs);
        retrigChoice->init("Pseq_retrigger", 0);

        freqSlider = new Fl_Osc_Slider(sx + 168, sy + 2, sideW - 168, SEQ_TEXT_HEIGHT, "Hz");
        freqSlider->type(FL_HORIZONTAL);
        freqSlider->align(FL_ALIGN_LEFT);
        freqSlider->labelsize(11);
        freqSlider->bounds(1, 200);
        freqSlider->step(1);
        freqSlider->init("Pseq_freq", 'i');
        sy += 26;

        // SEMITONE section
        Fl_Box *sh = new Fl_Box(sx, sy, sideW, 16, "SEMITONE");
        sh->box(FL_NO_BOX);
        sh->labelfont(FL_HELVETICA_BOLD);
        sh->labelsize(11);
        sh->labelcolor(fl_rgb_color(0, 215, 120));
        sh->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
        sy += 18;

        static const Fl_Menu_Item scales[] = {
            {"Default (Piano)"}, {"C Major"}, {"C Minor"}, {"C Dorian"}, {"C Arabic"}, {"C Kumoi"}, {0}
        };
        scaleChoice = new Fl_Osc_Choice(sx + 48, sy, sideW - 48, 22, "Scale");
        scaleChoice->align(FL_ALIGN_LEFT);
        scaleChoice->labelsize(11);
        scaleChoice->textsize(11);
        scaleChoice->menu(scales);
        scaleChoice->init("Pseq_scale", 0);
        scaleChoice->callback(scale_cb, this);
        sy += 26;

        Fl_Button *rSemi = new Fl_Button(sx, sy, 76, 22, "Random");
        rSemi->labelsize(11);
        rSemi->callback(rand_semi_cb, this);
        Fl_Button *sL = new Fl_Button(sx + 80, sy, 32, 22, "<");
        sL->labelsize(11);
        sL->callback(shift_semi_l_cb, this);
        Fl_Button *sR = new Fl_Button(sx + 115, sy, 32, 22, ">");
        sR->labelsize(11);
        sR->callback(shift_semi_r_cb, this);
        Fl_Button *cSemi = new Fl_Button(sx + 151, sy, sideW - 151, 22, "Reset 0");
        cSemi->labelsize(11);
        cSemi->callback(clr_semi_cb, this);
        sy += 26;

        // OCTAVE section
        Fl_Box *oh = new Fl_Box(sx, sy, sideW, 16, "OCTAVE");
        oh->box(FL_NO_BOX);
        oh->labelfont(FL_HELVETICA_BOLD);
        oh->labelsize(11);
        oh->labelcolor(fl_rgb_color(0, 215, 120));
        oh->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
        sy += 18;

        Fl_Button *oL = new Fl_Button(sx, sy, 48, 22, "<");
        oL->labelsize(11);
        oL->callback(shift_oct_l_cb, this);
        Fl_Button *oR = new Fl_Button(sx + 52, sy, 48, 22, ">");
        oR->labelsize(11);
        oR->callback(shift_oct_r_cb, this);
        Fl_Button *cOct = new Fl_Button(sx + 104, sy, sideW - 104, 22, "Reset 0");
        cOct->labelsize(11);
        cOct->callback(clr_oct_cb, this);
        sy += 26;

        // GATE / DYNAMICS section
        Fl_Box *gh = new Fl_Box(sx, sy, sideW, 16, "GATE / DYNAMICS");
        gh->box(FL_NO_BOX);
        gh->labelfont(FL_HELVETICA_BOLD);
        gh->labelsize(11);
        gh->labelcolor(fl_rgb_color(0, 215, 120));
        gh->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
        sy += 18;

        Fl_Button *rGate = new Fl_Button(sx, sy, 110, 22, "Rand Gate");
        rGate->labelsize(11);
        rGate->callback(rand_gate_cb, this);
        Fl_Button *fGate = new Fl_Button(sx + 114, sy, sideW - 114, 22, "All 100%");
        fGate->labelsize(11);
        fGate->callback(full_gate_cb, this);
        sy += 26;

        slideSlider = new Fl_Osc_Slider(sx, sy, sideW, SEQ_TEXT_HEIGHT, "Slide");
        slideSlider->type(FL_HORIZONTAL);
        slideSlider->align(FL_ALIGN_BOTTOM_LEFT);
        slideSlider->labelsize(11);
        slideSlider->bounds(0, 127);
        slideSlider->step(1);
        slideSlider->init("Pseq_slide", 'i');
        sy += 34;

        // PATTERN FILE (.seq) section
        Fl_Box *fh = new Fl_Box(sx, sy, sideW, 16, "PATTERN FILE (.seq)");
        fh->box(FL_NO_BOX);
        fh->labelfont(FL_HELVETICA_BOLD);
        fh->labelsize(11);
        fh->labelcolor(fl_rgb_color(0, 215, 120));
        fh->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
        sy += 18;

        Fl_Button *saveSeq = new Fl_Button(sx, sy, 110, 22, "Save .seq");
        saveSeq->labelsize(11);
        saveSeq->callback(save_seq_cb, this);
        Fl_Button *loadSeq = new Fl_Button(sx + 114, sy, sideW - 114, 22, "Load .seq");
        loadSeq->labelsize(11);
        loadSeq->callback(load_seq_cb, this);

        end();
    }

private:
    static void steps_cb(Fl_Widget *w, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        Fl_Osc_Counter *c = static_cast<Fl_Osc_Counter*>(w);
        p->grid->num_steps_ = (int)c->value();
        p->grid->redraw();
    }
    static void scale_cb(Fl_Widget *w, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        Fl_Osc_Choice *c = static_cast<Fl_Osc_Choice*>(w);
        p->grid->scale_ = c->value();
        p->grid->redraw();
    }
    static void rand_semi_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        static const int major[7]  = {0, 2, 4, 5, 7, 9, 11};
        static const int minor[7]  = {0, 2, 3, 5, 7, 8, 10};
        static const int dorian[7] = {0, 2, 3, 5, 7, 9, 10};
        static const int arabic[7] = {0, 1, 4, 5, 7, 8, 11};
        static const int kumoi[5]  = {0, 2, 3, 7, 9};
        const int sc = p->grid->scale_;
        for(int i = 0; i < 32; ++i) {
            int note = 0;
            if(sc == 1)      note = major[std::rand() % 7];
            else if(sc == 2) note = minor[std::rand() % 7];
            else if(sc == 3) note = dorian[std::rand() % 7];
            else if(sc == 4) note = arabic[std::rand() % 7];
            else             note = kumoi[std::rand() % 5];
            p->grid->setSemi(i, note + (std::rand() % 2) * 12 - 12 * (std::rand() % 2));
        }
    }
    static void shift_semi_l_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        const int n = p->grid->num_steps_;
        if(n <= 1) return;
        int first = p->grid->semi[0];
        for(int i = 0; i < n - 1; ++i) p->grid->setSemi(i, p->grid->semi[i + 1]);
        p->grid->setSemi(n - 1, first);
    }
    static void shift_semi_r_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        const int n = p->grid->num_steps_;
        if(n <= 1) return;
        int last = p->grid->semi[n - 1];
        for(int i = n - 1; i > 0; --i) p->grid->setSemi(i, p->grid->semi[i - 1]);
        p->grid->setSemi(0, last);
    }
    static void clr_semi_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        for(int i = 0; i < 32; ++i) p->grid->setSemi(i, 0);
    }
    static void shift_oct_l_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        const int n = p->grid->num_steps_;
        if(n <= 1) return;
        int first = p->grid->oct[0];
        for(int i = 0; i < n - 1; ++i) p->grid->setOct(i, p->grid->oct[i + 1]);
        p->grid->setOct(n - 1, first);
    }
    static void shift_oct_r_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        const int n = p->grid->num_steps_;
        if(n <= 1) return;
        int last = p->grid->oct[n - 1];
        for(int i = n - 1; i > 0; --i) p->grid->setOct(i, p->grid->oct[i - 1]);
        p->grid->setOct(0, last);
    }
    static void clr_oct_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        for(int i = 0; i < 32; ++i) p->grid->setOct(i, 0);
    }
    static void rand_gate_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        for(int i = 0; i < 32; ++i) p->grid->setGate(i, (std::rand() % 5) * 25);
    }
    static void full_gate_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        for(int i = 0; i < 32; ++i) p->grid->setGate(i, 100);
    }
    static void save_seq_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        const char *fn = fl_file_chooser("Save Sequence Pattern (.seq)", "*.seq", "arp triangle.seq", 0);
        if(!fn || !*fn) return;
        std::string path(fn);
        if(path.size() < 4 || path.substr(path.size() - 4) != ".seq")
            path += ".seq";
        FILE *f = std::fopen(path.c_str(), "w");
        if(!f) return;
        std::fprintf(f, "ZYNSEQ 1\n");
        std::fprintf(f, "steps %d\n", p->grid->num_steps_);
        std::fprintf(f, "rate %d\n", p->rateChoice ? p->rateChoice->value() : 6);
        std::fprintf(f, "sync %d\n", p->syncChoice ? p->syncChoice->value() : 0);
        std::fprintf(f, "freq %d\n", p->freqSlider ? (int)p->freqSlider->value() : 40);
        std::fprintf(f, "retrigger %d\n", p->retrigChoice ? p->retrigChoice->value() : 1);
        std::fprintf(f, "slide %d\n", p->slideSlider ? (int)p->slideSlider->value() : 0);
        std::fprintf(f, "scale %d\n", p->grid->scale_);
        for(int i = 0; i < 32; ++i)
            std::fprintf(f, "%d %d %d\n", p->grid->semi[i], p->grid->oct[i], p->grid->gate[i]);
        std::fclose(f);
    }
    static void load_seq_cb(Fl_Widget *, void *d)
    {
        SeqPanel *p = static_cast<SeqPanel*>(d);
        const char *fn = fl_file_chooser("Load Sequence Pattern (.seq)", "*.seq", "", 0);
        if(!fn || !*fn) return;
        FILE *f = std::fopen(fn, "r");
        if(!f) return;
        char hdr[64] = {0};
        int ver = 0;
        if(std::fscanf(f, "%63s %d", hdr, &ver) == 2 && std::strcmp(hdr, "ZYNSEQ") == 0) {
            int st = 16, rt = 6, sy = 0, fq = 40, ret = 1, sl = 0, sc = 0;
            char key[64] = {0};
            int val = 0;
            for(int k = 0; k < 7; ++k) {
                if(std::fscanf(f, "%63s %d", key, &val) != 2) break;
                if(std::strcmp(key, "steps") == 0) st = val;
                else if(std::strcmp(key, "rate") == 0) rt = val;
                else if(std::strcmp(key, "sync") == 0) sy = val;
                else if(std::strcmp(key, "freq") == 0) fq = val;
                else if(std::strcmp(key, "retrigger") == 0) ret = val;
                else if(std::strcmp(key, "slide") == 0) sl = val;
                else if(std::strcmp(key, "scale") == 0) sc = val;
            }
            if(st < 1) st = 1;
            if(st > 32) st = 32;
            p->grid->num_steps_ = st;
            p->grid->scale_ = (sc < 0) ? 0 : ((sc > 5) ? 5 : sc);
            p->grid->oscWrite("Pseq_steps", "i", st);
            p->grid->oscWrite("Pseq_rate", "i", rt);
            p->grid->oscWrite("Pseq_sync", "i", sy);
            p->grid->oscWrite("Pseq_freq", "i", fq);
            p->grid->oscWrite("Pseq_retrigger", "i", ret);
            p->grid->oscWrite("Pseq_slide", "i", sl);
            p->grid->oscWrite("Pseq_scale", "i", p->grid->scale_);
            if(p->stepsCounter) p->stepsCounter->value(st);
            if(p->rateChoice)   p->rateChoice->value(rt);
            if(p->syncChoice)   p->syncChoice->value(sy);
            if(p->freqSlider)   p->freqSlider->value(fq);
            if(p->retrigChoice) p->retrigChoice->value(ret);
            if(p->slideSlider)  p->slideSlider->value(sl);
            if(p->scaleChoice)  p->scaleChoice->value(p->grid->scale_);

            for(int i = 0; i < 32; ++i) {
                int sm = 0, oc = 0, gt = 100;
                if(std::fscanf(f, "%d %d %d", &sm, &oc, &gt) == 3) {
                    p->grid->setSemi(i, sm);
                    p->grid->setOct(i, oc);
                    p->grid->setGate(i, gt);
                }
            }
            p->grid->redraw();
        }
        std::fclose(f);
    }
};
