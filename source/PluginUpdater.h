#pragma once

#include "engine/Updates.h"

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <memory>

// CHECK FOR UPDATES (0.5.0, the owner's ask for every PR7 plug-in): PR7-S's updater (engine/Updates.*, copied
// unchanged from PR7-S 0.299.1) with PR7-A's own `UpdateSource`, and what a plug-in does differently from the studio:
//
// - It can't replace itself: the DAW has the .vst3 loaded (Windows locks the file). So UPDATE downloads the zip,
//   unpacks it and starts the helper script, which waits for the plug-in's own process id (the DAW's: a plug-in
//   lives inside it) to end, then copies the new "Paragon PR7-A.vst3" over the loaded one. It restarts nothing.
// - Where it's installed is found from the plug-in's own binary: up from it to the ".vst3" folder.
// - A VST3 folder that can't be written to (C:\Program Files\Common Files\VST3 without admin rights): said so, and the
//   unpacked folder opened for the owner to copy by hand.
// - The next time the editor opens: "UPDATED TO x.y.z" once if the version went up.
//
// Owned by the processor, not the window, so closing the window neither waits for a network read nor loses a download.
// Its state changes are broadcast (message thread) for SETTINGS' key and MainView's panel.
class PluginUpdater final : public juce::ChangeBroadcaster
{
public:
    PluginUpdater();
    ~PluginUpdater() override;

    // PR7-A's own source: its repository, name, version, its releases' zips, Documents/Paragon/Paragon PR7-A/Updates.
    static paragon::updates::UpdateSource source();
    static constexpr const char* bundleName = "Paragon PR7-A.vst3";

    // The ".vst3" folder holding `module` (the binary inside it: <name>.vst3/Contents/x86_64-win/<name>.vst3). The
    // nearest folder up whose name ends in .vst3; none if it isn't in one.
    static juce::File findVst3Bundle (const juce::File& module);
    static juce::File installedBundle();   // this plug-in's own, from the binary running
    // The new bundle in an unpacked release zip: "Paragon PR7-A.vst3" at its top, or the nearest one below.
    static juce::File findUnpackedBundle (const juce::File& folder);
    // The DAW's name for the messages ("CUBASE"): JUCE's name for the host, else its program's name.
    static juce::String hostName();
    // What the helper does: wait for `pid`, copy the new bundle's contents over the installed one, start nothing.
    static paragon::updates::HelperPlan installPlan (const juce::File& newBundle, const juce::File& installed, int pid,
                                                     const juce::File& log);

    enum class State
    {
        idle,            // nothing to show (a quiet check finding a newer one only lights the key)
        checking,        // asked GitHub, waiting
        upToDate,
        ready,           // "x.y.z IS READY": the notes, UPDATE / DOWNLOAD ONLY / LATER
        failed,          // couldn't check, download or install: getMessage() says why
        downloading,     // the ProgressBox's job (getProgress)
        downloaded,      // DOWNLOAD ONLY done: getDownloaded()
        waitingForHost,  // the helper waits for the DAW to close
        notWritable,     // the VST3 folder needs admin rights: the unpacked folder opened
        installed,       // after the next load: "UPDATED TO x.y.z"
        notInstalled     // after the next load, the version didn't go up: see the helper's log
    };

    State getState() const noexcept { return state; }
    const paragon::updates::Answer& getAnswer() const noexcept { return answer; }
    juce::String getMessage() const { return message; }
    juce::String getInstalledVersion() const { return installedVersion; }
    juce::File getDownloaded() const { return downloaded; }    // the zip (DOWNLOAD ONLY) or the unpacked folder
    bool isLit() const noexcept { return lit; }                // a newer version was found (quietly or asked)
    bool isBusy() const noexcept;                              // a check (quiet too) or a download running
    // For the ProgressBox: 0..1 while downloading, below 0 once not.
    double getProgress() const noexcept { return state == State::downloading ? juce::jmax (0.0, progress.load()) : -1.0; }

    // CHECK FOR UPDATES. Quietly: nothing shown, only lit if there's a newer one.
    void check (bool quietly = false);
    // When the editor opens: a quiet check if on (CHECK ONCE A DAY) and the last was a day ago or more. True if started.
    bool checkIfDue (juce::Time now = juce::Time::getCurrentTime());
    // UPDATE (true) or DOWNLOAD ONLY (false) the newest version's zip for this computer.
    void download (bool thenInstall);
    void cancel();                          // stops a download (its part file deleted): back to the notes
    void later();                           // LATER / CLOSE: nothing shown, still lit if newer
    // The editor opened: after an update, "UPDATED TO" once (or what went wrong, once the DAW has been closed).
    void showAfterInstall();

    // Unpacked and ready: installs (the helper), or says why not. (Public for the tests; download(true) calls it.)
    void install (const juce::File& unpackedFolder, const juce::String& version);
    // The answer of a check, handed in (tests; the check's job calls it).
    void showAnswer (const paragon::updates::Answer&, bool quietly);

    // Settings, in PR7-A's settings file (the one FINISH uses).
    bool getAutoCheck() const;
    void setAutoCheck (bool);

    // Tests: their own settings file, no folders opened, no helper started (the plan is kept instead).
    void setForTests (const juce::File& settingsFile);
    const paragon::updates::HelperPlan* getStartedPlan() const { return startedPlan.get(); }
    void setInstalledBundleForTests (const juce::File& bundle) { bundleForTests = bundle; }
    // Tests: the check answered by this instead of GitHub (on the check's thread, as the real one).
    void setCheckerForTests (std::function<paragon::updates::Answer()> f) { checkerForTests = std::move (f); }

private:
    std::unique_ptr<juce::PropertiesFile> openSettings() const;
    void setState (State, const juce::String& why = {});

    struct Downloaded
    {
        juce::File zip, unpacked;
        juce::String error;
        bool cancelled = false;
    };

    State state = State::idle;
    paragon::updates::Answer answer;
    juce::String message, installedVersion;
    juce::File downloaded;
    bool lit = false;
    std::atomic<double> progress { 0.0 };

    juce::File settingsForTests, bundleForTests;
    bool testing = false;
    std::unique_ptr<paragon::updates::HelperPlan> startedPlan;
    std::function<paragon::updates::Answer()> checkerForTests;

    // (last: destroyed first, so a job still running is cancelled and waited for while the rest is still here)
    std::unique_ptr<paragon::updates::Job<paragon::updates::Answer>> job;
    std::unique_ptr<paragon::updates::Job<Downloaded>> downloadJob;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginUpdater)
};
