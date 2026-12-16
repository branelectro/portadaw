// The front panel, drawn with Cairo. Coordinates are those of the reference
// photograph (1600 px wide), so controls sit where they do on the hardware.
#include "gui.h"

#include <gtk/gtk.h>
#include <sys/stat.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <memory>
#include <thread>
#include <vector>

#include "audio.h"
#include "export.h"
#include "version.h"
#include "wordmark.h"

namespace ps {
namespace {

constexpr double VX = 108, VY = 362, VW = 1424, VH = 948;   // visible part of the panel

enum Kind { KNOB, FADER_W, TRIM_W, SWITCH_V, SWITCH_H, PUSH, KEY, JACK, PITCH_W, BUTTON_W };
enum KeyId { K_RECORD, K_PLAY, K_REW, K_FFWD, K_STOP, K_PAUSE, K_EJECT, NUM_KEYS };
enum ButtonId { B_COUNTER, B_PATCHBAY, B_DOOR, B_RESET };

struct Widget {
    Kind kind;
    int id;                 // control, key, jack or button id
    double x, y, w, h;      // centre and hit size
    int colour = 0;         // knob cap
    bool output = false;    // jacks
};

struct App {
    Options opt;
    Controls ctl;
    std::unique_ptr<Engine> engine;
    Audio audio;
    Capture capture;
    std::unique_ptr<Tape> tape;

    GtkApplication* gapp = nullptr;
    GtkWidget* window = nullptr;
    GtkWidget* area = nullptr;
    GtkWidget* header = nullptr;

    std::vector<Widget> widgets;
    int hover = -1, drag = -1;
    double dragY = 0, dragValue = 0, mouseX = 0, mouseY = 0;
    bool recLatch = false;
    double noTrackNote = 0;                  // seconds left to show "No track armed"
    int pressedKey = -1;
    double reelA = 0, reelB = 0;
    gint64 lastTick = 0;
    double blink = 0;
    int lastTransport = T_STOP;
    double sinceLatency = 1e9;

    // setup
    int sourceKind[NUM_IN];
    double trimDb[NUM_IN];
    std::vector<std::string> patchIn[NUM_IN], patchOut[NUM_OUT];
    double latencyOffsetMs = 0;
    bool firstRun = true;

    std::thread saver;
    std::atomic<bool> saving{false};
    std::string saveError;
    bool quitting = false;
    bool rendering = false;
};

App* app = nullptr;

// ---------------------------------------------------------------- files ----

constexpr const char* kProductVersion = "PORTADAW 414 MKII v" PORTADAW_VERSION;

// Earlier builds used another name. Their settings are copied and their tape
// folder is renamed the first time this one runs; nothing is overwritten.
constexpr const char* kTapeDir = "/PORTADAW Tapes";
constexpr const char* kOldTapeDir = "/Portastudio Tapes";

std::string configPath() {
    const std::string root = g_get_user_config_dir();
    const std::string d = root + "/portadaw414", file = d + "/settings.ini";
    g_mkdir_with_parents(d.c_str(), 0755);
    std::error_code ec;
    if (!std::filesystem::exists(file, ec))
        std::filesystem::copy_file(root + "/portastudio414/settings.ini", file, ec);
    return file;
}

std::string tapeFolder() {
    const char* docs = g_get_user_special_dir(G_USER_DIRECTORY_DOCUMENTS);
    const std::string root = docs ? docs : g_get_home_dir();
    const std::string d = root + kTapeDir;
    std::error_code ec;
    if (!std::filesystem::exists(d, ec) && std::filesystem::is_directory(root + kOldTapeDir, ec))
        std::filesystem::rename(root + kOldTapeDir, d, ec);
    g_mkdir_with_parents(d.c_str(), 0755);
    return d;
}

std::string newTapePath() {
    char stamp[64];
    const std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "Tape %Y-%m-%d %H%M%S", std::localtime(&now));
    return tapeFolder() + "/" + stamp + ".p414";
}

std::string baseName(const std::string& p) {
    const size_t s = p.find_last_of('/');
    std::string n = s == std::string::npos ? p : p.substr(s + 1);
    if (n.size() > 5 && n.substr(n.size() - 5) == ".p414") n.resize(n.size() - 5);
    return n;
}

void applyInputGains() {
    for (int i = 0; i < NUM_IN; ++i)
        app->engine->inputGain[i] = float(sourceVolts(app->sourceKind[i]) * dbToLin(app->trimDb[i]));
}

void rememberPatch() {
    if (!app->audio.running()) return;
    for (int i = 0; i < NUM_IN; ++i) app->patchIn[i] = app->audio.connections(true, i);
    for (int i = 0; i < NUM_OUT; ++i) app->patchOut[i] = app->audio.connections(false, i);
}

void saveSettings() {
    GKeyFile* k = g_key_file_new();
    for (int i = 0; i < NUM_CTLS; ++i) g_key_file_set_double(k, "panel", ctlName(i), app->ctl.get(i));
    auto put = [&](const char* group, const char* key, const std::vector<std::string>& v) {
        std::vector<const char*> p;
        for (auto& s : v) p.push_back(s.c_str());
        g_key_file_set_string_list(k, group, key, p.data(), p.size());
    };
    for (int i = 0; i < NUM_IN; ++i) {
        put("patch", kInputId[i], app->patchIn[i]);
        g_key_file_set_integer(k, "source", kInputId[i], app->sourceKind[i]);
        g_key_file_set_double(k, "trim_db", kInputId[i], app->trimDb[i]);
    }
    for (int i = 0; i < NUM_OUT; ++i) put("patch", kOutputId[i], app->patchOut[i]);
    g_key_file_set_double(k, "setup", "latency_offset_ms", app->latencyOffsetMs);
    if (app->tape && !app->tape->path.empty())
        g_key_file_set_string(k, "setup", "tape", app->tape->path.c_str());
    g_key_file_save_to_file(k, configPath().c_str(), nullptr);
    g_key_file_free(k);
}

// What is plugged into each jack, as the app comes out of the box.
void defaultSources() {
    for (int i = 0; i < NUM_IN; ++i) {
        app->sourceKind[i] = i <= IN_XLR_R ? SRC_MIC : i == IN_GUITAR ? SRC_INSTRUMENT : SRC_LINE;
        app->trimDb[i] = 0;
    }
}

std::string loadSettings() {
    defaultSources();
    std::string tapePath;
    GKeyFile* k = g_key_file_new();
    if (g_key_file_load_from_file(k, configPath().c_str(), G_KEY_FILE_NONE, nullptr)) {
        app->firstRun = false;
        for (int i = 0; i < NUM_CTLS; ++i)
            if (g_key_file_has_key(k, "panel", ctlName(i), nullptr))
                app->ctl.set(i, float(g_key_file_get_double(k, "panel", ctlName(i), nullptr)));
        auto get = [&](const char* key, std::vector<std::string>& v) {
            gsize n = 0;
            char** l = g_key_file_get_string_list(k, "patch", key, &n, nullptr);
            v.clear();
            for (gsize j = 0; j < n; ++j) v.emplace_back(l[j]);
            g_strfreev(l);
        };
        for (int i = 0; i < NUM_IN; ++i) {
            get(kInputId[i], app->patchIn[i]);
            if (g_key_file_has_key(k, "source", kInputId[i], nullptr))
                app->sourceKind[i] = g_key_file_get_integer(k, "source", kInputId[i], nullptr);
            app->trimDb[i] = g_key_file_get_double(k, "trim_db", kInputId[i], nullptr);
        }
        for (int i = 0; i < NUM_OUT; ++i) get(kOutputId[i], app->patchOut[i]);
        app->ctl.set(POWER, 1);      // always wake up switched on
        app->latencyOffsetMs = g_key_file_get_double(k, "setup", "latency_offset_ms", nullptr);
        if (char* t = g_key_file_get_string(k, "setup", "tape", nullptr)) { tapePath = t; g_free(t); }
    }
    g_key_file_free(k);
    // The last tape may have just moved with its folder.
    tapeFolder();
    std::error_code ec;
    const size_t at = tapePath.find(kOldTapeDir + std::string("/"));
    if (at != std::string::npos && !std::filesystem::exists(tapePath, ec))
        tapePath.replace(at, std::strlen(kOldTapeDir), kTapeDir);
    return tapePath;
}

// ---------------------------------------------------------------- tapes ----

void message(const std::string& title, const std::string& body) {
    GtkWidget* d = gtk_message_dialog_new(GTK_WINDOW(app->window), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO,
                                          GTK_BUTTONS_OK, "%s", title.c_str());
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", body.c_str());
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

void finishSaving() {
    if (app->saver.joinable()) app->saver.join();
}

// Write the cassette in the deck to disk (in the background unless asked to wait).
void saveTape(bool wait) {
    Tape* t = app->tape.get();
    if (!t || (!t->dirty && !wait)) return;
    if (app->saving && !wait) return;
    finishSaving();
    if (t->path.empty()) {
        if (t->used == 0) return;           // nothing on it yet
        t->path = newTapePath();
    }
    t->dirty = false;
    app->saving = true;
    app->saver = std::thread([t, path = t->path] {
        std::string err;
        if (!t->save(path, err)) { t->dirty = true; app->saveError = err; }
        app->saving = false;
    });
    if (wait) finishSaving();
}

void updateTitle() {
    const std::string n = app->tape->path.empty() ? "Blank tape" : baseName(app->tape->path);
    char sub[160];
    std::snprintf(sub, sizeof sub, "%s  ·  C-%d  ·  %.1f min%s", n.c_str(), app->tape->type,
                  Tape::seconds(app->tape->type) / 60.0, app->tape->protect ? "  ·  write protected" : "");
    if (app->header) gtk_header_bar_set_subtitle(GTK_HEADER_BAR(app->header), sub);
}

void insertTape(std::unique_ptr<Tape> t) {
    app->engine->send(CMD_STOP);
    app->audio.suspend();
    if (app->tape && app->tape->used > 0) saveTape(true);
    finishSaving();
    app->tape = std::move(t);
    app->engine->setTape(app->tape.get());
    app->audio.resume();
    app->recLatch = false;
    updateTitle();
}

void newTape(int type) {
    auto t = std::make_unique<Tape>();
    t->create(type);
    insertTape(std::move(t));
}

bool loadTapeFile(const std::string& path) {
    auto t = std::make_unique<Tape>();
    std::string err;
    if (!t->load(path, err)) { message("That cassette would not load", path + "\n" + err); return false; }
    insertTape(std::move(t));
    return true;
}

std::string chooseFile(const char* title, GtkFileChooserAction action, const std::string& folder,
                       const std::string& name, const char* pattern, const char* patternName) {
    GtkFileChooserNative* d = gtk_file_chooser_native_new(title, GTK_WINDOW(app->window), action, nullptr, nullptr);
    GtkFileChooser* c = GTK_FILE_CHOOSER(d);
    gtk_file_chooser_set_current_folder(c, folder.c_str());
    if (action == GTK_FILE_CHOOSER_ACTION_SAVE) {
        gtk_file_chooser_set_current_name(c, name.c_str());
        gtk_file_chooser_set_do_overwrite_confirmation(c, TRUE);
    }
    GtkFileFilter* f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, patternName);
    gtk_file_filter_add_pattern(f, pattern);
    gtk_file_chooser_add_filter(c, f);
    std::string result;
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(d)) == GTK_RESPONSE_ACCEPT)
        if (char* p = gtk_file_chooser_get_filename(c)) { result = p; g_free(p); }
    g_object_unref(d);
    return result;
}

