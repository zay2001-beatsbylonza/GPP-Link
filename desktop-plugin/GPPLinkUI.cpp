// GPP Link Desktop: the screen. By BeatsbyLonza. MIT licence.
//
// Bounce your beat in MPC 3 (or Logic, Ableton, Studio One...) like normal, tap PICK FILE
// and choose it, then tap one of:
//   SEND TO GPP     -> Get Producers Paid (goes up to your store as a draft)
//   SEND TO FOLDER  -> your Beats folder, in From DAW
//   SEND TO MPC     -> an MPC that has GPP Link open (pick it with the arrows); it lands in From Computer
// It all goes through the GPP Link hub running on this computer.
// Drawn in a 720 x 450 design space and scaled to the window (it keeps its shape).

// sockets first: on Windows winsock2.h has to come before anything that pulls in windows.h
#include "DesktopLink.hpp"
#include "DistrhoUI.hpp"

#include <cmath>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;
using namespace gpplink;

static constexpr float W = 720.0f, H = 450.0f;

static const Color kBlack(0x0b, 0x0b, 0x0d), kCard(0x17, 0x17, 0x1b), kLine(0x2c, 0x2c, 0x33);
static const Color kYellow(0xff, 0xd2, 0x1f), kRed(0xe5, 0x1b, 0x23), kWhite(0xf4, 0xf4, 0xf4);
static const Color kGray(0x8a, 0x8d, 0x96), kGreen(0x2f, 0xd3, 0x6b);

