#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/Updates.h"

// CHECK FOR UPDATES (0.7.8, the owner's ask for every PR7 plug-in, as the studio's 0.296.0-0.299.1): the panel over the
// window and what's behind it. The work (asking GitHub, downloading, unpacking, the helper script) is the studio's
// engine/Updates.*, copied unchanged; this is PR7-I's flow and look around it.
//
// A plug-in can't replace itself while the DAW has it loaded (Windows locks the file), so UPDATE downloads and unpacks
// the zip, then starts the helper: it waits for the DAW (the plug-in's own process id is the DAW's), copies the new
// Paragon PR7-I.vst3 over the one loaded, and starts nothing. The next time PR7-I is loaded it says UPDATED TO x.y.z
// once (or that the copy didn't happen, and where the helper's log is).
//
// Settings (the settings file Finish uses): updateCheckAuto (the quiet check, on by default), updateCheckLast (when it
// last asked), updateJustInstalled / updatePid (the version UPDATE installs, and the DAW process that will let it).
// No settings file (tests, snapshots: the processor isn't in a host): no quiet check, nothing remembered.
class UpdatePanel final : public juce::Component,
                          private juce::Timer
{
public:
    enum class State { hidden, checking, upToDate, failed, ready, downloading, downloaded, installPending, notWritable,
                       installed, notInstalled };

    UpdatePanel();
    ~UpdatePanel() override;

    static constexpr int panelWidth = 780, panelHeight = 540, messageHeight = 300;

    // PR7-I's own: its repository, name, version, its release zips and Documents/Paragon/Paragon PR7-I/Updates.
    static paragon::updates::UpdateSource pluginUpdateSource();

    // The Paragon PR7-I.vst3 bundle a module (the plug-in's binary) is in: the nearest folder above it named *.vst3
    // (Windows: <bundle>/Contents/x86_64-win/Paragon PR7-I.vst3, Linux: <bundle>/Contents/x86_64-linux/Paragon PR7-I.so).
    // A lone .vst3 file (an old single-file install) is its own bundle. None: not a VST3.
    static juce::File vst3BundleOf (const juce::File& module);
    // The DAW's name for the messages ("CUBASE"...; YOUR DAW when it isn't known).
    static juce::String hostName();

    void setSettingsFile (const juce::File&);   // none (the default): nothing remembered, no quiet check
    bool getAutoUpdates() const;
    void setAutoUpdates (bool);

    // Asks GitHub. Quiet: nothing shown, only the key lit if there's a newer one. Asked: the panel shows the answer.
    void check (bool quiet);
    // SETTINGS' key: the panel if it's showing something; after UPDATE, that it installs on close; a newer version
    // found (the key lit): its notes and the three choices; otherwise a check.
    void open();
    // The quiet check when the window opens: on (the setting), a settings file, and not asked in the last day.
    bool checkIfDue();
    // When the window opens: after an UPDATE, UPDATED TO x.y.z once (or why not).
    void showJustInstalled();

    // The answer handed in (the check's own path; tests use it without the network).
    void showAnswer (const paragon::updates::Answer&, bool quiet);

    bool isChecking() const noexcept { return checkJob != nullptr && ! checkJob->isFinished(); }
    bool isUpdateReady() const noexcept { return lit; }
    bool isInstallPending() const noexcept { return pending; }
    juce::String getKeyText() const;   // what SETTINGS' key says: CHECK FOR UPDATES, x.y.z IS READY...
    std::function<void()> onLitChanged;   // the key and the SETTINGS tab follow

    // For tests.
    State getState() const noexcept { return state; }
    juce::String getTitle() const { return title; }
    juce::String getSubtitle() const { return subtitle; }
    juce::String getNotes() const { return notes.getText(); }
    juce::TextButton& getUpdateKey() noexcept { return updateKey; }
    juce::TextButton& getDownloadKey() noexcept { return downloadKey; }
    juce::TextButton& getLaterKey() noexcept { return laterKey; }
    juce::TextButton& getCheckAgainKey() noexcept { return checkAgainKey; }
    juce::TextButton& getCancelKey() noexcept { return cancelKey; }
    juce::TextButton& getCloseKey() noexcept { return closeKey; }
    juce::TextButton& getOpenFolderKey() noexcept { return openFolderKey; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }
    void setState (State, const juce::String& newTitle, const juce::String& newSubtitle);
    void setLit (bool);
    void download (bool thenInstall);
    void install (const juce::File& unpacked);
    void readSettings (const std::function<void (juce::PropertiesFile&)>&) const;
    void writeSettings (const std::function<void (juce::PropertiesFile&)>&);

    juce::File settingsFile;
    State state = State::hidden;
    juce::String title, subtitle;
    juce::String pendingTitle, pendingSubtitle;   // what installPending said (shown again by the key)
    bool lit = false;
    bool pending = false;              // UPDATE pressed in this DAW session: the helper waits for it to close
    paragon::updates::Answer answer;   // the last check's
    juce::File unpackedFolder;          // the last download's, unpacked
    juce::File folderToOpen;            // OPEN FOLDER's

    juce::TextEditor notes;
    juce::TextButton updateKey { "UPDATE" }, downloadKey { "DOWNLOAD ONLY" }, laterKey { "LATER" },
                     checkAgainKey { "CHECK AGAIN" }, cancelKey { "CANCEL" }, closeKey { "CLOSE" },
                     openFolderKey { "OPEN FOLDER" }, pageKey { "OPEN THE RELEASE PAGE" };

    // (before the jobs: the download thread writes it until its job is destroyed)
    std::shared_ptr<std::atomic<double>> progress = std::make_shared<std::atomic<double>> (0.0);
    struct Downloaded
    {
        juce::File zip, unpacked;
        juce::String error;
    };
    std::unique_ptr<paragon::updates::Job<paragon::updates::Answer>> checkJob;
    std::unique_ptr<paragon::updates::Job<Downloaded>> downloadJob;
    bool quietCheck = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdatePanel)
};
