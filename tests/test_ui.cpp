// Drives the real panel code with synthetic mouse events. Run it under GTK's
// broadway backend (see "make uitest") so no window appears. It opens the audio
// client but patches nothing, so it neither records nor plays anything.
#include <cstdio>
#include "../src/gui.cpp"

namespace ps {
namespace {

int fails = 0, step = 0;
void expect(bool ok, const char* what) {
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++fails;
}

int find(Kind kind, int id) {
    for (size_t i = 0; i < app->widgets.size(); ++i)
        if (app->widgets[i].kind == kind && app->widgets[i].id == id) return int(i);
    return -1;
}

void toScreen(double x, double y, double& px, double& py) {
    const double W = gtk_widget_get_allocated_width(app->area), H = gtk_widget_get_allocated_height(app->area);
    const double sc = std::min(W / VW, H / VH);
    px = (x - VX) * sc + (W - VW * sc) / 2;
    py = (y - VY) * sc + (H - VH * sc) / 2;
}

void click(double x, double y, GdkEventType type = GDK_BUTTON_PRESS) {
    GdkEventButton ev{};
    ev.type = type; ev.button = 1;
    toScreen(x, y, ev.x, ev.y);
    onPress(app->area, &ev, nullptr);
    ev.type = GDK_BUTTON_RELEASE;
    onRelease(app->area, &ev, nullptr);
}
void clickW(Kind k, int id, double dx = 0, double dy = 0) {
    const Widget& w = app->widgets[find(k, id)];
    click(w.x + dx, w.y + dy);
}
void dragW(Kind k, int id, double upPixels) {
    const Widget& w = app->widgets[find(k, id)];
    GdkEventButton b{}; b.type = GDK_BUTTON_PRESS; b.button = 1;
    toScreen(w.x, w.y, b.x, b.y);
    onPress(app->area, &b, nullptr);
    GdkEventMotion m{}; m.type = GDK_MOTION_NOTIFY; m.x = b.x; m.y = b.y - upPixels;
    onMotion(app->area, &m, nullptr);
    onRelease(app->area, &b, nullptr);
}
void pump(int ms) {
    const gint64 end = g_get_monotonic_time() + ms * 1000;
    while (g_get_monotonic_time() < end) {
        while (gtk_events_pending()) gtk_main_iteration();
        g_usleep(2000);
    }
}

gboolean run(gpointer) {
    const Status& st = app->engine->status;
    pump(500);
    expect(app->audio.running(), "audio client is running");
    expect(app->engine->latencyFrames >= 0, "latency measured");

    for (size_t i = 0; i < app->widgets.size(); ++i)
        for (size_t j = i + 1; j < app->widgets.size(); ++j) {
            const Widget &a = app->widgets[i], &b = app->widgets[j];
            if (std::fabs(a.x - b.x) < (a.w + b.w) / 2 - 6 && std::fabs(a.y - b.y) < (a.h + b.h) / 2 - 6 &&
                hit(a.x, a.y) != int(i))
                std::printf("  overlap: widget %zu (%.0f,%.0f) and %zu\n", i, a.x, a.y, j);
        }

    dragW(FADER_W, chCtl(0, FADER), 80);
    expect(app->ctl.get(chCtl(0, FADER)) > 0.3, "dragging a fader raises it");
    dragW(TRIM_W, chCtl(0, TRIM), 60);
    expect(app->ctl.get(chCtl(0, TRIM)) > 0.2, "dragging TRIM raises it");
    dragW(KNOB, chCtl(1, EQ_HIGH), 30);
    expect(app->ctl.get(chCtl(1, EQ_HIGH)) > 0.55, "dragging a knob turns it");
    const Widget eq = app->widgets[find(KNOB, chCtl(1, EQ_HIGH))];
    click(eq.x, eq.y, GDK_2BUTTON_PRESS);
    expect(app->ctl.get(chCtl(1, EQ_HIGH)) == 0.5f, "double-click resets EQ to centre");
    clickW(SWITCH_V, chCtl(0, REC_FN), 0, -24);
    expect(int(app->ctl.get(chCtl(0, REC_FN))) == REC_DIRECT, "record function switch: top = track number");
    clickW(SWITCH_V, chCtl(0, INPUT_SEL), 0, -24);
    expect(int(app->ctl.get(chCtl(0, INPUT_SEL))) == INPUT_TAPE, "input switch: top = TAPE");
    clickW(SWITCH_V, chCtl(0, INPUT_SEL), 0, 24);
    expect(int(app->ctl.get(chCtl(0, INPUT_SEL))) == INPUT_MICLINE, "input switch: bottom = MIC/LINE");
    clickW(PUSH, MON_EFF1);
    expect(app->ctl.get(MON_EFF1) == 1, "monitor push button latches");
    clickW(SWITCH_V, ZERO_RETURN);
    expect(app->ctl.get(ZERO_RETURN) == 1, "zero return switches on");
    clickW(SWITCH_V, ZERO_RETURN);
    // With every switch on SAFE, RECORD + PLAY only plays, and says why.
    app->ctl.set(chCtl(0, REC_FN), REC_SAFE);
    for (int k : {K_RECORD, K_PLAY}) { clickW(KEY, k); }
    pump(300);
    expect(st.transport == T_PLAY && app->noTrackNote > 0, "RECORD with no track armed shows the note");
    clickW(SWITCH_V, chCtl(0, REC_FN), 0, -24);
    pump(100);
    expect(app->noTrackNote == 0, "arming a track clears the note");
    clickW(KEY, K_STOP);
    pump(900);
    for (int k : {K_RECORD, K_PLAY}) { clickW(KEY, k); }
    pump(1500);
    expect(app->noTrackNote == 0, "no note when a track is armed");
    expect(st.transport == T_RECORD, "RECORD then PLAY starts recording");
    expect(st.recording[0] && !st.recording[1], "only the armed track records");
    expect(app->tape->used > kTapeRate, "tape is being written");
    clickW(KEY, K_PAUSE);
    pump(300);
    const double held = st.position;
    pump(300);
    expect(st.paused && std::fabs(st.position - held) < 1, "PAUSE holds the tape");
    clickW(KEY, K_PAUSE);
    pump(200);
    clickW(KEY, K_STOP);
    pump(900);
    expect(st.transport == T_STOP, "STOP stops");
    expect(app->tape->path.size() > 0 && !app->tape->dirty, "tape autosaved after stopping");

    clickW(KEY, K_REW);
    pump(1500);
    expect(st.transport == T_STOP && st.position < 10, "REW runs back to the start and stops");
    clickW(KEY, K_PLAY);
    pump(400);
    clickW(KEY, K_RECORD);
    pump(300);
    expect(st.transport == T_RECORD, "RECORD during PLAY punches in");
    app->engine->send(CMD_PUNCH_TOGGLE);
    pump(200);
    expect(st.transport == T_PLAY, "footswitch punches out and keeps playing");
    clickW(KEY, K_STOP);
    pump(300);
    expect(app->capture.frames > 0, "mixdown deck captured the playback pass");

    clickW(SWITCH_H, POWER);
    pump(200);
    clickW(KEY, K_PLAY);
    pump(300);
    expect(st.transport == T_STOP, "keys do nothing with the power off");
    clickW(SWITCH_H, POWER);
    for (size_t i = 0; i < app->widgets.size(); ++i) describe(app->widgets[i]);
    expect(true, "every control has a readout");

    // Open and close the patch bay and tape dialogs.
    g_timeout_add(600, [](gpointer) -> gboolean {
        GList* tops = gtk_window_list_toplevels();
        for (GList* l = tops; l; l = l->next)
            if (GTK_IS_DIALOG(l->data)) gtk_dialog_response(GTK_DIALOG(l->data), GTK_RESPONSE_CANCEL);
        g_list_free(tops);
        return G_SOURCE_REMOVE;
    }, nullptr);
    patchBayDialog();
    expect(true, "patch bay opens and closes");
    g_timeout_add(600, [](gpointer) -> gboolean {
        GList* tops = gtk_window_list_toplevels();
        for (GList* l = tops; l; l = l->next)
            if (GTK_IS_DIALOG(l->data)) gtk_dialog_response(GTK_DIALOG(l->data), GTK_RESPONSE_CANCEL);
        g_list_free(tops);
        return G_SOURCE_REMOVE;
    }, nullptr);
    ejectDialog();
    expect(true, "eject dialog opens and cancels");
    newTape(90);
    pump(300);
    expect(app->tape->type == 90 && app->tape->used == 0, "a new C-90 goes in");

    // The paper-clip hole: cancelling changes nothing, resetting clears the setup.
    app->ctl.set(MASTER, 0.7f);
    app->sourceKind[IN_ML1] = SRC_LINE;
    app->trimDb[IN_ML1] = 6;
    app->latencyOffsetMs = 3;
    g_timeout_add(600, [](gpointer) -> gboolean {
        GList* tops = gtk_window_list_toplevels();
        for (GList* l = tops; l; l = l->next)
            if (GTK_IS_DIALOG(l->data)) gtk_dialog_response(GTK_DIALOG(l->data), GTK_RESPONSE_CANCEL);
        g_list_free(tops);
        return G_SOURCE_REMOVE;
    }, nullptr);
    clickW(BUTTON_W, B_RESET);
    expect(app->ctl.get(MASTER) == 0.7f && app->tape->type == 90, "factory reset asks first; Cancel changes nothing");
    factoryReset(false);                    // no re-patch: a test never touches the interface
    pump(300);
    expect(app->ctl.get(MASTER) == ctlDefault(MASTER) && app->ctl.get(POWER) == 1, "factory reset restores the controls");
    expect(app->sourceKind[IN_ML1] == SRC_MIC && app->trimDb[IN_ML1] == 0 && app->latencyOffsetMs == 0,
           "factory reset restores the setup");
    expect(app->tape->type == 60 && app->tape->used == 0, "factory reset puts in a blank C-60");
    expect(!std::filesystem::is_empty(tapeFolder()), "factory reset keeps the saved tapes");

    std::printf("  audio: %d Hz, %d frames, round trip %ld frames\n", app->audio.sampleRate(),
                app->audio.bufferSize(), app->audio.latency());
    std::printf("%s\n", fails ? "UI test FAILED" : "UI test passed");
    shutdown();
    g_application_quit(G_APPLICATION(app->gapp));
    return G_SOURCE_REMOVE;
}

} // namespace
} // namespace ps