struct Box {
    float x, y, w, h;
    bool hit(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// where things are (design space)
static const Box kPick   { 40, 128, 150, 52 };
static const Box kGpp    { 28, 218, 208, 112 };
static const Box kFolder { 256, 218, 208, 112 };
static const Box kMpc    { 484, 218, 208, 112 };
static const Box kPrev   { 484, 290, 44, 40 };
static const Box kNext   { 648, 290, 44, 40 };

class GPPLinkUI : public UI
{
public:
    GPPLinkUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT, true)
    {
        loadSharedResources();
        sans_ = findFont(NANOVG_DEJAVU_SANS_TTF);
        link_.start();
    }
    ~GPPLinkUI() override { link_.stop(); }

protected:
    void parameterChanged(uint32_t, float) override {}

    void stateChanged(const char* key, const char* value) override
    {
        if (std::strcmp(key, "file") == 0) { file_ = value ? value : ""; repaint(); }
    }

    void uiFileBrowserSelected(const char* filename) override
    {
        if (!filename || !*filename) return;
        file_ = filename;
        setState("file", filename);
        link_.say("Ready: " + baseName(file_));
        repaint();
    }

    void uiIdle() override
    {
        const LinkView v = link_.view();
        if (v.version != view_.version || std::fabs(v.progress - view_.progress) > 0.005f)
        {
            view_ = v;
            // keep the same MPC picked when the list changes
            if (!view_.mpcs.empty())
            {
                bool found = false;
                for (const std::string& m : view_.mpcs) found |= m == mpc_;
                if (!found) mpc_ = view_.mpcs[0];
            }
            repaint();
        }
    }

    void onNanoDisplay() override
    {
        const float s = std::fmin(getWidth() / W, getHeight() / H);
        beginPath(); rect(0, 0, getWidth(), getHeight()); fillColor(kBlack); fill();
        save();
        translate((getWidth() - W * s) / 2.0f, (getHeight() - H * s) / 2.0f);
        scale(s, s);
        fontFaceId(sans_);

        // title and sticker
        textAlign(ALIGN_LEFT | ALIGN_BASELINE);
        fontSize(36); fillColor(kYellow); text(28, 56, "GPP LINK", nullptr);
        fontSize(15); fillColor(kWhite); text(210, 55, "DESKTOP", nullptr);
        save();
        translate(612, 38); rotate(-0.06f);
        beginPath(); roundedRect(-72, -16, 144, 32, 6); fillColor(kRed); fill();
        fontSize(13); fillColor(kWhite); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); text(0, 1, "BEATS BY LONZA", nullptr);
        restore();

        // hub and GPP status
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fontSize(13);
        dot(34, 88, view_.hubOk ? kGreen : kRed);
        fillColor(view_.hubOk ? kWhite : kGray);
        text(46, 88, fit(view_.hubOk ? "Hub: " + (view_.hubName.empty() ? std::string("running") : view_.hubName)
                                     : std::string("Hub not running. Start GPP Link on this computer."), 330).c_str(), nullptr);
        if (view_.hubOk)
        {
            dot(394, 88, view_.gppConnected ? kGreen : kGray);
            fillColor(view_.gppConnected ? kWhite : kGray);
            text(406, 88, fit(view_.gppConnected ? "GPP: " + (view_.storeName.empty() ? std::string("connected") : view_.storeName)
                                                 : std::string("GPP: connect the app in the hub"), 290).c_str(), nullptr);
        }

        // the picked file
        card({ 28, 110, 664, 88 }, kCard, kLine);
        button(kPick, "PICK FILE", kYellow, kBlack, true);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        if (file_.empty())
        {
            fontSize(17); fillColor(kWhite); text(210, 144, "No file picked yet", nullptr);
            fontSize(13); fillColor(kGray); text(210, 168, "Bounce your beat like normal, then pick the file here.", nullptr);
        }
        else
        {
            fontSize(17); fillColor(kWhite); text(210, 144, fit(baseName(file_), 460).c_str(), nullptr);
            fontSize(12); fillColor(kGray); text(210, 168, fitLeft(file_, 460).c_str(), nullptr);
        }

        // the three sends
        const bool canSend = !file_.empty() && view_.hubOk && !view_.busy;
        sendCard(kGpp, "SEND TO", "GPP", "Get Producers Paid draft", canSend, true);
        sendCard(kFolder, "SEND TO", "FOLDER", "Beats / From DAW", canSend, false);
        sendCard(kMpc, "SEND TO", "MPC", "", canSend && !view_.mpcs.empty(), false);
        // MPC picker along the bottom of its card
        const bool many = view_.mpcs.size() > 1;
        arrow(kPrev, true, many);
        arrow(kNext, false, many);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(13);
        fillColor(view_.mpcs.empty() ? kGray : kYellow);
        text(kMpc.x + kMpc.w / 2, 310, fit(view_.mpcs.empty() ? "No MPC with GPP Link open" : mpc_, 116).c_str(), nullptr);

        // progress and what happened
        beginPath(); roundedRect(28, 350, 664, 8, 4); fillColor(kLine); fill();
        if (view_.busy)
        {
            beginPath(); roundedRect(28, 350, 664 * std::fmax(0.02f, std::fmin(1.0f, view_.progress)), 8, 4); fillColor(kYellow); fill();
        }
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE); fontSize(15);
        fillColor(view_.statusBad ? kRed : kWhite);
        text(28, 384, fit(view_.status, 664).c_str(), nullptr);

        fontSize(11); fillColor(kGray);
        text(28, 428, "Works with the GPP Link hub on this computer. Free on GitHub.", nullptr);
        textAlign(ALIGN_RIGHT | ALIGN_MIDDLE);
        text(692, 428, "v1.3", nullptr);
        restore();
    }

    bool onMouse(const MouseEvent& ev) override
    {
        if (!ev.press || ev.button != 1) return false;
        const float s = std::fmin(getWidth() / W, getHeight() / H);
        const float x = ((float)ev.pos.getX() - (getWidth() - W * s) / 2.0f) / s;
        const float y = ((float)ev.pos.getY() - (getHeight() - H * s) / 2.0f) / s;

        if (kPick.hit(x, y)) { pickFile(); return true; }
        if (kPrev.hit(x, y) || kNext.hit(x, y))
        {
            stepMpc(kNext.hit(x, y) ? 1 : -1);
            return true;
        }
        Dest d = kGpp.hit(x, y) ? Dest::Gpp : kFolder.hit(x, y) ? Dest::Folder : kMpc.hit(x, y) ? Dest::Mpc : Dest::None;
        if (d == Dest::None) return false;
        if (file_.empty()) link_.say("Tap PICK FILE first and choose your bounced beat.", true);
        else if (!view_.hubOk) link_.say("Start GPP Link on this computer, then try again.", true);
        else if (view_.busy) link_.say("One at a time: wait for this send to finish.", true);
        else if (d == Dest::Mpc && view_.mpcs.empty()) link_.say("Open GPP Link on your MPC (same Wi-Fi), then try again.", true);
        else link_.send(d, file_, mpc_);
        uiIdle();
        return true;
    }