void openTapeDialog() {
    const std::string p = chooseFile("Insert a cassette", GTK_FILE_CHOOSER_ACTION_OPEN, tapeFolder(), "", "*.p414",
                                     "PORTADAW tapes (*.p414)");
    if (!p.empty()) loadTapeFile(p);
}

void saveTapeAsDialog() {
    app->engine->send(CMD_STOP);
    std::string p = chooseFile("Label this cassette", GTK_FILE_CHOOSER_ACTION_SAVE, tapeFolder(),
                               (app->tape->path.empty() ? std::string("My Tape") : baseName(app->tape->path)) + ".p414",
                               "*.p414", "PORTADAW tapes (*.p414)");
    if (p.empty()) return;
    if (p.size() < 5 || p.substr(p.size() - 5) != ".p414") p += ".p414";
    finishSaving();
    app->tape->path = p;
    app->tape->dirty = true;
    saveTape(true);
    updateTitle();
}

// ---------------------------------------------------------- eject = export --

struct RenderJob {
    StereoMix mix;
    std::atomic<double> progress{0};
    std::atomic<bool> done{false};
};

void ejectDialog() {
    app->engine->send(CMD_STOP);
    app->recLatch = false;
    g_usleep(30000);

    GtkWidget* d = gtk_dialog_new_with_buttons("Eject: mix down to stereo", GTK_WINDOW(app->window), GTK_DIALOG_MODAL,
                                               "_Cancel", GTK_RESPONSE_CANCEL, "_Export…", GTK_RESPONSE_OK, nullptr);
    GtkWidget* box = gtk_dialog_get_content_area(GTK_DIALOG(d));
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_box_set_spacing(GTK_BOX(box), 8);

    const double tapeSecs = app->tape->used / kTapeRate;
    const double capSecs = double(app->capture.frames.load()) / app->capture.sampleRate;
    char a[200], b[200];
    std::snprintf(a, sizeof a, "Whole tape (%d:%02d) through the mixer as it is set now", int(tapeSecs) / 60, int(tapeSecs) % 60);
    std::snprintf(b, sizeof b, "Last playback pass (%d:%02d), with every fader and knob move you made",
                  int(capSecs) / 60, int(capSecs) % 60);
    GtkWidget* whole = gtk_radio_button_new_with_label(nullptr, a);
    GtkWidget* last = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(whole), b);
    gtk_widget_set_sensitive(whole, tapeSecs > 0.2);
    gtk_widget_set_sensitive(last, capSecs > 0.5);
    if (capSecs > 0.5) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(last), TRUE);
    gtk_box_pack_start(GTK_BOX(box), whole, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), last, FALSE, FALSE, 0);

    GtkWidget* fmt = gtk_combo_box_text_new();
    for (const char* s : {"WAV, 24-bit", "WAV, 16-bit", "FLAC, 24-bit", "MP3"})
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(fmt), s);
    gtk_combo_box_set_active(GTK_COMBO_BOX(fmt), 0);
    gtk_box_pack_start(GTK_BOX(box), fmt, FALSE, FALSE, 0);
    GtkWidget* norm = gtk_check_button_new_with_label("Raise the level so the loudest peak is -1 dBFS");
    gtk_box_pack_start(GTK_BOX(box), norm, FALSE, FALSE, 0);
    GtkWidget* hint = gtk_label_new("The whole-tape mix uses the INPUT, fader, EQ, PAN and MASTER settings you see.\n"
                                    "Set INPUT to TAPE on the channels you want in the mix.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(hint), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), hint, FALSE, FALSE, 0);
    GtkWidget* other = gtk_dialog_add_button(GTK_DIALOG(d), "Change _tape…", 1);
    (void)other;
    gtk_widget_show_all(d);

    const int resp = gtk_dialog_run(GTK_DIALOG(d));
    const bool useLast = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(last)) && capSecs > 0.5;
    const auto format = static_cast<ExportFormat>(gtk_combo_box_get_active(GTK_COMBO_BOX(fmt)));
    const bool normalise = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(norm));
    gtk_widget_destroy(d);
    if (resp == 1) { openTapeDialog(); return; }
    if (resp != GTK_RESPONSE_OK) return;
    if (!useLast && tapeSecs <= 0.2) { message("Nothing to mix yet", "The tape is blank."); return; }

    static const char* ext[] = {".wav", ".wav", ".flac", ".mp3"};
    const char* music = g_get_user_special_dir(G_USER_DIRECTORY_MUSIC);
    const std::string stem = app->tape->path.empty() ? "Mixdown" : baseName(app->tape->path) + " mix";
    std::string pattern = std::string("*") + ext[format];
    std::string path = chooseFile("Export the stereo mix", GTK_FILE_CHOOSER_ACTION_SAVE, music ? music : g_get_home_dir(),
                                  stem + ext[format], pattern.c_str(), "Audio files");
    if (path.empty()) return;
    const std::string e = ext[format];
    if (path.size() < e.size() || path.substr(path.size() - e.size()) != e) path += e;

    StereoMix mix;
    if (useLast) {
        mix = captureToMix(app->capture);
    } else {
        RenderJob job;
        const int rate = app->audio.running() ? app->audio.sampleRate() : 48000;
        GtkWidget* p = gtk_dialog_new();
        gtk_window_set_title(GTK_WINDOW(p), "Mixing down…");
        gtk_window_set_transient_for(GTK_WINDOW(p), GTK_WINDOW(app->window));
        gtk_window_set_modal(GTK_WINDOW(p), TRUE);
        gtk_window_set_deletable(GTK_WINDOW(p), FALSE);
        GtkWidget* bar = gtk_progress_bar_new();
        gtk_widget_set_size_request(bar, 340, -1);
        gtk_container_set_border_width(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(p))), 18);
        gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(p))), bar, FALSE, FALSE, 0);
        g_signal_connect(p, "delete-event", G_CALLBACK(gtk_true), nullptr);
        gtk_widget_show_all(p);
        app->rendering = true;
        std::thread worker([&] {
            job.mix = renderMixdown(app->ctl, *app->tape, rate, [&](double f) { job.progress = f; });
            job.done = true;
        });
        while (!job.done) {
            gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(bar), job.progress);
            while (gtk_events_pending()) gtk_main_iteration();
            g_usleep(15000);
        }
        worker.join();
        app->rendering = false;
        gtk_widget_destroy(p);
        mix = std::move(job.mix);
    }
    std::string err;
    if (writeStereo(path, mix, format, normalise, err)) message("Mixdown saved", path);
    else message("Could not export", err);
}

// ------------------------------------------------------------- patching ----

struct PatchAction { bool input; int jack; std::string port; int value; int what; };
enum { P_SET, P_TOGGLE, P_NONE, P_KIND, P_TRIM };

void onPatchItem(GtkWidget* item, gpointer data) {
    auto* a = static_cast<PatchAction*>(data);
    const bool active = !GTK_IS_CHECK_MENU_ITEM(item) || gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(item));
    switch (a->what) {
        case P_SET:
            if (active) { app->audio.disconnectAll(a->input, a->jack); app->audio.connect(a->input, a->jack, a->port); }
            break;
        case P_TOGGLE:
            if (active) app->audio.connect(a->input, a->jack, a->port);
            else app->audio.disconnect(a->input, a->jack, a->port);
            break;
        case P_NONE: app->audio.disconnectAll(a->input, a->jack); break;
        case P_KIND: if (active) app->sourceKind[a->jack] = a->value; applyInputGains(); break;
        case P_TRIM: if (active) app->trimDb[a->jack] = a->value; applyInputGains(); break;
    }
    rememberPatch();
    gtk_widget_queue_draw(app->area);
}

void addItem(GtkWidget* menu, GtkWidget* item, PatchAction a) {
    auto* copy = new PatchAction(std::move(a));
    g_signal_connect_data(item, GTK_IS_CHECK_MENU_ITEM(item) ? "toggled" : "activate", G_CALLBACK(onPatchItem), copy,
                          [](gpointer p, GClosure*) { delete static_cast<PatchAction*>(p); }, GConnectFlags(0));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
}

void header(GtkWidget* menu, const char* text) {
    GtkWidget* i = gtk_menu_item_new_with_label(text);
    gtk_widget_set_sensitive(i, FALSE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), i);
}

void popup(GtkWidget* menu, const GdkEvent* event) {
    gtk_menu_attach_to_widget(GTK_MENU(menu), app->area, nullptr);
    g_signal_connect(menu, "selection-done", G_CALLBACK(gtk_widget_destroy), nullptr);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), event);
}

void jackMenu(bool input, int jack, const GdkEvent* event) {
    GtkWidget* menu = gtk_menu_new();
    header(menu, input ? kInputLabel[jack] : kOutputLabel[jack]);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    if (!app->audio.running()) header(menu, "No audio server");
    const auto ports = input ? app->audio.sources() : app->audio.sinks();
    const auto cur = app->audio.connections(input, jack);
    auto has = [&](const std::string& p) { return std::find(cur.begin(), cur.end(), p) != cur.end(); };

    GtkWidget* none = gtk_menu_item_new_with_label("Unplug");
    gtk_widget_set_sensitive(none, !cur.empty());
    addItem(menu, none, {input, jack, "", 0, P_NONE});
    for (const auto& p : ports) {
        GtkWidget* i = gtk_check_menu_item_new_with_label(p.c_str());
        gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(i), input);
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(i), has(p));
        addItem(menu, i, {input, jack, p, 0, input ? P_SET : P_TOGGLE});
    }
    if (input) {
        if (jack <= IN_GUITAR) {
            gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
            header(menu, "What is plugged in?");
            const char* kinds[] = {"Microphone (needs TRIM up)", "Line-level source (TRIM down)", "Instrument / pickup"};
            for (int k = 0; k < 3; ++k) {
                GtkWidget* i = gtk_check_menu_item_new_with_label(kinds[k]);
                gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(i), TRUE);
                gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(i), app->sourceKind[jack] == k);
                addItem(menu, i, {input, jack, "", k, P_KIND});
            }
        }
        GtkWidget* sub = gtk_menu_new();
        for (int db = -18; db <= 18; db += 6) {
            char s[32];
            std::snprintf(s, sizeof s, "%+d dB", db);
            GtkWidget* i = gtk_check_menu_item_new_with_label(s);
            gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(i), TRUE);
            gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(i), int(app->trimDb[jack]) == db);
            addItem(sub, i, {input, jack, "", db, P_TRIM});
        }
        GtkWidget* t = gtk_menu_item_new_with_label("Source level correction");
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(t), sub);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), t);
    }
    gtk_widget_show_all(menu);
    popup(menu, event);
}

std::string deviceOf(const std::string& port) {
    const size_t c = port.rfind(':');
    return c == std::string::npos ? port : port.substr(0, c);
}

// Plug a whole interface in: its inputs to MIC/LINE 1-4, its outputs to PHONES
// (or LINE OUT / MON OUT when it has more than two).
void patchDevice(const std::string& inDev, const std::string& outDev) {
    if (!inDev.empty()) {
        std::vector<std::string> p;
        for (auto& s : app->audio.sources())
            if (deviceOf(s) == inDev && s.find(":monitor") == std::string::npos) p.push_back(s);
        for (int i = 0; i < 4; ++i) {
            app->audio.disconnectAll(true, IN_ML1 + i);
            if (i < int(p.size())) app->audio.connect(true, IN_ML1 + i, p[i]);
        }
    }
    if (!outDev.empty()) {
        std::vector<std::string> p;
        for (auto& s : app->audio.sinks())
            if (deviceOf(s) == outDev) p.push_back(s);
        for (int o : {OUT_PHONES_L, OUT_PHONES_R}) app->audio.disconnectAll(false, o);
        if (p.size() >= 1) app->audio.connect(false, OUT_PHONES_L, p[0]);
        if (p.size() >= 2) app->audio.connect(false, OUT_PHONES_R, p[1]);
    }
    rememberPatch();
}

