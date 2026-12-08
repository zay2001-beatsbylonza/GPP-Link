// GPP Link for MPC 3 (controller mode) and other DAWs: the screen. By BeatsbyLonza. MIT licence.
//
// The MPC plugin's screen, drawn with its own pictures (plugin/skins): the cassette deck
// with turning reels, bouncing bars and PLAY, the pickers and the big buttons, on two
// tabs, LINK and RECEIVED. On a computer you click instead of tapping: the arrows (or
// the mouse wheel) turn a picker, like a Q-Link. PICK FILE adds a bounce from anywhere
// to the From MPC list. Everything is drawn on the MPC's 1280 x 628 page (plus a tab bar)
// and scaled to the window, which keeps its shape.

#include "GPPLinkEngine.hpp"   // first: on Windows winsock2.h must come before windows.h
#include "DistrhoUI.hpp"
#include "Resources.hpp"

#include <cmath>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;
using DGL_NAMESPACE::NanoImage;
using namespace gpplink;

gpplink::Engine* gppEngine(void* plugin);

static constexpr float W = 1280.0f, TABS = 60.0f, H = 628.0f + TABS;

static const Color kRed(229, 57, 53), kYellow(255, 212, 0), kBlack(0, 0, 0), kWhite(255, 255, 255);
static const Color kGray(150, 150, 156), kDim(110, 110, 116), kPanel(18, 18, 22), kTabOff(30, 30, 34);