private:
    DesktopLink link_;
    LinkView view_;
    std::string file_, mpc_;
    FontId sans_ = -1;

    void pickFile()
    {
        std::string dir;
        const size_t cut = file_.find_last_of("/\\");
        if (cut != std::string::npos) dir = file_.substr(0, cut);
        FileBrowserOptions opts;
        opts.title = "Pick your bounced beat";
        opts.startDir = dir.empty() ? nullptr : dir.c_str();
        if (!openFileBrowser(opts)) link_.say("Couldn't open the file window.", true);
    }

    void stepMpc(int step)
    {
        const int n = (int)view_.mpcs.size();
        if (n < 2) return;
        int i = 0;
        for (int k = 0; k < n; ++k) if (view_.mpcs[k] == mpc_) i = k;
        mpc_ = view_.mpcs[(i + step + n) % n];
        repaint();
    }

    void dot(float x, float y, Color c)
    {
        beginPath(); circle(x, y, 5); fillColor(c); fill();
    }

    void card(const Box& b, Color f, Color line)
    {
        beginPath(); roundedRect(b.x, b.y, b.w, b.h, 10); fillColor(f); fill();
        strokeColor(line); strokeWidth(1.5f); stroke();
    }

    void button(const Box& b, const char* label, Color f, Color ink, bool on)
    {
        beginPath(); roundedRect(b.x, b.y, b.w, b.h, 8); fillColor(on ? f : kLine); fill();
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(17); fillColor(on ? ink : kGray);
        text(b.x + b.w / 2, b.y + b.h / 2 + 1, label, nullptr);
    }

    void sendCard(const Box& b, const char* top, const char* big, const char* sub, bool on, bool red)
    {
        const Color f = !on ? kCard : red ? kRed : kCard;
        card(b, f, on ? (red ? kRed : kYellow) : kLine);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fontSize(13); fillColor(on ? kWhite : kGray); text(b.x + b.w / 2, b.y + 24, top, nullptr);
        fontSize(30); fillColor(on ? (red ? kWhite : kYellow) : kGray); text(b.x + b.w / 2, b.y + 54, big, nullptr);
        if (*sub) { fontSize(12); fillColor(on ? kWhite : kGray); text(b.x + b.w / 2, b.y + 92, sub, nullptr); }
    }

    void arrow(const Box& b, bool left, bool on)
    {
        const float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
        beginPath();
        if (left) { moveTo(cx + 6, cy - 8); lineTo(cx - 6, cy); lineTo(cx + 6, cy + 8); }
        else      { moveTo(cx - 6, cy - 8); lineTo(cx + 6, cy); lineTo(cx - 6, cy + 8); }
        closePath();
        fillColor(on ? kYellow : kLine); fill();
    }

    float width(const std::string& t)
    {
        DGL_NAMESPACE::Rectangle<float> bounds;
        return textBounds(0, 0, t.c_str(), nullptr, bounds);
    }

    // cut the end off with "..." so it fits
    std::string fit(const std::string& t, float maxW)
    {
        if (width(t) <= maxW) return t;
        std::string s = t;
        while (!s.empty() && width(s + "...") > maxW)
        {
            s.pop_back();
            while (!s.empty() && ((unsigned char)s.back() & 0xc0) == 0x80) s.pop_back();   // whole UTF-8 letters
        }
        return s + "...";
    }

    // cut the start off instead (for folder paths: the end matters most)
    std::string fitLeft(const std::string& t, float maxW)
    {
        if (width(t) <= maxW) return t;
        size_t i = 0;
        while (i < t.size() && width("..." + t.substr(i)) > maxW)
        {
            ++i;
            while (i < t.size() && ((unsigned char)t[i] & 0xc0) == 0x80) ++i;
        }
        return "..." + t.substr(i);
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GPPLinkUI)
};

UI* createUI() { return new GPPLinkUI(); }

END_NAMESPACE_DISTRHO