std::string defaultDevice(const char* which) {
    char* out = nullptr;
    const std::string cmd = std::string("wpctl inspect ") + which;
    std::string r;
    if (g_spawn_command_line_sync(cmd.c_str(), &out, nullptr, nullptr, nullptr) && out) {
        const char* p = std::strstr(out, "node.description = \"");
        if (p) {
            p += std::strlen("node.description = \"");
            const char* e = std::strchr(p, '"');
            if (e) r.assign(p, e);
        }
    }
    g_free(out);
    return r;
}

void autoPatch() {
    auto pick = [](const std::vector<std::string>& ports, const std::string& want) {
        for (auto& p : ports)
            if (!want.empty() && deviceOf(p) == want) return want;
        for (auto& p : ports)
            if (p.find(":capture") != std::string::npos || p.find(":playback") != std::string::npos) return deviceOf(p);
        return std::string();
    };
    patchDevice(pick(app->audio.sources(), defaultDevice("@DEFAULT_AUDIO_SOURCE@")),
                pick(app->audio.sinks(), defaultDevice("@DEFAULT_AUDIO_SINK@")));
}

// Back to the out-of-the-box state: every control, the setup and the patching.
// Saved tapes are left alone; the one in the deck is saved and a blank C-60 goes in.
void factoryReset(bool repatch) {
    newTape(60);
    for (int i = 0; i < NUM_CTLS; ++i) app->ctl.set(i, ctlDefault(i));
    app->ctl.set(POWER, 1);
    defaultSources();
    applyInputGains();
    app->latencyOffsetMs = 0;
    app->sinceLatency = 1e9;
    app->noTrackNote = 0;
    if (app->audio.running()) {
        for (int i = 0; i < NUM_IN; ++i) app->audio.disconnectAll(true, i);
        for (int i = 0; i < NUM_OUT; ++i) app->audio.disconnectAll(false, i);
        if (repatch) autoPatch();
        rememberPatch();
    } else {
        for (auto& p : app->patchIn) p.clear();
        for (auto& p : app->patchOut) p.clear();
    }
    saveSettings();
}

void factoryResetDialog() {
    GtkWidget* d = gtk_message_dialog_new(GTK_WINDOW(app->window), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
                                          GTK_BUTTONS_NONE, "Factory reset?");
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s",
        "Every knob, fader and switch, the patching and all setup go back to how they were out of the box, "
        "and a new blank C-60 goes in the deck.\n\nYour recorded tapes are kept.");
    gtk_dialog_add_buttons(GTK_DIALOG(d), "_Cancel", GTK_RESPONSE_CANCEL, "_Reset", GTK_RESPONSE_ACCEPT, nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
    const int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r == GTK_RESPONSE_ACCEPT) factoryReset(true);
}

void patchBayDialog() {
    if (!app->audio.running()) { message("No audio server", "PipeWire (or JACK) is not running."); return; }
    GtkWidget* d = gtk_dialog_new_with_buttons("Patch bay", GTK_WINDOW(app->window), GTK_DIALOG_MODAL, "_Close",
                                               GTK_RESPONSE_CLOSE, nullptr);
    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 14);
    const auto srcs = app->audio.sources();
    const auto snks = app->audio.sinks();

    auto addRow = [&](int col, int row, bool input, int jack) {
        GtkWidget* l = gtk_label_new(input ? kInputLabel[jack] : kOutputLabel[jack]);
        gtk_label_set_xalign(GTK_LABEL(l), 1);
        GtkWidget* c = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(c), "— not connected —");
        const auto& list = input ? srcs : snks;
        const auto cur = app->audio.connections(input, jack);
        int sel = 0;
        for (size_t i = 0; i < list.size(); ++i) {
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(c), list[i].c_str());
            if (!cur.empty() && cur[0] == list[i]) sel = int(i) + 1;
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(c), sel);
        g_object_set_data(G_OBJECT(c), "input", GINT_TO_POINTER(input));
        g_object_set_data(G_OBJECT(c), "jack", GINT_TO_POINTER(jack));
        g_signal_connect(c, "changed", G_CALLBACK(+[](GtkComboBox* cb, gpointer) {
            const bool in = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(cb), "input"));
            const int j = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(cb), "jack"));
            app->audio.disconnectAll(in, j);
            if (gtk_combo_box_get_active(cb) > 0) {
                char* t = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(cb));
                if (t) app->audio.connect(in, j, t);
                g_free(t);
            }
            rememberPatch();
        }), nullptr);
        gtk_grid_attach(GTK_GRID(grid), l, col, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), c, col + 1, row, 1, 1);
    };
    for (int i = 0; i < NUM_IN; ++i) addRow(0, i, true, i);
    for (int i = 0; i < NUM_OUT; ++i) addRow(2, i, false, i);

    GtkWidget* note = gtk_label_new("Tip: click any jack on the recorder to patch just that one.\n"
                                    "Set PHONES to your speakers or headphones.\n"
                                    "There is no phantom power, as on the original.");
    gtk_label_set_xalign(GTK_LABEL(note), 0);
    gtk_grid_attach(GTK_GRID(grid), note, 2, NUM_OUT, 2, NUM_IN - NUM_OUT);
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(d))), grid);
    gtk_widget_show_all(d);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    rememberPatch();
}

void latencyDialog() {
    GtkWidget* d = gtk_dialog_new_with_buttons("Overdub timing", GTK_WINDOW(app->window), GTK_DIALOG_MODAL, "_Cancel",
                                               GTK_RESPONSE_CANCEL, "_OK", GTK_RESPONSE_OK, nullptr);
    GtkWidget* box = gtk_dialog_get_content_area(GTK_DIALOG(d));
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_box_set_spacing(GTK_BOX(box), 8);
    char s[300];
    const int rate = app->audio.running() ? app->audio.sampleRate() : 48000;
    std::snprintf(s, sizeof s,
                  "The audio server reports %.1f ms of round-trip delay, and overdubs are shifted to match.\n"
                  "If new takes still land late, raise this; if early, lower it.",
                  app->audio.latency() * 1000.0 / rate);
    GtkWidget* l = gtk_label_new(s);
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    GtkWidget* spin = gtk_spin_button_new_with_range(-50, 200, 0.5);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), app->latencyOffsetMs);
    gtk_box_pack_start(GTK_BOX(box), spin, FALSE, FALSE, 0);
    gtk_widget_show_all(d);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) app->latencyOffsetMs = gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin));
    gtk_widget_destroy(d);
    app->sinceLatency = 1e9;
}

// The operation manual is shipped with the program: inside the downloadable bundle, or in docs/ when the
// program is run from its folder.
std::string manualPath() {
    const char* name = "PORTADAW 414 MKII Operation Manual.pdf";
    std::vector<std::filesystem::path> dirs;
    if (const char* appdir = getenv("APPDIR")) dirs.push_back(std::filesystem::path(appdir) / "usr/share/doc/portadaw414");
    std::error_code ec;
    auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec) {
        dirs.push_back(exe.parent_path() / "../share/doc/portadaw414");
        dirs.push_back(exe.parent_path() / "../docs");
    }
    for (const auto& d : dirs) {
        auto f = d / name;
        if (std::filesystem::exists(f, ec)) return std::filesystem::weakly_canonical(f, ec).string();
    }
    return "";
}

void openManual() {
    std::string path = manualPath();
    if (path.empty()) {
        message("Operation manual", "The manual was not found next to the program.");
        return;
    }
    gchar* uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    GError* err = nullptr;
    if (!uri || !g_app_info_launch_default_for_uri(uri, nullptr, &err)) {
        message("Operation manual", std::string("No program opened the manual. It is at:\n") + path);
        if (err) g_error_free(err);
    }
    g_free(uri);
}

void guideDialog() {
    message("Quick guide",
            "PATCH: click a jack (MIC/LINE IN, PHONES, the rear panel) and pick an interface channel.\n\n"
            "MOUSE: drag knobs and sliders up and down, or scroll. Shift makes it fine. Double-click resets.\n\n"
            "RECORD: set INPUT to MIC/LINE, set RECORD FUNCTION (number = that channel only, L/R = stereo mix), "
            "raise TRIM and the fader, then press RECORD and PLAY.\n\n"
            "MONITOR: press L-R, turn the monitor knob up. To hear the tape while overdubbing, set the small "
            "switch to TAPE CUE, press the lowest MONITOR button and use the EFFECT 2/TAPE CUE knobs.\n\n"
            "BOUNCE: INPUT to TAPE, PAN to one side, set the destination track to that side (L or R), record.\n\n"
            "RESET: the small hole on the rear strip is a factory reset. It asks first; saved tapes are kept.\n\n"
            "EJECT: exports the stereo mix.\n\n"
            "KEYS: Space play/stop · R record · P pause · Left/Right wind · F punch in/out (footswitch) · E eject.");
}

// -------------------------------------------------------------- layout -----