struct Box {
    float x, y, w, h;
    bool hit(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// the MPC page's layout (tools/make_skin.py); y is on the page, under the tab bar
static const float kSlotX[4] = { 23, 343, 663, 983 };
static constexpr float kPickY = 346, kSlotW = 278, kSlotH = 107, kButtonY = 497;
static const Box kPlay { 936, 96, 300, 150 };
static const Box kStatus { 34, 150, 330, 42 };
static const float kReels[2][2] = { { 450, 108 }, { 706, 104 } };
static constexpr float kBarsX = 454, kBarsY = 38, kBarW = 9, kBarStep = 12.8f, kBarH = 56;
static const Box kTabBox[2] = { { 24, 8, 180, 46 }, { 214, 8, 220, 46 } };

struct Picker { int list; float x, w; const char* title; };
static const Picker kPickersA[] = { { kListMac, 23, 278, "COMPUTER FILES" }, { kListMpc, 343, 598, "FROM MPC" }, { kListStems, 983, 278, "COMPUTER STEMS" } };
static const Picker kPickersB[] = { { kListRecv, 23, 918, "RECEIVED" } };

class GPPLinkUI : public UI
{
public:
    GPPLinkUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT, true)
    {
        setGeometryConstraints(640, 344, true);
        engine_ = gppEngine(getPluginInstancePointer());
        sans_ = createFontFromMemory("gpp-sans", kRes_DejaVuSansCondensed, kRes_DejaVuSansCondensed_size, false);
        bold_ = createFontFromMemory("gpp-bold", kRes_DejaVuSansCondensed_Bold, kRes_DejaVuSansCondensed_Bold_size, false);
#define GPP_IMG(var, res) var = createImageFromMemory(kRes_##res, kRes_##res##_size, 0)
        GPP_IMG(deckA_, deck); GPP_IMG(deckB_, deck_b); GPP_IMG(reel_, reel); GPP_IMG(bar_, wavebar);
        GPP_IMG(play_[0], btn_play_off); GPP_IMG(play_[1], btn_play_on);
        GPP_IMG(btn_[kBtnToMpc][0], btn_send_to_mpc_off); GPP_IMG(btn_[kBtnToMpc][1], btn_send_to_mpc_on);
        GPP_IMG(btn_[kBtnToFolder][0], btn_send_to_folder_off); GPP_IMG(btn_[kBtnToFolder][1], btn_send_to_folder_on);
        GPP_IMG(btn_[kBtnToGpp][0], btn_send_to_gpp_off); GPP_IMG(btn_[kBtnToGpp][1], btn_send_to_gpp_on);
        GPP_IMG(btn_[kBtnToStems][0], btn_send_stems_off); GPP_IMG(btn_[kBtnToStems][1], btn_send_stems_on);
        GPP_IMG(btn_[kBtnRecvFolder][0], btn_received_to_folder_off); GPP_IMG(btn_[kBtnRecvFolder][1], btn_received_to_folder_on);
        GPP_IMG(btn_[kBtnRecvGpp][0], btn_received_to_gpp_off); GPP_IMG(btn_[kBtnRecvGpp][1], btn_received_to_gpp_on);
#undef GPP_IMG
        if (engine_) engine_->view(view_);
    }

protected:
    void parameterChanged(uint32_t, float) override {}
    void stateChanged(const char*, const char*) override {}

    void uiFileBrowserSelected(const char* filename) override
    {
        if (!filename || !*filename) return;
        setState("file", filename);   // the plugin hands it to the engine (and the session keeps it)
        focus_ = kListMpc;
        tab_ = 0;
        repaint();
    }

    void uiIdle() override
    {
        if (engine_ && engine_->version() != view_.version)
        {
            engine_->view(view_);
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
        drawTabs();
        translate(0, TABS);
        drawPage();
        restore();
    }

    bool onMouse(const MouseEvent& ev) override
    {
        if (!ev.press || ev.button != 1 || !engine_) return false;
        float x, y;
        toDesign(ev.pos.getX(), ev.pos.getY(), x, y);
        if (y < TABS)
        {
            for (int t = 0; t < 2; ++t)
                if (kTabBox[t].hit(x, y)) { tab_ = t; focus_ = t ? (int)kListRecv : (int)kListMac; repaint(); return true; }
            return false;
        }
        y -= TABS;
        if (kPlay.hit(x, y)) { engine_->press(kBtnPlay); return true; }
        for (int c = 0; c < 4; ++c)
            if (Box{ kSlotX[c], kButtonY, kSlotW, kSlotH }.hit(x, y)) { engine_->press(buttonAt(c)); uiIdle(); return true; }
        if (tab_ == 0 && pickFileBox().hit(x, y)) { pickFile(); return true; }
        const Picker* p = pickerAt(x, y);
        if (!p) return false;
        focus_ = p->list;
        if (arrowBox(*p, false).hit(x, y)) step(p->list, -1);
        else if (arrowBox(*p, true).hit(x, y)) step(p->list, 1);
        else engine_->setPick(p->list, view_.pick[p->list]);   // a click makes it the cassette's list
        uiIdle();
        repaint();
        return true;
    }

    // the mouse wheel turns the picker under it, like a Q-Link
    bool onScroll(const ScrollEvent& ev) override
    {
        if (!engine_) return false;
        float x, y;
        toDesign(ev.pos.getX(), ev.pos.getY(), x, y);
        const Picker* p = pickerAt(x, y - TABS);
        if (!p) return false;
        const double dy = ev.delta.getY();
        if (dy == 0.0) return false;
        focus_ = p->list;
        step(p->list, dy > 0 ? -1 : 1);
        uiIdle();
        return true;
    }

private:
    Engine* engine_ = nullptr;
    EngineView view_;
    int tab_ = 0, focus_ = kListMac;
    FontId sans_ = -1, bold_ = -1;
    NanoImage deckA_, deckB_, reel_, bar_, play_[2], btn_[kBtnCount][2];

    void toDesign(double px, double py, float& x, float& y)
    {
        const float s = std::fmin(getWidth() / W, getHeight() / H);
        x = ((float)px - (getWidth() - W * s) / 2.0f) / s;
        y = ((float)py - (getHeight() - H * s) / 2.0f) / s;
    }

    int buttonAt(int col) const
    {
        static const int a[4] = { kBtnToMpc, kBtnToFolder, kBtnToGpp, kBtnToStems };
        static const int b[4] = { kBtnToMpc, kBtnRecvFolder, kBtnRecvGpp, kBtnToStems };
        return tab_ == 0 ? a[col] : b[col];
    }

    const Picker* pickerAt(float x, float y) const
    {
        const Picker* list = tab_ == 0 ? kPickersA : kPickersB;
        const int n = tab_ == 0 ? 3 : 1;
        for (int i = 0; i < n; ++i)
            if (Box{ list[i].x, kPickY, list[i].w, kSlotH }.hit(x, y)) return &list[i];
        return nullptr;
    }

    // the arrows sit at both ends of the name row, like turning a Q-Link left or right
    static Box arrowBox(const Picker& p, bool next) { return { next ? p.x + p.w - 50.0f : p.x + 16.0f, kPickY + 52, 34, 42 }; }
    static Box pickFileBox() { return { 343 + 598 - 160, kPickY + 14, 136, 32 }; }

    void step(int list, int d)
    {
        const int n = (int)view_.names[list].size();
        if (n == 0) return;
        engine_->setPick(list, std::max(0, std::min(n - 1, view_.pick[list] + d)));
    }

    void pickFile()
    {
        FileBrowserOptions opts;
        opts.title = "Pick a beat to send (a bounce from MPC 3)";
        const std::string dir = view_.outboxDir;
        opts.startDir = dir.empty() ? nullptr : dir.c_str();
        openFileBrowser(opts);
    }

    // ".../BEATS FOLDER/MPC Controller/From Computer" -> "BEATS FOLDER › MPC Controller › From Computer"
    static std::string folderPath(const std::string& dir)
    {
        if (dir.empty()) return "(waiting for the hub)";
        std::vector<std::string> parts;
        size_t start = 0;
        for (size_t i = 0; i <= dir.size(); ++i)
            if (i == dir.size() || dir[i] == '/')
            {
                if (i > start) parts.push_back(dir.substr(start, i - start));
                start = i + 1;
            }
        std::string out;
        for (size_t i = parts.size() > 3 ? parts.size() - 3 : 0; i < parts.size(); ++i)
            out += (out.empty() ? "" : " \u203a ") + parts[i];
        return out;
    }

    // ---- drawing ----

    void image(const NanoImage& img, float x, float y, float w, float h, int frame = 0, int frames = 1)
    {
        if (!img.isValid()) return;
        const Paint p = imagePattern(x, y - frame * h, w, h * frames, 0.0f, img, 1.0f);
        beginPath(); rect(x, y, w, h); fillPaint(p); fill();
    }

    void label(float x, float y, const std::string& t, FontId f, float size, Color c, int align)
    {
        fontFaceId(f); fontSize(size); fillColor(c); textAlign(align);
        text(x, y, t.c_str(), nullptr);
    }

    float width(const std::string& t, FontId f, float size)
    {
        fontFaceId(f); fontSize(size);
        DGL_NAMESPACE::Rectangle<float> b;
        return textBounds(0, 0, t.c_str(), nullptr, b);
    }

    // shorten from the middle, keeping the start and the extension
    std::string fit(const std::string& t, FontId f, float size, float maxW)
    {
        if (width(t, f, size) <= maxW) return t;
        const size_t dot = t.rfind('.');
        const std::string tail = (dot != std::string::npos && t.size() - dot <= 6) ? t.substr(dot) : "";
        std::string head = t.substr(0, t.size() - tail.size());
        while (!head.empty() && width(head + "..." + tail, f, size) > maxW)
        {
            head.pop_back();
            while (!head.empty() && ((unsigned char)head.back() & 0xc0) == 0x80) head.pop_back();
        }
        return head + "..." + tail;
    }

    void drawTabs()
    {
        const char* names[2] = { "LINK", "RECEIVED" };
        for (int i = 0; i < 2; ++i)
        {
            const Box& b = kTabBox[i];
            beginPath(); roundedRect(b.x, b.y, b.w, b.h, 10);
            fillColor(i == tab_ ? kYellow : kTabOff); fill();
            label(b.x + b.w / 2, b.y + b.h / 2 + 1, names[i], bold_, 22, i == tab_ ? kBlack : kGray, ALIGN_CENTER | ALIGN_MIDDLE);
        }
        const std::string who = std::string(kDeviceName) + (view_.connected ? "  ·  connected" : "  ·  not connected");
        label(1256, 31, who, sans_, 17, view_.connected ? kGray : kRed, ALIGN_RIGHT | ALIGN_MIDDLE);
    }

    // ".../BEATS FOLDER/MPC Controller/From Computer" -> "BEATS FOLDER › MPC Controller › From Computer"
    static std::string folderLine(const std::string& dir)
    {
        if (dir.empty()) return "Beats › MPC Controller › From Computer";
        std::vector<std::string> parts;
        size_t a = 0;
        while (a <= dir.size())
        {
            size_t b = dir.find_first_of("/\\", a);
            if (b == std::string::npos) b = dir.size();
            if (b > a) parts.push_back(dir.substr(a, b - a));
            a = b + 1;
        }
        std::string out;
        for (size_t i = parts.size() > 3 ? parts.size() - 3 : 0; i < parts.size(); ++i)
            out += (out.empty() ? "" : " › ") + parts[i];
        return out;
    }

    void drawPage()
    {
        image(tab_ == 0 ? deckA_ : deckB_, 0, 0, 1280, 628);
        if (tab_ == 1)   // the art's MPC folder line, said the computer's way
        {
            beginPath(); rect(40, 200, 326, 96); fillColor(kPanel); fill();
            label(44, 216, "Load them in MPC 3's browser:", sans_, 16, kGray, ALIGN_LEFT | ALIGN_MIDDLE);
            label(44, 242, fit(folderLine(view_.inboxDir), bold_, 16, 318), bold_, 16, kYellow, ALIGN_LEFT | ALIGN_MIDDLE);
            label(44, 272, "NEWEST FIRST  ·  ARROWS OR MOUSE WHEEL", sans_, 13, kDim, ALIGN_LEFT | ALIGN_MIDDLE);
        }
        for (int k = 0; k < 2; ++k) image(reel_, kReels[k][0], kReels[k][1], 124, 124, view_.reel, kReelFrames);
        for (int b = 0; b < kWaveBars; ++b)
            image(bar_, std::round(kBarsX + b * kBarStep), kBarsY, kBarW, kBarH, view_.bars[b], 2 * kWaveLevels);
        label(kStatus.x + kStatus.w / 2, kStatus.y + kStatus.h / 2,
              fit(view_.status, sans_, 19, kStatus.w - 8), sans_, 19, kWhite, ALIGN_CENTER | ALIGN_MIDDLE);
        image(play_[view_.lit[kBtnPlay] ? 1 : 0], kPlay.x, kPlay.y, kPlay.w, kPlay.h);

        if (tab_ == 0) { for (const Picker& p : kPickersA) drawPicker(p); }
        else
        {
            drawPicker(kPickersB[0]);
            label(983 + kSlotW / 2, 356 + 28, std::to_string(view_.names[kListRecv].size()), bold_, 44, kYellow, ALIGN_CENTER | ALIGN_MIDDLE);
        }
        for (int c = 0; c < 4; ++c)
        {
            const int b = buttonAt(c);
            image(btn_[b][view_.lit[b] ? 1 : 0], kSlotX[c] + 6, kButtonY + 6, 266, 95);
        }
    }

    void drawPicker(const Picker& p)
    {
        const float x = p.x, y = kPickY, w = p.w;
        const std::vector<std::string>& names = view_.names[p.list];
        const int n = (int)names.size();
        const int i = n ? std::min(view_.pick[p.list], n - 1) : 0;
        if (focus_ == p.list)
        {
            beginPath(); roundedRect(x + 8, y + 8, w - 16, kSlotH - 16, 11);
            strokeColor(kYellow); strokeWidth(3); stroke();
        }
        label(x + 24, y + 30, p.title, bold_, 17, kRed, ALIGN_LEFT | ALIGN_MIDDLE);
        float posRight = x + w - 24;
        if (p.list == kListMpc)
        {
            const Box b = pickFileBox();
            beginPath(); roundedRect(b.x, b.y, b.w, b.h, 8); fillColor(kYellow); fill();
            label(b.x + b.w / 2, b.y + b.h / 2 + 1, "PICK FILE", bold_, 16, kBlack, ALIGN_CENTER | ALIGN_MIDDLE);
            posRight = b.x - 14;
        }
        label(posRight, y + 30, n ? std::to_string(i + 1) + " / " + std::to_string(n) : "0 / 0", sans_, 16, kGray, ALIGN_RIGHT | ALIGN_MIDDLE);

        std::string name;
        if (n) name = names[(size_t)i];
        else if (p.list == kListMac) name = view_.connected ? "(Beats folder empty)" : "(not connected)";
        else if (p.list == kListStems) name = view_.connected ? "(no stems folders)" : "(not connected)";
        else if (p.list == kListMpc) name = "(export to GPP Link › To Computer)";
        else name = "(nothing received yet)";
        // between the arrows: as big as fits (26 down to 20), then shortened in the middle
        const float room = w - 2 * 58;
        float size = 26;
        while (size > 20 && width(name, bold_, size) > room) size -= 1;
        label(x + w / 2, y + 73, fit(name, bold_, size, room), bold_, size, n ? kYellow : kDim, ALIGN_CENTER | ALIGN_MIDDLE);

        for (int k = 0; k < 2; ++k)
        {
            const Box b = arrowBox(p, k == 1);
            const bool on = k == 0 ? i > 0 : i < n - 1;
            const float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
            beginPath(); roundedRect(b.x, b.y, b.w, b.h, 8); fillColor(kTabOff); fill();
            beginPath();
            if (k == 0) { moveTo(cx + 6, cy - 9); lineTo(cx - 7, cy); lineTo(cx + 6, cy + 9); }
            else        { moveTo(cx - 6, cy - 9); lineTo(cx + 7, cy); lineTo(cx - 6, cy + 9); }
            closePath();
            fillColor(on ? kYellow : kDim); fill();
        }
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GPPLinkUI)
};

UI* createUI() { return new GPPLinkUI(); }

END_NAMESPACE_DISTRHO