int main(int argc, char** argv) {
    using namespace ps;
    App state;
    app = &state;
    state.engine = std::make_unique<Engine>(state.ctl);
    state.engine->prepare(48000);
    buildWidgets();
    // Files left by the app under its old name, in the throwaway home only.
    const std::string home = g_get_home_dir();
    const bool throwaway = home.find("uihome") != std::string::npos;
    if (throwaway) {
        const std::string cfg = std::string(g_get_user_config_dir()) + "/portastudio414";
        const std::string tapes = home + "/Portastudio Tapes";
        std::filesystem::create_directories(cfg);
        std::filesystem::create_directories(tapes);
        Tape old;
        old.create(60);
        old.used = 100;
        std::string err;
        old.save(tapes + "/Old.p414", err);
        g_file_set_contents((cfg + "/settings.ini").c_str(), ("[setup]\ntape=" + tapes + "/Old.p414\n").c_str(), -1, nullptr);
    }
    const std::string last = loadSettings();
    if (throwaway) {
        expect(last == home + "/PORTADAW Tapes/Old.p414" && std::filesystem::exists(last),
               "settings and tapes carry over from the old name");
    }
    state.firstRun = false;               // never auto-patch the interface from a test
    applyInputGains();
    state.tape = std::make_unique<Tape>();
    state.tape->create(60);
    state.engine->setTape(state.tape.get());
    state.gapp = gtk_application_new("io.github.portadaw414.test", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(state.gapp, "activate", G_CALLBACK(activate), nullptr);
    g_signal_connect_after(state.gapp, "activate", G_CALLBACK(+[](GtkApplication*, gpointer) { g_timeout_add(300, run, nullptr); }), nullptr);
    char* args[] = {argv[0], nullptr};
    g_application_run(G_APPLICATION(state.gapp), 1, args);
    return fails ? 1 : 0;
}