void buildWidgets() {
    auto& w = app->widgets;
    w.clear();
    const double chx[4] = {218, 383, 548, 712};
    for (int c = 0; c < 4; ++c) {
        const double x = chx[c];
        w.push_back({KNOB, chCtl(c, EQ_HIGH), x, 553, 66, 66, 0});
        w.push_back({KNOB, chCtl(c, EQ_LOW), x, 636, 66, 66, 0});
        w.push_back({KNOB, chCtl(c, EFF1), x - 2, 722, 66, 66, 1});
        w.push_back({KNOB, chCtl(c, EFF2), x - 2, 805, 66, 66, 1});
        w.push_back({KNOB, chCtl(c, PAN), x - 3, 892, 66, 66, 2});
        w.push_back({SWITCH_V, chCtl(c, REC_FN), x + 81, 866, 34, 60});
        w.push_back({SWITCH_V, chCtl(c, INPUT_SEL), x - 4, 986, 34, 60});
        w.push_back({TRIM_W, chCtl(c, TRIM), x - 7, 1128, 40, 170});
        w.push_back({FADER_W, chCtl(c, FADER), x + 66, 1083, 60, 234});
    }
    w.push_back({KNOB, ST56_LEVEL, 878, 565, 66, 66, 3});
    w.push_back({KNOB, ST78_LEVEL, 1043, 565, 66, 66, 3});
    w.push_back({KNOB, MONITOR_LEVEL, 1043, 698, 66, 66, 3});
    w.push_back({PUSH, MON_LR, 959, 647, 36, 36});
    w.push_back({PUSH, MON_EFF1, 959, 693, 36, 36});
    w.push_back({PUSH, MON_EFF2, 959, 740, 36, 36});
    w.push_back({SWITCH_V, DBX_SW, 1125, 592, 30, 64});
    w.push_back({SWITCH_V, ZERO_RETURN, 1125, 700, 30, 46});
    w.push_back({SWITCH_H, E2_SELECT, 873, 833, 58, 28});
    w.push_back({PITCH_W, PITCH, 1389, 618, 104, 104});
    w.push_back({FADER_W, MASTER, 940, 1058, 60, 260});

    w.push_back({KEY, K_RECORD, 1056, 1252, 62, 74});
    w.push_back({KEY, K_PLAY, 1125, 1252, 62, 74});
    w.push_back({KEY, K_REW, 1194, 1252, 62, 74});
    w.push_back({KEY, K_FFWD, 1263, 1252, 62, 74});
    w.push_back({KEY, K_STOP, 1332, 1252, 62, 74});
    w.push_back({KEY, K_PAUSE, 1401, 1252, 62, 74});
    w.push_back({KEY, K_EJECT, 1482, 1252, 62, 74});

    w.push_back({BUTTON_W, B_COUNTER, 1289, 711, 30, 30});
    w.push_back({BUTTON_W, B_DOOR, 1270, 952, 500, 270});

    // Rear panel strip.
    w.push_back({SWITCH_H, POWER, 215, 390, 50, 28});
    w.push_back({JACK, IN_XLR_L, 352, 390, 34, 34});
    w.push_back({JACK, IN_XLR_R, 410, 390, 34, 34});
    w.push_back({JACK, IN_GUITAR, 535, 390, 34, 34});
    w.push_back({KNOB, GUITAR_TRIM, 605, 390, 42, 42, 2});
    w.push_back({BUTTON_W, B_PATCHBAY, 1390, 390, 150, 34});
    w.push_back({BUTTON_W, B_RESET, 1288, 390, 24, 24});

    auto jack = [&](bool out, int id, double x, double y) { w.push_back({JACK, id, x, y, 30, 30, 0, out}); };
    jack(false, IN_SUB_L, 228, 446); jack(false, IN_SUB_R, 290, 446);
    jack(true, OUT_SYNC, 379, 446);
    jack(true, OUT_LINE_L, 462, 446); jack(true, OUT_LINE_R, 522, 446);
    jack(true, OUT_MON_L, 597, 446); jack(true, OUT_MON_R, 653, 446);
    jack(true, OUT_FX1, 846, 446); jack(true, OUT_FX2, 946, 446);
    jack(false, IN_ST56L, 1025, 446); jack(false, IN_ST56R, 1059, 446);
    jack(false, IN_ST78L, 1134, 446); jack(false, IN_ST78R, 1168, 446);
    for (int c = 0; c < 4; ++c) jack(false, IN_ML1 + c, chx[c] - 48, 1263);
    jack(true, OUT_PHONES_L, 797, 1263); jack(true, OUT_PHONES_R, 828, 1263);
    w.push_back({BUTTON_W, 99, 893, 1263, 40, 30});   // REMOTE PUNCH IN/OUT
}

// ------------------------------------------------------------- drawing -----

void rgb(cairo_t* cr, int hex, double a = 1) {
    cairo_set_source_rgba(cr, ((hex >> 16) & 255) / 255.0, ((hex >> 8) & 255) / 255.0, (hex & 255) / 255.0, a);
}

void rrect(cairo_t* cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
    cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
    cairo_arc(cr, x + r, y + r, r, kPi, 1.5 * kPi);
    cairo_close_path(cr);
}

void box(cairo_t* cr, double x, double y, double w, double h, double r, int colour, double a = 1) {
    rrect(cr, x, y, w, h, r);
    rgb(cr, colour, a);
    cairo_fill(cr);
}

