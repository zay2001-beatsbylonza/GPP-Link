// GPP Link Desktop: the worker that watches the hub and sends files. By BeatsbyLonza. MIT licence.
//
// A background thread checks the GPP Link hub on this computer every few seconds
// (is it running, which MPCs have GPP Link open, is Get Producers Paid connected)
// and carries out one send at a time:
//   SEND TO GPP    -> the hub's Get Producers Paid folder, uploaded to your store as a draft
//   SEND TO FOLDER -> Beats/From DAW/
//   SEND TO MPC    -> Beats/From DAW/, then queued for the picked MPC (it lands in From Computer)
// The screen only reads a snapshot, so a slow send never freezes the DAW.
#pragma once

#include "HubClient.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace gpplink {

enum class Dest { None, Gpp, Folder, Mpc };

struct LinkView {                  // what the screen shows
    bool hubOk = false;
    std::string hubName;           // the computer's name, from the hub
    bool gppConnected = false;
    std::string storeName;
    std::vector<std::string> mpcs;  // MPCs with GPP Link open
    bool busy = false;
    float progress = 0.0f;
    std::string status;            // the last thing that happened
    bool statusBad = false;
    int version = 0;               // changes whenever something above changes
};

class DesktopLink {
public:
    DesktopLink() { st_ = std::make_shared<State>(); }

    // Starts the worker; it keeps a reference to its state, so the screen can close at any time.
    void start()
    {
        std::shared_ptr<State> st = st_;
        std::thread([st] { run(st); }).detach();
    }
    void stop()
    {
        std::lock_guard<std::mutex> lk(st_->mu);
        st_->quit = true;
        st_->cv.notify_all();
    }

    LinkView view()
    {
        std::lock_guard<std::mutex> lk(st_->mu);
        LinkView v = st_->view;
        v.progress = st_->progress;
        return v;
    }

    // Queue a send. Returns false (and says why) if one is already going.
    bool send(Dest d, const std::string& file, const std::string& mpc = "")
    {
        std::lock_guard<std::mutex> lk(st_->mu);
        if (st_->job != Dest::None || st_->view.busy) return false;
        st_->job = d; st_->jobFile = file; st_->jobMpc = mpc;
        st_->cv.notify_all();
        return true;
    }

    void say(const std::string& s, bool bad = false)
    {
        std::lock_guard<std::mutex> lk(st_->mu);
        st_->view.status = s; st_->view.statusBad = bad; st_->view.version++;
    }

private:
    struct State {
        std::mutex mu;
        std::condition_variable cv;
        bool quit = false;
        LinkView view;
        volatile float progress = 0.0f;
        Dest job = Dest::None;
        std::string jobFile, jobMpc;
    };
    std::shared_ptr<State> st_;

    static void set(State& st, const LinkView& v)
    {
        std::lock_guard<std::mutex> lk(st.mu);
        const bool changed = v.hubOk != st.view.hubOk || v.hubName != st.view.hubName || v.gppConnected != st.view.gppConnected
                             || v.storeName != st.view.storeName || v.mpcs != st.view.mpcs;
        if (!changed) return;
        st.view.hubOk = v.hubOk; st.view.hubName = v.hubName; st.view.gppConnected = v.gppConnected;
        st.view.storeName = v.storeName; st.view.mpcs = v.mpcs;
        st.view.version++;
    }

    static void status(State& st, const std::string& s, bool bad, bool busy)
    {
        std::lock_guard<std::mutex> lk(st.mu);
        st.view.status = s; st.view.statusBad = bad; st.view.busy = busy; st.view.version++;
    }

    static void poll(State& st)
    {
        LinkView v;
        const HubReply hello = hubRequest("GET", "/api/hello", "", nullptr, nullptr, 2);
        v.hubOk = hello.status == 200;
        if (v.hubOk)
        {
            v.hubName = jsonString(hello.body, "name");
            const HubReply dev = hubRequest("GET", "/api/devices", "", nullptr, nullptr, 2);
            if (dev.status == 200) v.mpcs = onlineMPCs(dev.body);
            const HubReply g = hubRequest("GET", "/api/gpp", "", nullptr, nullptr, 2);
            if (g.status == 200)
            {
                v.gppConnected = jsonBool(g.body, "connected");
                v.storeName = jsonString(g.body, "storeName");
            }
        }
        set(st, v);
    }

    static std::string why(const HubReply& r)
    {
        if (r.status == 0) return "Can't reach the GPP Link hub. Start it on this computer.";
        if (r.status == -1) return "Can't open that file.";
        std::string b = r.body;
        while (!b.empty() && (b.back() == '\n' || b.back() == '\r')) b.pop_back();
        if (r.status == 400 && b.find("unknown destination") != std::string::npos)
            return "Update the GPP Link hub on this computer (1.3 or newer).";
        if (r.status == 403) return "That file type can't be sent (use WAV, AIFF, MP3, FLAC or M4A).";
        return b.empty() ? "The hub said no (" + std::to_string(r.status) + ")." : b;
    }

    static void doJob(State& st, Dest d, const std::string& file, const std::string& mpc)
    {
        const std::string name = baseName(file);
        status(st, "Sending " + name + "...", false, true);
        st.progress = 0.0f;
        const char* dest = d == Dest::Gpp ? "gpp" : "daw";
        const HubReply up = hubRequest("PUT", "/api/upload?path=" + urlEncode(name) + "&dest=" + dest, "", file.c_str(),
                                       "application/octet-stream", 60, &st.progress);
        if (up.status != 200) { status(st, why(up), true, false); return; }
        const std::string saved = jsonString(up.body, "saved");
        if (d == Dest::Gpp)
        {
            status(st, "Sent to Get Producers Paid: " + name + ". It goes up as a draft.", false, false);
            return;
        }
        if (d == Dest::Folder)
        {
            status(st, "Saved in your Beats folder: " + saved, false, false);
            return;
        }
        // SEND TO MPC: queue it for that MPC; GPP Link on the MPC picks it up into From Computer
        const HubReply q = hubRequest("POST", "/api/queue",
                                      "{\"device\":\"" + jsonEscape(mpc) + "\",\"path\":\"" + jsonEscape(saved) + "\"}",
                                      nullptr, "application/json", 5);
        if (q.status != 200 && q.status != 204) { status(st, why(q), true, false); return; }
        status(st, "On its way to " + mpc + ": " + name + " (From Computer)", false, false);
    }

    static void run(std::shared_ptr<State> st)
    {
        auto lastPoll = std::chrono::steady_clock::now() - std::chrono::seconds(10);
        for (;;)
        {
            Dest d = Dest::None;
            std::string file, mpc;
            {
                std::unique_lock<std::mutex> lk(st->mu);
                st->cv.wait_for(lk, std::chrono::milliseconds(250), [&] { return st->quit || st->job != Dest::None; });
                if (st->quit) return;
                if (st->job != Dest::None) { d = st->job; file = st->jobFile; mpc = st->jobMpc; st->job = Dest::None; }
            }
            if (d != Dest::None) { doJob(*st, d, file, mpc); poll(*st); lastPoll = std::chrono::steady_clock::now(); continue; }
            if (std::chrono::steady_clock::now() - lastPoll >= std::chrono::seconds(3))
            {
                poll(*st);
                lastPoll = std::chrono::steady_clock::now();
            }
        }
    }
};

} // namespace gpplink