// align: 0 left, 0.5 centre, 1 right
void text(cairo_t* cr, double x, double y, const char* s, double size, double align = 0, int colour = 0xdfe8ee,
          bool bold = true, bool italic = false) {
    cairo_select_font_face(cr, "Sans", italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    cairo_move_to(cr, x - e.x_advance * align, y);
    rgb(cr, colour);
    cairo_show_text(cr, s);
}

void line(cairo_t* cr, double x1, double y1, double x2, double y2, int colour, double width = 1.5) {
    rgb(cr, colour);
    cairo_set_line_width(cr, width);
    cairo_move_to(cr, x1, y1);
    cairo_line_to(cr, x2, y2);
    cairo_stroke(cr);
}

void disc(cairo_t* cr, double x, double y, double r, int colour) {
    cairo_arc(cr, x, y, r, 0, 2 * kPi);
    rgb(cr, colour);
    cairo_fill(cr);
}

void led(cairo_t* cr, double x, double y, double w, double h, bool on, int colour) {
    if (on) {
        box(cr, x - w / 2 - 3, y - h / 2 - 3, w + 6, h + 6, 5, colour, 0.28);
        box(cr, x - w / 2, y - h / 2, w, h, 2, colour);
    } else {
        box(cr, x - w / 2, y - h / 2, w, h, 2, 0x3a3f45);
    }
}

void drawKnob(cairo_t* cr, const Widget& w, double v) {
    static const int cap[] = {0x6f9fd8, 0x3fb8a4, 0x2e3338, 0xe79a3c};
    const double r = w.w * 0.40;
    for (int i = 0; i <= 10; ++i) {
        const double a = (-225 + 27.0 * i) * kPi / 180;
        line(cr, w.x + std::cos(a) * (r + 4), w.y + std::sin(a) * (r + 4), w.x + std::cos(a) * (r + 9),
             w.y + std::sin(a) * (r + 9), 0xc8d4dd, 1.2);
    }
    disc(cr, w.x + 2, w.y + 3, r + 2, 0x1c2b3a);
    disc(cr, w.x, w.y, r, 0x2b3137);
    for (int i = 0; i < 28; ++i) {                       // knurling
        const double a = i * 2 * kPi / 28 + v * 4.7;
        line(cr, w.x + std::cos(a) * r * 0.74, w.y + std::sin(a) * r * 0.74, w.x + std::cos(a) * r * 0.97,
             w.y + std::sin(a) * r * 0.97, 0x565e66, 1.6);
    }
    disc(cr, w.x, w.y, r * 0.66, 0xd5d8d6);
    disc(cr, w.x, w.y, r * 0.50, cap[w.colour]);
    const double a = (-225 + 270 * v) * kPi / 180;
    line(cr, w.x + std::cos(a) * r * 0.12, w.y + std::sin(a) * r * 0.12, w.x + std::cos(a) * r * 0.96,
         w.y + std::sin(a) * r * 0.96, 0xffffff, 3.2);
}

void drawFader(cairo_t* cr, const Widget& w, double v) {
    const bool master = w.id == MASTER;
    const double top = master ? 943 : 990, bottom = master ? 1173 : 1165;
    const double slotTop = top - (master ? 14 : 18), slotBot = bottom + 26;
    box(cr, w.x - 26, slotTop - 4, 52, slotBot - slotTop + 8, 3, 0x2c5071);
    box(cr, w.x - 7, slotTop, 14, slotBot - slotTop, 3, 0x0d1116);
    for (int i = 0; i <= 10; ++i) {
        const double y = bottom - (bottom - top) * i / 10.0;
        char s[4];
        std::snprintf(s, sizeof s, "%d", i);
        text(cr, w.x - 40, y + 4, s, 10, 1);
        line(cr, w.x - 37, y, w.x - 30, y, 0xc8d4dd, 1.2);
    }
    box(cr, w.x - 39, bottom - (bottom - top) * 0.8, 8, (bottom - top) * 0.1, 1, 0xc8d4dd, 0.45);   // 7..8
    const double y = bottom - (bottom - top) * v;
    box(cr, w.x - 18, y - 27, 40, 60, 4, 0x14202c, 0.45);
    box(cr, w.x - 20, y - 30, 40, 60, 4, 0xd9d8ce);
    for (int i = -3; i <= 3; ++i)
        line(cr, w.x - 19, y + i * 8, w.x + 19, y + i * 8, i == 0 ? 0xc0392b : 0xaaa99f, i == 0 ? 3 : 2);
}

void drawTrim(cairo_t* cr, const Widget& w, double v) {
    const double top = 1090, bottom = 1180;          // cap centre at MIC / LINE
    box(cr, w.x - 8, 1040, 16, 172, 3, 0x0d1116);
    text(cr, w.x - 15, top + 14, "MIC", 9, 1);
    text(cr, w.x - 15, bottom + 2, "LINE", 9, 1);
    text(cr, w.x - 12, 1208, "TRIM", 9, 1);
    for (int i = 1; i < 10; ++i)
        line(cr, w.x - 14, top + 17 + (bottom - top - 20) * i / 10.0, w.x - 11, top + 17 + (bottom - top - 20) * i / 10.0,
             0xc8d4dd, 1);
    const double y = bottom - (bottom - top) * v;
    box(cr, w.x - 7, y - 30, 14, 60, 3, 0xe4e3da);
    line(cr, w.x, y - 24, w.x, y + 24, 0xa9a89e, 2);
}

void drawSwitch(cairo_t* cr, const Widget& w, int pos, int count) {
    const bool vert = w.kind == SWITCH_V;
    const double len = vert ? w.h : w.w, th = vert ? w.w * 0.55 : w.h * 0.62;
    if (vert) box(cr, w.x - th / 2, w.y - len / 2, th, len, 3, 0x14191f);
    else box(cr, w.x - len / 2, w.y - th / 2, len, th, 3, 0x14191f);
    const double cap = len / count + 6;
    const double at = -len / 2 + 2 + (len - 4 - cap) * (count > 1 ? double(pos) / (count - 1) : 0);
    if (vert) {
        box(cr, w.x - th / 2 + 2, w.y + at, th - 4, cap, 2, 0xe4e3da);
        for (int i = 1; i < 4; ++i)
            line(cr, w.x - th / 2 + 3, w.y + at + cap * i / 4, w.x + th / 2 - 3, w.y + at + cap * i / 4, 0x8d8c84, 1.2);
    } else {
        box(cr, w.x + at, w.y - th / 2 + 2, cap, th - 4, 2, 0xe4e3da);
        for (int i = 1; i < 4; ++i)
            line(cr, w.x + at + cap * i / 4, w.y - th / 2 + 3, w.x + at + cap * i / 4, w.y + th / 2 - 3, 0x8d8c84, 1.2);
    }
}

int switchPositions(int ctl) { return ctl == ZERO_RETURN || ctl == E2_SELECT || ctl == POWER ? 2 : 3; }

// Which physical slot the lever is in (0 = top / left).
int switchSlot(int ctl, int value) {
    if (ctl == ZERO_RETURN) return value ? 0 : 1;     // ON is up
    if (ctl == POWER) return value ? 1 : 0;
    return value;
}
int slotValue(int ctl, int slot) {
    if (ctl == ZERO_RETURN) return slot == 0 ? 1 : 0;
    if (ctl == POWER) return slot == 1 ? 1 : 0;
    return slot;
}

void drawJack(cairo_t* cr, const Widget& w) {
    const bool live = app->audio.running() && !app->audio.connections(!w.output, w.id).empty();
    const bool xlr = !w.output && (w.id == IN_XLR_L || w.id == IN_XLR_R);
    const double r = xlr ? 15 : 10;
    disc(cr, w.x, w.y, r + 2, 0x9fb3c2);
    disc(cr, w.x, w.y, r, 0x161b21);
    if (xlr && !live)
        for (int i = 0; i < 3; ++i) disc(cr, w.x + 6 * std::cos(i * 2.1 - 1.57), w.y + 6 * std::sin(i * 2.1 - 1.57), 2, 0x8b97a2);
    if (live) {                                          // a plug with a lead
        disc(cr, w.x, w.y, r - 1, w.output ? 0xc0392b : 0xd8b13a);
        disc(cr, w.x, w.y, r - 6, 0x23282e);
    }
}

void drawStaticPanel(cairo_t* cr) {
    // body
    box(cr, VX + 2, VY + 4, VW - 4, VH - 8, 20, 0x33597c);
    box(cr, 112, 418, 1420, 82, 26, 0x3f6a90);                 // rear hump
    box(cr, 112, 498, 1418, 792, 8, 0x46729a);                 // deck
    line(cr, 120, 500, 1526, 500, 0x2b4a68, 3);
    box(cr, 118, 368, 1404, 46, 8, 0x2f506f);                  // rear connector strip

    // rear strip legends
    text(cr, 150, 395, "POWER", 11);
    text(cr, 323, 395, "L", 11, 0.5);
    text(cr, 381, 388, "XLR", 9, 0.5); text(cr, 381, 401, "IN", 9, 0.5);
    text(cr, 440, 395, "R", 11, 0.5);
    text(cr, 514, 395, "GUITAR IN", 11, 1);
    text(cr, 640, 395, "TRIM", 10, 0);
    text(cr, 760, 395, "rear panel  ·  click any jack to patch it", 11, 0, 0x9fb7ca, false);
    // The paper-clip hole.
    text(cr, 1272, 394, "RESET", 10, 1);
    disc(cr, 1288, 390, 8, 0x8fa3b5);
    disc(cr, 1288, 390, 6, 0x1a2531);
    disc(cr, 1288, 390, 3, 0x05070a);

    // hump legends
    auto two = [&](double x, const char* a, const char* b) { text(cr, x, 473, a, 10, 0.5); text(cr, x, 486, b, 10, 0.5); };
    text(cr, 228, 480, "L", 10, 0.5); two(260, "SUB", "IN"); text(cr, 290, 480, "R", 10, 0.5);
    two(379, "SYNC", "OUT");
    text(cr, 462, 480, "L", 10, 0.5); two(492, "LINE", "OUT"); text(cr, 522, 480, "R", 10, 0.5);
    text(cr, 597, 480, "L", 10, 0.5); two(625, "MON", "OUT"); text(cr, 653, 480, "R", 10, 0.5);
    two(846, "EFFECT 1", "SEND");
    two(946, "EFFECT 2 SEND/", "TAPE CUE OUT");
    text(cr, 1042, 482, "5-6", 14, 0.5); two(1096, "STEREO", "INPUTS"); text(cr, 1151, 482, "7-8", 14, 0.5);
    rgb(cr, 0xffffff);
    wordmark::draw(cr, 1500, 476, wordmark::makerRuns(17), true);

    // channel legends
    const double chx[4] = {218, 383, 548, 712};
    for (int c = 0; c < 4; ++c) {
        const double x = chx[c], l = x - 56;
        char n[4];
        std::snprintf(n, sizeof n, "%d", c + 1);
        text(cr, x + 57, 524, n, 22, 0.5);
        text(cr, l, 516, "EQ", 9); text(cr, l, 527, "HIGH", 9);
        text(cr, l, 598, "EQ", 9); text(cr, l, 609, "LOW", 9);
        text(cr, l, 683, "EFFECT 1", 9);
        text(cr, l, 765, "EFFECT 2/", 9); text(cr, l, 776, "TAPE", 9); text(cr, l, 787, "CUE", 9);
        text(cr, l, 860, "PAN", 9);
        text(cr, x - 36, 932, "L", 9, 0.5); text(cr, x + 30, 932, "R", 9, 0.5);
        box(cr, x + 72, 505, 22, 296, 3, 0x121820);            // meter slot
        const char* lv[5] = {"+6", "+3", "0", "-5", "-10"};
        const double ly[5] = {556, 592, 629, 668, 706};
        for (int i = 0; i < 5; ++i) text(cr, x + 68, ly[i] + 3, lv[i], 9, 1);
        text(cr, x + 68, 775, "REC", 9, 1);
        text(cr, x + 62, 853, n, 9, 1);
        text(cr, x + 62, 869, "SAFE", 9, 1);
        text(cr, x + 62, 885, (c & 1) ? "R" : "L", 9, 1);
        text(cr, x + 101, 925, "RECORD", 9, 1); text(cr, x + 101, 937, "FUNCTION", 9, 1);
        text(cr, l - 4, 946, "INPUT", 9);
        text(cr, x - 24, 969, "TAPE", 8, 1);
        text(cr, x - 24, 988, "GUITAR", 8, 1);
        text(cr, x - 24, 1007, "MIC/LINE", 8, 1);
        text(cr, x + 22, 1208, n, 20, 0.5);
        text(cr, x - 30, 1247, "MIC/LINE IN", 9, 0.5);
    }
    // stereo, monitor and master
    text(cr, 818, 537, "LEVEL", 9); text(cr, 929, 532, "5-6", 20, 0.5);
    text(cr, 982, 537, "LEVEL", 9); text(cr, 1096, 532, "7-8", 20, 0.5);
    box(cr, 948, 508, 22, 102, 3, 0x3b6288);
    text(cr, 937, 650, "L-R", 9, 1);
    text(cr, 937, 697, "EFFECT 1", 9, 1);
    text(cr, 937, 737, "EFFECT 2/", 9, 1); text(cr, 937, 749, "TAPE CUE", 9, 1);
    text(cr, 983, 650, "MONITOR", 9);
    line(cr, 978, 647, 983, 647, 0xc8d4dd); line(cr, 983, 660, 983, 740, 0xc8d4dd); line(cr, 978, 740, 983, 740, 0xc8d4dd);
    text(cr, 1140, 554, "BDX", 9);
    text(cr, 1142, 574, "SYNC", 9); text(cr, 1142, 595, "ON", 9); text(cr, 1142, 616, "OFF", 9);
    text(cr, 1143, 692, "ON", 9); text(cr, 1143, 715, "OFF", 9);
    text(cr, 1112, 737, "ZERO", 9); text(cr, 1112, 749, "RETURN", 9);
    text(cr, 838, 813, "EFFECT 2", 9, 0.5); text(cr, 907, 813, "TAPE CUE", 9, 0.5);
    text(cr, 871, 1220, "MASTER", 13, 0.5);
    text(cr, 812, 1245, "PHONES", 9, 0.5);
    text(cr, 893, 1234, "REMOTE", 8, 0.5); text(cr, 893, 1244, "PUNCH IN/OUT", 8, 0.5);
    disc(cr, 893, 1263, 10, 0x161b21);
    text(cr, 893, 1281, "key F", 8, 0.5, 0x9fb7ca);

    text(cr, 1241, 551, "POWER", 9, 0.5);
    text(cr, 1389, 533, "PITCH CONTROL", 9, 0.5);
    text(cr, 1330, 687, "−", 14, 0.5); text(cr, 1450, 687, "+", 14, 0.5);
    rgb(cr, 0xe8eef3);
    wordmark::draw(cr, 1500, 800, wordmark::modelRuns(app->opt.noVersion ? "" : PORTADAW_VERSION, 14), false);
    {   // the noise-reduction mark, then the legend after it
        const auto mark = wordmark::noiseRuns(11);
        wordmark::draw(cr, 1030 + wordmark::width(mark, true, 2.4), 1127, mark, true, 2.4, 2.6);
        text(cr, 1030 + wordmark::width(mark, true, 2.4) + 6, 1128.4, "NOISE REDUCTION SYSTEM/HIGH SPEED RECORDING", 11);
    }
    const char* keys[] = {"RECORD", "PLAY", "REW", "F FWD", "STOP", "PAUSE", "EJECT"};
    const double kx[] = {1056, 1125, 1194, 1263, 1332, 1401, 1482};
    for (int i = 0; i < 7; ++i) text(cr, kx[i], 1206, keys[i], 9, 0.5);
}

void drawCassette(cairo_t* cr) {
    const Tape& t = *app->tape;
    box(cr, 1018, 815, 506, 278, 6, 0x0f1b2b);
    box(cr, 1026, 822, 490, 262, 4, 0x1b2c44);
    // shell
    box(cr, 1070, 848, 400, 218, 12, 0x28303b);
    box(cr, 1088, 862, 364, 62, 5, 0xe7e1cf);                  // label
    const std::string name = t.path.empty() ? "" : baseName(t.path);
    cairo_save(cr);
    cairo_rectangle(cr, 1094, 864, 352, 58);
    cairo_clip(cr);
    char type[64];
    std::snprintf(type, sizeof type, "C-%d   HIGH BIAS   TYPE II%s", t.type, t.protect ? "   (tabs out)" : "");
    text(cr, 1100, 884, name.empty() ? "untitled" : name.c_str(), 17, 0, 0x26304a, false, true);
    line(cr, 1096, 892, 1444, 892, 0x9aa0ae, 1);
    text(cr, 1100, 914, type, 11, 0, 0x8a3b2e);
    cairo_restore(cr);
    box(cr, 1128, 936, 284, 76, 36, 0x0d1117);                 // window
    const double pos = app->engine->status.position;
    const double scale = 62 / 0.0265;
    const double rs = std::min(t.radiusSupply(pos) * scale, 62.0), rt = std::min(t.radiusTakeUp(pos) * scale, 62.0);
    cairo_save(cr);
    rrect(cr, 1128, 936, 284, 76, 36);
    cairo_clip(cr);
    disc(cr, 1172, 974, rs, 0x4a3226);
    disc(cr, 1368, 974, rt, 0x4a3226);
    cairo_restore(cr);
    auto hub = [&](double x, double a) {
        disc(cr, x, 974, 24, 0xd9dbd8);
        disc(cr, x, 974, 15, 0x0d1117);
        for (int i = 0; i < 6; ++i) {
            const double q = a + i * kPi / 3;
            line(cr, x + 8 * std::cos(q), 974 + 8 * std::sin(q), x + 16 * std::cos(q), 974 + 16 * std::sin(q), 0xd9dbd8, 4);
        }
    };
    hub(1172, app->reelA);
    hub(1368, app->reelB);
    box(cr, 1236, 950, 68, 48, 3, 0x9ea6ad, 0.5);
    cairo_move_to(cr, 1150, 1066); cairo_line_to(cr, 1172, 1024); cairo_line_to(cr, 1368, 1024);
    cairo_line_to(cr, 1390, 1066); cairo_close_path(cr);
    rgb(cr, 0x1b222c);
    cairo_fill(cr);
    for (double x : {1190.0, 1222.0, 1318.0, 1350.0}) disc(cr, x, 1046, 7, 0x0d1117);
    box(cr, 1250, 1040, 40, 22, 2, 0x6b737c);                  // head
    // smoked door
    box(cr, 1026, 822, 490, 262, 4, 0x1d3d66, 0.20);
    cairo_move_to(cr, 1040, 824); cairo_line_to(cr, 1180, 824); cairo_line_to(cr, 1060, 1082); cairo_line_to(cr, 1030, 1082);
    cairo_close_path(cr);
    rgb(cr, 0xffffff, 0.05);
    cairo_fill(cr);
}

void drawKey(cairo_t* cr, const Widget& w, bool down, bool half) {
    const double dy = down ? 6 : half ? 3 : 0;
    box(cr, w.x - 34, w.y - 40, 68, 84, 3, 0x1a2531);
    const double x = w.x - 30, y = w.y - 36 + dy;
    box(cr, x, y, 60, 72, 3, down ? 0xc9c8bd : 0xe3e2d8);
    box(cr, x, y + 64, 60, 8, 2, 0xb3b2a8);
    const double cx = w.x, cy = w.y - 14 + dy;
    const int ink = 0x55585c;
    auto tri = [&](double ox, int dir) {
        cairo_move_to(cr, cx + ox - 6 * dir, cy - 7);
        cairo_line_to(cr, cx + ox + 6 * dir, cy);
        cairo_line_to(cr, cx + ox - 6 * dir, cy + 7);
        cairo_close_path(cr);
        rgb(cr, ink);
        cairo_set_line_width(cr, 1.6);
        cairo_stroke(cr);
    };
    switch (w.id) {
        case K_RECORD: disc(cr, cx, cy, 8, 0xb53a2e); break;
        case K_PLAY: tri(0, 1); break;
        case K_REW: tri(-7, -1); tri(7, -1); break;
        case K_FFWD: tri(-7, 1); tri(7, 1); break;
        case K_STOP: cairo_rectangle(cr, cx - 7, cy - 7, 14, 14); rgb(cr, ink); cairo_stroke(cr); break;
        case K_PAUSE: line(cr, cx - 4, cy - 8, cx - 4, cy + 8, ink, 3); line(cr, cx + 5, cy - 8, cx + 5, cy + 8, ink, 3); break;
        case K_EJECT:
            cairo_move_to(cr, cx, cy - 8); cairo_line_to(cr, cx + 9, cy + 2); cairo_line_to(cr, cx - 9, cy + 2);
            cairo_close_path(cr); rgb(cr, ink); cairo_stroke(cr);
            line(cr, cx - 9, cy + 7, cx + 9, cy + 7, ink, 2);
            text(cr, cx, cy + 27, "export", 9, 0.5, ink);
            break;
    }
}

std::string describe(const Widget& w) {
    char s[160] = "";
    if (w.kind == JACK) {
        std::string t = w.output ? kOutputLabel[w.id] : kInputLabel[w.id];
        const auto c = app->audio.connections(!w.output, w.id);
        t += c.empty() ? " — empty (click to patch)" : " ⇄ " + c[0] + (c.size() > 1 ? " +more" : "");
        return t;
    }
    if (w.kind == KEY) {
        if (w.id == K_RECORD) return "RECORD: press, then PLAY. While playing, punches in.";
        if (w.id == K_EJECT) return "EJECT: export the stereo mixdown, or change tape";
        return "";
    }
    if (w.kind == BUTTON_W) {
        if (w.id == B_COUNTER) return "Reset the tape counter";
        if (w.id == B_DOOR) return "Cassette door: click for tape options";
        if (w.id == B_RESET) return "Factory reset: poke the hole (it asks first; tapes are kept)";
        if (w.id == 99) return "Footswitch: the F key punches in and out";
        return "";
    }
    const double v = app->ctl.get(w.id);
    if (w.id < ST56_LEVEL) {
        const int ch = w.id / CH_CTLS + 1;
        switch (w.id % CH_CTLS) {
            case EQ_HIGH: case EQ_LOW: {
                const bool hi = w.id % CH_CTLS == EQ_HIGH;
                Equalizer q;
                q.set(hi ? v : 0.5, hi ? 0.5 : v, 96000);
                const double f = hi ? 10000 : 100;
                double a = 0, b = 0;
                for (int i = 0; i < 4000; ++i) {
                    const double x = std::sin(2 * kPi * f * i / 96000.0), y = q.process(x);
                    if (i >= 2080) { a += y * y; b += x * x; }
                }
                std::snprintf(s, sizeof s, "CH %d EQ %s: %+.1f dB at %s", ch, hi ? "HIGH" : "LOW", 10 * std::log10(a / b),
                              hi ? "10 kHz" : "100 Hz");
                break;
            }
            case EFF1: std::snprintf(s, sizeof s, "CH %d EFFECT 1 send: %.1f", ch, v * 10); break;
            case EFF2: std::snprintf(s, sizeof s, "CH %d EFFECT 2 / TAPE CUE: %.1f", ch, v * 10); break;
            case PAN:
                if (std::fabs(v - 0.5) < 0.005) std::snprintf(s, sizeof s, "CH %d PAN: centre", ch);
                else std::snprintf(s, sizeof s, "CH %d PAN: %s %.0f", ch, v < 0.5 ? "L" : "R", std::fabs(v - 0.5) * 200);
                break;
            case TRIM: std::snprintf(s, sizeof s, "CH %d TRIM: %.0f dB of gain", ch, linToDb(TrimStage::midbandGain(v, 220e3, 68))); break;
            case FADER: std::snprintf(s, sizeof s, "CH %d fader: %.1f", ch, v * 10); break;
            case REC_FN: {
                const int p = int(v);
                if (p == REC_SAFE) std::snprintf(s, sizeof s, "Track %d: SAFE", ch);
                else if (p == REC_DIRECT) std::snprintf(s, sizeof s, "Track %d records channel %d only", ch, ch);
                else std::snprintf(s, sizeof s, "Track %d records the %s mix bus", ch, (ch & 1) ? "LEFT" : "RIGHT");
                break;
            }
            case INPUT_SEL: {
                static const char* n[] = {"TAPE", "GUITAR", "MIC/LINE"};
                std::snprintf(s, sizeof s, "CH %d input: %s", ch, n[int(v)]);
                break;
            }
        }
        return s;
    }
    switch (w.id) {
        case ST56_LEVEL: std::snprintf(s, sizeof s, "Stereo 5-6 level: %.1f", v * 10); break;
        case ST78_LEVEL: std::snprintf(s, sizeof s, "Stereo 7-8 level: %.1f", v * 10); break;
        case MONITOR_LEVEL: std::snprintf(s, sizeof s, "Monitor level: %.1f", v * 10); break;
        case MON_LR: return "Monitor the L-R mix";
        case MON_EFF1: return "Monitor EFFECT 1 send";
        case MON_EFF2: return "Monitor EFFECT 2 send / TAPE CUE";
        case E2_SELECT: return v > 0.5 ? "EFFECT 2 knobs are TAPE CUE" : "EFFECT 2 knobs are effect sends";
        case DBX_SW: return int(v) == DBX_SYNC ? "BDX: SYNC (off on track 4)" : int(v) == DBX_ON ? "BDX: ON" : "BDX: OFF";
        case ZERO_RETURN: return v > 0.5 ? "Zero return: ON" : "Zero return: OFF";
        case PITCH: std::snprintf(s, sizeof s, "Pitch control: %+.1f %%", (v - 0.5) * 20); break;
        case MASTER: std::snprintf(s, sizeof s, "MASTER: %.1f", v * 10); break;
        case GUITAR_TRIM: std::snprintf(s, sizeof s, "Guitar TRIM: %.0f dB of gain", linToDb(TrimStage::midbandGain(v, 470e3, 100))); break;
        case POWER: return v > 0.5 ? "Power: ON" : "Power: OFF";
    }
    return s;
}

gboolean onDraw(GtkWidget* area, cairo_t* cr, gpointer) {
    const double W = gtk_widget_get_allocated_width(area), H = gtk_widget_get_allocated_height(area);
    rgb(cr, 0x171b20);
    cairo_paint(cr);
    const double sc = std::min(W / VW, H / VH);
    cairo_translate(cr, (W - VW * sc) / 2, (H - VH * sc) / 2);
    cairo_scale(cr, sc, sc);
    cairo_translate(cr, -VX, -VY);

    drawStaticPanel(cr);
    drawCassette(cr);

    const Status& st = app->engine->status;
    const int tr = st.transport;
    const bool power = app->ctl.get(POWER) > 0.5f;

    // meters
    const double chx[4] = {218, 383, 548, 712};
    const double ly[5] = {556, 592, 629, 668, 706};
    const double th[5] = {6, 3, 0, -5, -10};
    const bool blinkOn = std::fmod(app->blink, 0.5) < 0.25;
    for (int c = 0; c < 4; ++c) {
        const double db = linToDb(st.meter[c]);
        for (int i = 0; i < 5; ++i)
            led(cr, chx[c] + 83, ly[i], 7, 24, power && db >= th[i] - 0.3, i < 2 ? 0xff3b30 : i == 2 ? 0xffc43d : 0xff6a4d);
        const bool armedSw = int(app->ctl.get(chCtl(c, REC_FN))) != REC_SAFE;
        const bool on = power && (st.recording[c] ? true : armedSw && blinkOn);
        led(cr, chx[c] + 83, 772, 9, 9, on, 0xff3b30);
    }
    led(cr, 1241, 583, 9, 9, power, 0xff3b30);
    led(cr, 1163, 674, 8, 8, power && (st.zeroLed || (st.zeroSeeking && blinkOn)), 0xff3b30);

    // counter
    box(cr, 1196, 688, 112, 46, 4, 0x2b4a68);
    int n = st.counter;
    for (int i = 0; i < 3; ++i) {
        const int digit = (i == 0 ? n / 100 : i == 1 ? n / 10 : n) % 10;
        char s[2] = {char('0' + digit), 0};
        box(cr, 1202 + i * 22, 697, 20, 29, 2, 0x0c0e11);
        text(cr, 1212 + i * 22, 719, s, 21, 0.5, 0xf2f2ea);
    }
    box(cr, 1275, 697, 29, 29, 3, app->pressedKey == 100 ? 0x05070a : 0x161b21);

    for (size_t i = 0; i < app->widgets.size(); ++i) {
        const Widget& w = app->widgets[i];
        switch (w.kind) {
            case KNOB: drawKnob(cr, w, app->ctl.get(w.id)); break;
            case FADER_W: drawFader(cr, w, app->ctl.get(w.id)); break;
            case TRIM_W: drawTrim(cr, w, app->ctl.get(w.id)); break;
            case SWITCH_V: case SWITCH_H:
                drawSwitch(cr, w, switchSlot(w.id, int(app->ctl.get(w.id))), switchPositions(w.id));
                break;
            case PUSH: {
                const bool in = app->ctl.get(w.id) > 0.5f;
                box(cr, w.x - 16, w.y - 16, 32, 32, 3, 0x1a2531);
                const double d = in ? 3 : 0;
                box(cr, w.x - 13 + d / 2, w.y - 13 + d / 2, 26 - d, 26 - d, 2, in ? 0x6d757d : 0xa4aaac);
                break;
            }
            case PITCH_W: {
                disc(cr, w.x, w.y, 60, 0x2f5377);
                disc(cr, w.x + 2, w.y + 4, 46, 0x1c2b3a);
                disc(cr, w.x, w.y, 46, 0xc9c9bf);
                disc(cr, w.x, w.y, 33, 0xe6e5dc);
                const double a = (-90 + (app->ctl.get(w.id) - 0.5) * 270) * kPi / 180;
                line(cr, w.x + 14 * std::cos(a), w.y + 14 * std::sin(a), w.x + 32 * std::cos(a), w.y + 32 * std::sin(a), 0x3a3f45, 4);
                line(cr, w.x, w.y - 58, w.x, w.y - 50, 0xdfe8ee, 2);
                break;
            }
            case KEY: {
                bool down = app->pressedKey == w.id, half = false;
                if (w.id == K_RECORD) { down = down || tr == T_RECORD; half = app->recLatch; }
                if (w.id == K_PLAY) down = down || tr == T_PLAY || tr == T_RECORD;
                if (w.id == K_REW) down = down || tr == T_REW;
                if (w.id == K_FFWD) down = down || tr == T_FFWD;
                if (w.id == K_PAUSE) down = down || st.paused;
                drawKey(cr, w, down, half);
                break;
            }
            case JACK: drawJack(cr, w); break;
            case BUTTON_W:
                if (w.id == B_PATCHBAY) {
                    box(cr, w.x - 72, w.y - 15, 144, 30, 6, int(i) == app->hover ? 0x5b86ad : 0x46729a);
                    text(cr, w.x, w.y + 5, "PATCH BAY…", 12, 0.5, 0xffffff);
                }
                break;
        }
    }

    if (!app->audio.running() && app->opt.screenshot.empty())
        text(cr, 1100, 395, "NO AUDIO SERVER", 12, 0, 0xff8070);

    if (app->noTrackNote > 0)
        for (const Widget& w : app->widgets)
            if (w.kind == KEY && w.id == K_RECORD) {
                const double bx = w.x - w.w / 2, by = w.y - w.h / 2 - 66;
                box(cr, bx, by, 470, 36, 6, 0x10151b, 0.94);
                text(cr, bx + 235, by + 24, "No track armed: set a RECORD FUNCTION switch", 16, 0.5, 0xffc43d);
            }

    const int tip = app->drag >= 0 ? app->drag : app->hover;
    if (tip >= 0 && tip < int(app->widgets.size())) {
        const Widget& w = app->widgets[tip];
        const std::string s = describe(w);
        if (!s.empty()) {
            cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 15);
            cairo_text_extents_t e;
            cairo_text_extents(cr, s.c_str(), &e);
            const double bw = e.x_advance + 18;
            const double bx = std::clamp(w.x - bw / 2, VX + 4, VX + VW - bw - 4);
            double by = w.y - std::min(w.h / 2, 80.0) - 36;
            if (by < VY + 2) by = w.y + std::min(w.h / 2, 80.0) + 10;
            box(cr, bx, by, bw, 26, 6, 0x10151b, 0.94);
            text(cr, bx + 9, by + 18, s.c_str(), 15, 0, 0xffffff);
        }
    }
    return FALSE;
}

// ---------------------------------------------------------------- input ----

void toPanel(double px, double py, double& x, double& y) {
    const double W = gtk_widget_get_allocated_width(app->area), H = gtk_widget_get_allocated_height(app->area);
    const double sc = std::min(W / VW, H / VH);
    x = (px - (W - VW * sc) / 2) / sc + VX;
    y = (py - (H - VH * sc) / 2) / sc + VY;
}

int hit(double x, double y) {
    for (int i = int(app->widgets.size()) - 1; i >= 0; --i) {
        const Widget& w = app->widgets[i];
        if (std::fabs(x - w.x) <= w.w / 2 && std::fabs(y - w.y) <= w.h / 2) return i;
    }
    return -1;
}

bool continuous(const Widget& w) { return w.kind == KNOB || w.kind == FADER_W || w.kind == TRIM_W || w.kind == PITCH_W; }

void setContinuous(const Widget& w, double v) {
    v = std::clamp(v, 0.0, 1.0);
    // Centre detents, as on the EQ, PAN and PITCH pots.
    const bool detent = w.id == PITCH || (w.id < ST56_LEVEL && (w.id % CH_CTLS == EQ_HIGH || w.id % CH_CTLS == EQ_LOW || w.id % CH_CTLS == PAN));
    if (detent && std::fabs(v - 0.5) < 0.018) v = 0.5;
    app->ctl.set(w.id, float(v));
}

void tapeMenu(const GdkEvent* ev);

// The hardware stays silent when RECORD finds every switch on SAFE; say so.
void noteIfUnarmed() {
    if (!app->engine->armed()) app->noTrackNote = 4.0;
}

void transportKey(int key) {
    const Status& st = app->engine->status;
    const bool powered = app->ctl.get(POWER) > 0.5f;
    if (!powered && key != K_EJECT) return;
    switch (key) {
        case K_RECORD:
            if (st.transport == T_PLAY) { noteIfUnarmed(); app->engine->send(CMD_PUNCH); }
            else if (st.transport != T_RECORD) app->recLatch = !app->recLatch;
            break;
        case K_PLAY:
            if (app->recLatch) noteIfUnarmed();
            app->engine->send(app->recLatch ? CMD_RECORD_PLAY : CMD_PLAY);
            app->recLatch = false;
            break;
        case K_REW: app->recLatch = false; app->engine->send(CMD_REW); break;
        case K_FFWD: app->recLatch = false; app->engine->send(CMD_FFWD); break;
        case K_STOP: app->recLatch = false; app->engine->send(CMD_STOP); break;
        case K_PAUSE: app->engine->send(CMD_PAUSE); break;
        case K_EJECT: ejectDialog(); break;
    }
}

gboolean onPress(GtkWidget*, GdkEventButton* ev, gpointer) {
    if (ev->type != GDK_BUTTON_PRESS && ev->type != GDK_2BUTTON_PRESS) return TRUE;
    double x, y;
    toPanel(ev->x, ev->y, x, y);
    const int i = hit(x, y);
    if (i < 0) return TRUE;
    const Widget w = app->widgets[i];
    if (ev->type == GDK_2BUTTON_PRESS) {
        if (continuous(w) && ev->button == 1) { app->ctl.set(w.id, ctlDefault(w.id)); app->drag = -1; }
        return TRUE;
    }
    if (w.kind == JACK) { jackMenu(!w.output, w.id, reinterpret_cast<GdkEvent*>(ev)); return TRUE; }
    if (continuous(w)) {
        app->drag = i;
        app->dragY = ev->y;
        app->dragValue = app->ctl.get(w.id);
        return TRUE;
    }
    if (w.kind == SWITCH_V || w.kind == SWITCH_H) {
        const int n = switchPositions(w.id);
        int slot = switchSlot(w.id, int(app->ctl.get(w.id)));
        const double off = w.kind == SWITCH_V ? (y - w.y) / w.h : (x - w.x) / w.w;
        if (n == 2) slot = 1 - slot;
        else slot = std::clamp(int((off + 0.5) * n), 0, n - 1);
        app->ctl.set(w.id, float(slotValue(w.id, slot)));
    } else if (w.kind == PUSH) {
        app->ctl.set(w.id, app->ctl.get(w.id) > 0.5f ? 0.0f : 1.0f);
    } else if (w.kind == KEY) {
        if (ev->button != 1) return TRUE;
        app->pressedKey = w.id;
        if (w.id == K_EJECT) { gtk_widget_queue_draw(app->area); app->pressedKey = -1; }
        transportKey(w.id);
    } else if (w.kind == BUTTON_W) {
        if (w.id == B_COUNTER) { app->pressedKey = 100; app->engine->send(CMD_COUNTER_RESET); }
        else if (w.id == B_PATCHBAY) patchBayDialog();
        else if (w.id == B_DOOR) tapeMenu(reinterpret_cast<GdkEvent*>(ev));
        else if (w.id == B_RESET) { if (ev->button == 1) factoryResetDialog(); }
        else {
            if (app->engine->status.transport == T_PLAY) noteIfUnarmed();
            app->engine->send(CMD_PUNCH_TOGGLE);
        }
    }
    gtk_widget_queue_draw(app->area);
    return TRUE;
}

gboolean onRelease(GtkWidget*, GdkEventButton*, gpointer) {
    app->drag = -1;
    app->pressedKey = -1;
    gtk_widget_queue_draw(app->area);
    return TRUE;
}

gboolean onMotion(GtkWidget*, GdkEventMotion* ev, gpointer) {
    double x, y;
    toPanel(ev->x, ev->y, x, y);
    if (app->drag >= 0) {
        const Widget& w = app->widgets[app->drag];
        const double sc = std::min(gtk_widget_get_allocated_width(app->area) / VW, gtk_widget_get_allocated_height(app->area) / VH);
        double travel = (w.kind == FADER_W ? (w.id == MASTER ? 230 : 175) : w.kind == TRIM_W ? 90 : 190) * sc;
        if (ev->state & GDK_SHIFT_MASK) travel *= 6;
        app->dragValue = std::clamp(app->dragValue + (app->dragY - ev->y) / travel, 0.0, 1.0);
        app->dragY = ev->y;
        setContinuous(w, app->dragValue);
    } else {
        app->hover = hit(x, y);
    }
    gtk_widget_queue_draw(app->area);
    return TRUE;
}

gboolean onScroll(GtkWidget*, GdkEventScroll* ev, gpointer) {
    double x, y, dx = 0, dy = 0;
    toPanel(ev->x, ev->y, x, y);
    const int i = hit(x, y);
    if (i < 0 || !continuous(app->widgets[i])) return TRUE;
    if (ev->direction == GDK_SCROLL_UP) dy = -1;
    else if (ev->direction == GDK_SCROLL_DOWN) dy = 1;
    else if (ev->direction == GDK_SCROLL_SMOOTH) gdk_event_get_scroll_deltas(reinterpret_cast<GdkEvent*>(ev), &dx, &dy);
    const Widget& w = app->widgets[i];
    const double step = (ev->state & GDK_SHIFT_MASK) ? 0.005 : 0.04;
    double v = app->ctl.get(w.id) - dy * step;
    // Scrolling must be able to leave a detent.
    v = std::clamp(v, 0.0, 1.0);
    if (std::fabs(v - 0.5) < 0.004) v = 0.5;
    app->ctl.set(w.id, float(v));
    gtk_widget_queue_draw(app->area);
    return TRUE;
}

gboolean onLeave(GtkWidget*, GdkEventCrossing*, gpointer) {
    app->hover = -1;
    gtk_widget_queue_draw(app->area);
    return FALSE;
}

gboolean onKey(GtkWidget*, GdkEventKey* ev, gpointer) {
    if (ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) return FALSE;
    const Status& st = app->engine->status;
    switch (gdk_keyval_to_lower(ev->keyval)) {
        case GDK_KEY_space: transportKey(st.transport == T_STOP ? K_PLAY : K_STOP); break;
        case GDK_KEY_r:
            if (st.transport == T_PLAY) { noteIfUnarmed(); app->engine->send(CMD_PUNCH); }
            else if (st.transport == T_STOP) { app->recLatch = true; transportKey(K_PLAY); }
            break;
        case GDK_KEY_p: transportKey(K_PAUSE); break;
        case GDK_KEY_s: transportKey(K_STOP); break;
        case GDK_KEY_Left: transportKey(K_REW); break;
        case GDK_KEY_Right: transportKey(K_FFWD); break;
        case GDK_KEY_f:
            if (st.transport == T_PLAY) noteIfUnarmed();
            app->engine->send(CMD_PUNCH_TOGGLE);
            break;
        case GDK_KEY_e: ejectDialog(); break;
        case GDK_KEY_0: app->engine->send(CMD_COUNTER_RESET); break;
        default: return FALSE;
    }
    gtk_widget_queue_draw(app->area);
    return TRUE;
}

gboolean onTick(gpointer) {
    const gint64 now = g_get_monotonic_time();
    const double dt = app->lastTick ? std::min((now - app->lastTick) * 1e-6, 0.1) : 0.03;
    app->lastTick = now;
    app->blink += dt;
    app->noTrackNote = app->engine->armed() ? 0 : std::max(0.0, app->noTrackNote - dt);
    const Status& st = app->engine->status;
    const double pos = st.position;
    const double v = st.speed * 0.095;
    if (!st.paused) {
        app->reelA += v / app->tape->radiusSupply(pos) * dt;
        app->reelB += v / app->tape->radiusTakeUp(pos) * dt;
    }
    const int tr = st.transport;
    if (tr == T_STOP && app->lastTransport != T_STOP) saveTape(false);
    app->lastTransport = tr;
    app->sinceLatency += dt;
    if (app->sinceLatency > 1.0 && app->audio.running() && tr != T_RECORD) {
        app->sinceLatency = 0;
        const long extra = long(app->latencyOffsetMs * app->audio.sampleRate() / 1000.0);
        app->engine->latencyFrames = std::max(0L, app->audio.latency() + extra);
    }
    if (!app->saveError.empty() && !app->saving) {
        const std::string e = app->saveError;
        app->saveError.clear();
        message("The tape could not be saved", e);
    }
    gtk_widget_queue_draw(app->area);
    return G_SOURCE_CONTINUE;
}

// ---------------------------------------------------------------- menus ----

void menuItem(GtkWidget* menu, const char* label, void (*fn)()) {
    GtkWidget* i = gtk_menu_item_new_with_label(label);
    g_signal_connect(i, "activate", G_CALLBACK(+[](GtkMenuItem*, gpointer f) { reinterpret_cast<void (*)()>(f)(); }),
                     reinterpret_cast<gpointer>(fn));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), i);
}

GtkWidget* buildTapeMenu() {
    GtkWidget* m = gtk_menu_new();
    menuItem(m, "New blank C-46 (11.5 min)", [] { newTape(46); });
    menuItem(m, "New blank C-60 (15 min)", [] { newTape(60); });
    menuItem(m, "New blank C-90 (22.5 min)", [] { newTape(90); });
    gtk_menu_shell_append(GTK_MENU_SHELL(m), gtk_separator_menu_item_new());
    menuItem(m, "Insert a saved tape…", openTapeDialog);
    menuItem(m, "Label / save tape as…", saveTapeAsDialog);
    menuItem(m, "Punch out / cover the record-protect tabs", [] {
        app->engine->send(CMD_STOP);
        app->tape->protect = !app->tape->protect;
        app->tape->dirty = true;
        saveTape(false);
        updateTitle();
    });
    gtk_menu_shell_append(GTK_MENU_SHELL(m), gtk_separator_menu_item_new());
    menuItem(m, "Eject: export the stereo mix…", ejectDialog);
    gtk_widget_show_all(m);
    return m;
}

void tapeMenu(const GdkEvent* ev) {
    GtkWidget* m = buildTapeMenu();
    popup(m, ev);
}

GtkWidget* buildSetupMenu() {
    GtkWidget* m = gtk_menu_new();
    menuItem(m, "Patch bay…", patchBayDialog);
    menuItem(m, "Re-patch the default audio interface", [] { autoPatch(); });
    menuItem(m, "Overdub timing…", latencyDialog);
    menuItem(m, "Zero every control", [] {
        for (int i = 0; i < NUM_CTLS; ++i) app->ctl.set(i, ctlDefault(i));
    });
    gtk_menu_shell_append(GTK_MENU_SHELL(m), gtk_separator_menu_item_new());
    menuItem(m, "Quick guide", guideDialog);
    menuItem(m, "Operation manual", openManual);
    gtk_widget_show_all(m);
    return m;
}

void shutdown() {
    if (app->quitting) return;
    app->quitting = true;
    app->engine->send(CMD_STOP);
    g_usleep(40000);
    rememberPatch();
    app->audio.close();
    if (app->tape && (app->tape->used > 0 || !app->tape->path.empty())) saveTape(true);
    finishSaving();
    saveSettings();
}

void activate(GtkApplication* gapp, gpointer) {
    if (app->window) { gtk_window_present(GTK_WINDOW(app->window)); return; }
    app->window = gtk_application_window_new(gapp);
    gtk_window_set_icon_name(GTK_WINDOW(app->window), "portadaw414");

    app->header = gtk_header_bar_new();
    gtk_header_bar_set_title(GTK_HEADER_BAR(app->header), kProductVersion);
    gtk_window_set_title(GTK_WINDOW(app->window), kProductVersion);
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(app->header), TRUE);
    auto menuButton = [&](const char* label, GtkWidget* menu) {
        GtkWidget* b = gtk_menu_button_new();
        gtk_button_set_label(GTK_BUTTON(b), label);
        gtk_menu_button_set_popup(GTK_MENU_BUTTON(b), menu);
        gtk_widget_set_can_focus(b, FALSE);
        gtk_header_bar_pack_start(GTK_HEADER_BAR(app->header), b);
    };
    menuButton("Tape", buildTapeMenu());
    menuButton("Setup", buildSetupMenu());
    gtk_window_set_titlebar(GTK_WINDOW(app->window), app->header);

    app->area = gtk_drawing_area_new();
    gtk_widget_set_size_request(app->area, 712, 474);
    gtk_widget_set_can_focus(app->area, TRUE);
    gtk_widget_add_events(app->area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
                                         GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(app->area, "draw", G_CALLBACK(onDraw), nullptr);
    g_signal_connect(app->area, "button-press-event", G_CALLBACK(onPress), nullptr);
    g_signal_connect(app->area, "button-release-event", G_CALLBACK(onRelease), nullptr);
    g_signal_connect(app->area, "motion-notify-event", G_CALLBACK(onMotion), nullptr);
    g_signal_connect(app->area, "scroll-event", G_CALLBACK(onScroll), nullptr);
    g_signal_connect(app->area, "leave-notify-event", G_CALLBACK(onLeave), nullptr);
    g_signal_connect(app->window, "key-press-event", G_CALLBACK(onKey), nullptr);
    gtk_container_add(GTK_CONTAINER(app->window), app->area);

    GdkRectangle wa{0, 0, 1400, 900};
    if (GdkMonitor* m = gdk_display_get_primary_monitor(gdk_display_get_default())) gdk_monitor_get_workarea(m, &wa);
    const int w = std::min<int>(VW, wa.width * 9 / 10);
    gtk_window_set_default_size(GTK_WINDOW(app->window), w, std::min<int>(int(w * VH / VW) + 46, wa.height * 9 / 10));
    g_signal_connect(app->window, "delete-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer) -> gboolean {
        if (app->rendering) return TRUE;      // let the mixdown finish
        shutdown();
        return FALSE;
    }), nullptr);
    gtk_widget_show_all(app->window);
    updateTitle();

    if (!app->opt.noAudio) {
        std::string err;
        if (!app->audio.open(*app->engine, err)) {
            message("No audio", err + "\nThe panel still works, but nothing will be heard or recorded.");
        } else {
            app->capture.allocate(app->audio.sampleRate(), Tape::seconds(90) + 60);
            app->engine->capture = &app->capture;
            if (app->firstRun) {
                autoPatch();
            } else {
                for (int i = 0; i < NUM_IN; ++i)
                    for (auto& p : app->patchIn[i]) app->audio.connect(true, i, p);
                for (int i = 0; i < NUM_OUT; ++i)
                    for (auto& p : app->patchOut[i]) app->audio.connect(false, i, p);
            }
        }
    }
    g_timeout_add(33, onTick, nullptr);
}

} // namespace

// One badge on a transparent picture, in black.
static bool writeBadge(const std::string& file, const std::vector<wordmark::Run>& runs, bool heavy) {
    const double w = wordmark::width(runs, heavy) + 80;
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, int(w), 160);
    cairo_t* cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0, 0, 0);
    wordmark::draw(cr, w - 25, 130, runs, heavy);
    const bool ok = cairo_surface_write_to_png(s, file.c_str()) == CAIRO_STATUS_SUCCESS;
    cairo_destroy(cr);
    cairo_surface_destroy(s);
    return ok;
}

int runApp(const Options& options, int argc, char** argv) {
    App state;
    app = &state;
    state.opt = options;
    state.engine = std::make_unique<Engine>(state.ctl);
    state.engine->prepare(48000);
    buildWidgets();

    const bool shot = !options.screenshot.empty() || !options.logos.empty();
    std::string lastTape;
    if (!shot) lastTape = loadSettings();
    else
        for (int i = 0; i < NUM_IN; ++i) { state.sourceKind[i] = SRC_LINE; state.trimDb[i] = 0; }
    applyInputGains();

    state.tape = std::make_unique<Tape>();
    std::string err;
    const std::string want = !options.tape.empty() ? options.tape : lastTape;
    if (want.empty() || !state.tape->load(want, err)) {
        if (!want.empty()) g_printerr("could not load tape %s: %s\n", want.c_str(), err.c_str());
        state.tape->create(60);
    }
    state.engine->setTape(state.tape.get());

    if (shot && !options.logos.empty()) {         // the badges alone, for the manual
        const bool ok = writeBadge(options.logos + "-model.png", wordmark::modelRuns("", 100), false) &&
                        writeBadge(options.logos + "-maker.png", wordmark::makerRuns(100), true);
        return ok ? 0 : 1;
    }
    if (shot) {                                   // draw off screen, no display needed
        GtkWidget* dummy = nullptr;
        (void)dummy;
        cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, int(VW), int(VH));
        cairo_t* cr = cairo_create(s);
        cairo_translate(cr, -VX, -VY);
        rgb(cr, 0x171b20);
        cairo_paint(cr);
        drawStaticPanel(cr);
        drawCassette(cr);
        box(cr, 1196, 688, 112, 46, 4, 0x2b4a68);
        for (int i = 0; i < 3; ++i) { box(cr, 1202 + i * 22, 697, 20, 29, 2, 0x0c0e11); text(cr, 1212 + i * 22, 719, "0", 21, 0.5); }
        box(cr, 1275, 697, 29, 29, 3, 0x161b21);
        for (int c = 0; c < 4; ++c) {
            const double x = 218 + 165 * c + 83 - (c >= 3 ? 1 : 0);
            for (double y : {556.0, 592.0, 629.0, 668.0, 706.0}) led(cr, x, y, 7, 24, false, 0);
            led(cr, x, 772, 9, 9, false, 0);
        }
        led(cr, 1241, 583, 9, 9, true, 0xff3b30);
        led(cr, 1163, 674, 8, 8, false, 0);
        for (const Widget& w : state.widgets) {
            switch (w.kind) {
                case KNOB: drawKnob(cr, w, state.ctl.get(w.id)); break;
                case FADER_W: drawFader(cr, w, state.ctl.get(w.id)); break;
                case TRIM_W: drawTrim(cr, w, state.ctl.get(w.id)); break;
                case SWITCH_V: case SWITCH_H:
                    drawSwitch(cr, w, switchSlot(w.id, int(state.ctl.get(w.id))), switchPositions(w.id));
                    break;
                case PUSH: box(cr, w.x - 16, w.y - 16, 32, 32, 3, 0x1a2531); box(cr, w.x - 13, w.y - 13, 26, 26, 2, 0xa4aaac); break;
                case PITCH_W:
                    disc(cr, w.x, w.y, 60, 0x2f5377); disc(cr, w.x, w.y, 46, 0xc9c9bf); disc(cr, w.x, w.y, 33, 0xe6e5dc);
                    line(cr, w.x, w.y - 32, w.x, w.y - 14, 0x3a3f45, 4);
                    break;
                case KEY: drawKey(cr, w, false, false); break;
                case JACK: drawJack(cr, w); break;
                case BUTTON_W:
                    if (w.id == B_PATCHBAY) { box(cr, w.x - 72, w.y - 15, 144, 30, 6, 0x46729a); text(cr, w.x, w.y + 5, "PATCH BAY…", 12, 0.5); }
                    break;
            }
        }
        cairo_surface_write_to_png(s, options.screenshot.c_str());
        cairo_destroy(cr);
        cairo_surface_destroy(s);
        return 0;
    }

    state.gapp = gtk_application_new("io.github.portadaw414", GApplicationFlags(0));
    g_signal_connect(state.gapp, "activate", G_CALLBACK(activate), nullptr);
    char* args[] = {argv[0], nullptr};
    const int rc = g_application_run(G_APPLICATION(state.gapp), 1, args);
    if (state.window && !state.quitting) shutdown();
    g_object_unref(state.gapp);
    return rc;
}

} // namespace ps
