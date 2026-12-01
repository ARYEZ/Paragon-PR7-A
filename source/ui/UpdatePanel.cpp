#include "UpdatePanel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include "ui/DockPanels.h"
#include "ui/Finish.h"
#include "ui/ParagonLookAndFeel.h"
#include "ui/ProgressBox.h"

using namespace paragon::updates;

namespace
{
    constexpr auto keyAuto = "updateCheckAuto", keyLast = "updateCheckLast",
                   keyJustInstalled = "updateJustInstalled", keyPid = "updatePid";
    constexpr juce::int64 aDay = 24 * 60 * 60 * 1000;
    // The helper waits this long for the DAW to close (a session can run all day, or be left open overnight), then
    // gives up and its log says so.
    constexpr int helperWaitSeconds = 7 * 24 * 60 * 60;

    const juce::String current() { return JucePlugin_VersionString; }

    void styleKey (juce::TextButton& key, bool primary)
    {
        key.setColour (juce::TextButton::buttonColourId, primary ? ParagonColours::accentDim.withAlpha (0.6f) : juce::Colour (0xff151217));
        key.setColour (juce::TextButton::textColourOffId, primary ? ParagonColours::accent : ParagonColours::text);
    }
}

UpdateSource UpdatePanel::pluginUpdateSource()
{
    UpdateSource source;
    source.repository = "ARYEZ/Paragon-PR7-I";
    source.product = "Paragon PR7-I";
    source.currentVersion = current();
    // As CI attaches them: ParagonPR7-I-v0.7.8-Windows-VST3.zip, ParagonPR7-I-v0.7.8-Linux-VST3.zip (no macOS build).
    source.windowsAsset = "-Windows-VST3.zip";
    source.linuxAsset = "-Linux-VST3.zip";
    source.macAsset = {};
    source.downloadFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                .getChildFile ("Paragon").getChildFile ("Paragon PR7-I").getChildFile ("Updates");
    return source;   // (notesEndAt: "## Installing", where .github/release-install.md starts in every release's notes)
}

namespace
{
    // "Paragon PR7-I.vst3", not Linux's own VST3 folder "~/.vst3" (a name that is only the extension).
    bool isBundleName (const juce::File& f)
    {
        return f.getFileExtension().equalsIgnoreCase (".vst3") && ! f.getFileName().startsWithChar ('.');
    }
}

juce::File UpdatePanel::vst3BundleOf (const juce::File& module)
{
    for (auto folder = module.getParentDirectory(); folder != folder.getParentDirectory(); folder = folder.getParentDirectory())
        if (isBundleName (folder))
            return folder;
    return isBundleName (module) ? module : juce::File();
}

juce::String UpdatePanel::hostName()
{
    auto name = juce::String (juce::PluginHostType().getHostDescription());
    if (name.isEmpty() || name == "Unknown")
        name = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileNameWithoutExtension();
    return name.isEmpty() ? juce::String ("YOUR DAW") : name.toUpperCase();
}

//==============================================================================
UpdatePanel::UpdatePanel()
{
    notes.setMultiLine (true, true);
    notes.setReadOnly (true);
    notes.setCaretVisible (false);
    notes.setScrollbarsShown (true);
    notes.setFont (juce::FontOptions (14.0f));
    notes.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff09070a));
    notes.setColour (juce::TextEditor::textColourId, ParagonColours::text);
    notes.setColour (juce::TextEditor::outlineColourId, ParagonColours::panelEdge);
    notes.setColour (juce::TextEditor::focusedOutlineColourId, ParagonColours::panelEdge);
    addChildComponent (notes);

    for (auto* key : { &updateKey, &downloadKey, &laterKey, &checkAgainKey, &cancelKey, &closeKey, &openFolderKey, &pageKey })
    {
        styleKey (*key, key == &updateKey);
        addChildComponent (*key);
    }
    updateKey.setTooltip ("Download it, then install it when you close your DAW (PR7-I can't replace itself while it's loaded)");
    downloadKey.setTooltip ("Download and unpack it only, to install it yourself");
    laterKey.setTooltip ("Not now: the key on SETTINGS stays lit");

    updateKey.onClick = [this]
    {
        if (state == State::downloaded && unpackedFolder.isDirectory())
            install (unpackedFolder);
        else
            download (true);
    };
    downloadKey.onClick = [this] { download (false); };
    laterKey.onClick = [this] { setState (State::hidden, {}, {}); };
    closeKey.onClick = [this] { setState (State::hidden, {}, {}); };
    checkAgainKey.onClick = [this] { check (false); };
    cancelKey.onClick = [this]
    {
        if (state == State::downloading && downloadJob != nullptr)
        {
            downloadJob->cancel();   // (its thread deletes what came, and its answer is never shown)
            showAnswer (answer, false);
            return;
        }
        if (checkJob != nullptr)
            checkJob->cancel();
        setState (State::hidden, {}, {});
    };
    openFolderKey.onClick = [this]
    {
        if (folderToOpen.isDirectory())
            folderToOpen.startAsProcess();
    };
    pageKey.onClick = [this]
    {
        if (! answer.since.empty() && answer.since.front().page.isNotEmpty())
            juce::URL (answer.since.front().page).launchInDefaultBrowser();
    };
    setSize (panelWidth, panelHeight);
}

UpdatePanel::~UpdatePanel()
{
    stopTimer();
}

//==============================================================================
void UpdatePanel::readSettings (const std::function<void (juce::PropertiesFile&)>& read) const
{
    if (settingsFile == juce::File())
        return;
    juce::PropertiesFile file (settingsFile, Finish::settingsOptions());
    read (file);
}

void UpdatePanel::writeSettings (const std::function<void (juce::PropertiesFile&)>& write)
{
    if (settingsFile == juce::File())
        return;
    juce::PropertiesFile file (settingsFile, Finish::settingsOptions());
    write (file);
    file.saveIfNeeded();
}

void UpdatePanel::setSettingsFile (const juce::File& file) { settingsFile = file; }

bool UpdatePanel::getAutoUpdates() const
{
    auto on = true;
    readSettings ([&on] (juce::PropertiesFile& f) { on = f.getBoolValue (keyAuto, true); });
    return on;
}

void UpdatePanel::setAutoUpdates (bool on)
{
    writeSettings ([on] (juce::PropertiesFile& f) { f.setValue (keyAuto, on); });
}

//==============================================================================
void UpdatePanel::check (bool quiet)
{
    if (isChecking())
    {
        if (! quiet && quietCheck)   // (asked while a quiet one runs: show its answer)
        {
            quietCheck = false;
            setState (State::checking, "CHECKING FOR UPDATES", "Asking GitHub for Paragon PR7-I's releases...");
        }
        return;
    }
    quietCheck = quiet;
    if (! quiet)
        setState (State::checking, "CHECKING FOR UPDATES", "Asking GitHub for Paragon PR7-I's releases...");
    const auto source = pluginUpdateSource();
    checkJob = std::make_unique<Job<Answer>> ([source] (const std::atomic<bool>& cancelled) { return checkReleases (source, &cancelled); },
                                              [this] (Answer a) { showAnswer (a, quietCheck); });
    if (onLitChanged)
        onLitChanged();
}

bool UpdatePanel::checkIfDue()
{
    if (settingsFile == juce::File() || ! getAutoUpdates())
        return false;
    juce::int64 last = 0;
    readSettings ([&last] (juce::PropertiesFile& f) { last = f.getValue (keyLast, "0").getLargeIntValue(); });
    const auto now = juce::Time::currentTimeMillis();
    if (last > 0 && last <= now && now - last < aDay)
        return false;
    writeSettings ([now] (juce::PropertiesFile& f) { f.setValue (keyLast, juce::String (now)); });
    check (true);
    return true;
}

void UpdatePanel::showAnswer (const Answer& a, bool quiet)
{
    answer = a;
    if (quiet)
    {
        // Only the key lit (or not): nothing over the page, and no word when GitHub can't be reached.
        if (a.reached)
            setLit (a.newer);
        else if (onLitChanged)
            onLitChanged();
        return;
    }
    if (! a.reached)
    {
        setState (State::failed, "COULDN'T CHECK", a.error + ".");
        return;
    }
    setLit (a.newer);
    if (! a.newer)
    {
        setState (State::upToDate, "UP TO DATE: " + current(), "Paragon PR7-I " + current() + " is the newest version on GitHub.");
        return;
    }
    notes.setText (a.notesText (pluginUpdateSource().notesEndAt), false);
    setState (State::ready, a.newest + " IS READY",
              a.asset.has_value() ? "You have " + current() + ". What's new since then:" : a.noAsset);
}

void UpdatePanel::download (bool thenInstall)
{
    if (! answer.asset.has_value())
        return;
    const auto source = pluginUpdateSource();
    const auto asset = *answer.asset;
    const auto version = answer.newest;
    progress->store (0.0);
    setState (State::downloading, "DOWNLOADING " + version, asset.name + "\ninto " + source.downloadFolder.getFullPathName());
    auto shared = progress;
    downloadJob = std::make_unique<Job<Downloaded>> (
        [source, asset, version, shared] (const std::atomic<bool>& cancelled)
        {
            Downloaded result;
            // (downloaded before, whole: not again)
            auto zip = source.downloadFolder.getChildFile (juce::File::createLegalFileName (asset.name));
            if (! (zip.existsAsFile() && asset.size > 0 && zip.getSize() == asset.size))
            {
                zip = downloadAsset (asset, source.downloadFolder, source, result.error, &cancelled,
                                     [shared] (double p) { shared->store (p); });
                if (zip == juce::File())
                    return result;
            }
            shared->store (1.0);
            result.zip = zip;
            const auto into = source.downloadFolder.getChildFile (version);
            if (extractZip (zip, into, result.error))
                result.unpacked = into;
            return result;
        },
        [this, thenInstall, version] (Downloaded result)
        {
            if (result.error.isNotEmpty())
            {
                setState (State::failed, "THE DOWNLOAD FAILED", result.error + ".");
                return;
            }
            unpackedFolder = result.unpacked;
            if (thenInstall)
            {
                install (result.unpacked);
                return;
            }
            folderToOpen = result.unpacked;
            setState (State::downloaded, version + " DOWNLOADED",
                      "Unpacked in " + result.unpacked.getFullPathName() + ". UPDATE installs it when you close " + hostName()
                          + "; or close it and copy Paragon PR7-I.vst3 from there into your VST3 folder yourself.");
        });
}

void UpdatePanel::install (const juce::File& unpacked)
{
    const auto source = pluginUpdateSource();
    const auto module = juce::File::getSpecialLocation (juce::File::currentExecutableFile);   // (the plug-in's own binary)
    const auto installed = vst3BundleOf (module);
    const auto freshModule = findFileNamed (unpacked, module.getFileName());
    const auto fresh = freshModule == juce::File() ? juce::File() : vst3BundleOf (freshModule);
    if (installed == juce::File() || ! installed.isDirectory())
    {
        setState (State::failed, "COULDN'T INSTALL",
                  "This PR7-I isn't running from a Paragon PR7-I.vst3 folder (" + module.getFullPathName()
                      + "), so it can't tell what to replace. The new version is unpacked in " + unpacked.getFullPathName() + ".");
        return;
    }
    if (fresh == juce::File())
    {
        setState (State::failed, "COULDN'T INSTALL", "The zip has no " + module.getFileName() + " in it: unpacked in " + unpacked.getFullPathName() + ".");
        return;
    }
    if (! canWriteTo (module.getParentDirectory()))
    {
        // (C:\Program Files\Common Files\VST3 without administrator rights: the owner copies it, Windows asks for them)
        folderToOpen = fresh.getParentDirectory();
        folderToOpen.startAsProcess();
        setState (State::notWritable, "COPY IT BY HAND",
                  "PR7-I isn't allowed to write to " + installed.getParentDirectory().getFullPathName()
                      + " (on Windows that folder needs administrator rights). Close " + hostName()
                      + ", then copy Paragon PR7-I.vst3 from the folder that just opened into "
                      + installed.getParentDirectory().getFullPathName() + ", replacing the old one.");
        return;
    }

    HelperPlan plan;
    plan.copies.push_back ({ fresh, installed });
    plan.waitForPid = currentProcessId();   // (a plug-in's process is its DAW's)
    plan.waitSeconds = helperWaitSeconds;
    plan.log = source.downloadFolder.getChildFile ("update log.txt");
    juce::String error;
    if (! startHelper (plan, source.downloadFolder, error))
    {
        setState (State::failed, "COULDN'T INSTALL", error + ".");
        return;
    }
    const auto version = answer.newest;
    const auto pid = currentProcessId();
    writeSettings ([version, pid] (juce::PropertiesFile& f)
    {
        f.setValue (keyJustInstalled, version);
        f.setValue (keyPid, pid);
    });
    folderToOpen = source.downloadFolder;
    pending = true;
    setLit (false);
    pendingTitle = "THE UPDATE INSTALLS WHEN YOU CLOSE " + hostName();
    pendingSubtitle = version + " is downloaded. When " + hostName() + " closes, a helper copies it over this Paragon PR7-I.vst3 "
                  "(on Windows a command window may open for it: leave it, it closes itself). Nothing is restarted; "
                  "your projects and presets are kept. What it did goes in update log.txt in "
                  + source.downloadFolder.getFullPathName() + ".";
    setState (State::installPending, pendingTitle, pendingSubtitle);
}

void UpdatePanel::open()
{
    if (state != State::hidden)
        toFront (false);
    else if (pending)
        setState (State::installPending, pendingTitle, pendingSubtitle);
    else if (lit)
        showAnswer (answer, false);
    else
        check (false);
}

void UpdatePanel::showJustInstalled()
{
    juce::String version;
    auto pid = 0;
    readSettings ([&] (juce::PropertiesFile& f)
    {
        version = f.getValue (keyJustInstalled);
        pid = f.getIntValue (keyPid);
    });
    if (version.isEmpty())
        return;
    if (compareVersions (current(), version) < 0 && pid == currentProcessId())
    {
        // (the same DAW session: the helper is still waiting for it to close)
        pending = true;
        folderToOpen = pluginUpdateSource().downloadFolder;
        pendingTitle = "THE UPDATE INSTALLS WHEN YOU CLOSE " + hostName();
        pendingSubtitle = version + " is downloaded and waits for " + hostName() + " to close. What the helper did goes in "
                          "update log.txt in " + folderToOpen.getFullPathName() + ".";
        if (onLitChanged)
            onLitChanged();
        return;
    }
    writeSettings ([] (juce::PropertiesFile& f)
    {
        f.removeValue (keyJustInstalled);
        f.removeValue (keyPid);
    });
    if (compareVersions (current(), version) >= 0)
    {
        setState (State::installed, "UPDATED TO " + current(), "Paragon PR7-I " + current() + " is the one running now.");
        return;
    }
    folderToOpen = pluginUpdateSource().downloadFolder;
    setState (State::notInstalled, "THE UPDATE DIDN'T INSTALL",
              "This is still " + current() + ": " + version + " wasn't copied. Why is in update log.txt in "
                  + folderToOpen.getFullPathName() + " (OPEN FOLDER). CHECK FOR UPDATES on SETTINGS can try again.");
}

juce::String UpdatePanel::getKeyText() const
{
    if (pending)
        return "UPDATE INSTALLS ON CLOSE";
    if (lit)
        return answer.newest + " IS READY";
    if (isChecking() && ! quietCheck)
        return "CHECKING...";
    return "CHECK FOR UPDATES";
}

void UpdatePanel::setLit (bool on)
{
    lit = on;
    if (onLitChanged)
        onLitChanged();
}

//==============================================================================
void UpdatePanel::setState (State newState, const juce::String& newTitle, const juce::String& newSubtitle)
{
    state = newState;
    title = newTitle;
    subtitle = newSubtitle;
    const auto hasAsset = answer.asset.has_value();
    updateKey.setVisible ((state == State::ready && hasAsset) || state == State::downloaded);
    downloadKey.setVisible (state == State::ready && hasAsset);
    pageKey.setVisible (state == State::ready && ! hasAsset);
    laterKey.setVisible (state == State::ready);
    checkAgainKey.setVisible (state == State::upToDate || state == State::failed);
    cancelKey.setVisible (state == State::checking || state == State::downloading);
    closeKey.setVisible (state != State::ready && state != State::checking && state != State::downloading && state != State::hidden);
    openFolderKey.setVisible (state == State::downloaded || state == State::installPending || state == State::notWritable
                              || state == State::notInstalled);
    notes.setVisible (state == State::ready);
    if (state == State::downloading)
        startTimerHz (15);
    else
        stopTimer();
    // Tall for the notes, short for a message (kept centred where MainView put it).
    const auto centre = getBounds().getCentre();
    setSize (panelWidth, state == State::ready ? panelHeight : messageHeight);
    if (getParentComponent() != nullptr)
        setCentrePosition (centre);
    setVisible (state != State::hidden);
    if (isVisible())
        toFront (false);
    resized();
    repaint();
    if (onLitChanged)
        onLitChanged();
}

void UpdatePanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 24, {}).drawForRectangle (g, getLocalBounds().reduced (8));
    DockStyle::drawPanel (g, bounds.reduced (1.0f));
    // The family's red glow along the top edge.
    {
        juce::ColourGradient glow (ParagonColours::glow.withAlpha (0.0f), bounds.getX() + 20.0f, 0.0f,
                                   ParagonColours::glow.withAlpha (0.0f), bounds.getRight() - 20.0f, 0.0f, false);
        glow.addColour (0.5, ParagonColours::glow.withAlpha (0.9f));
        g.setGradientFill (glow);
        g.fillRect (bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.0f);
    }

    auto inner = getLocalBounds().reduced (28, 22);
    g.setColour (ParagonColours::accent);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawFittedText (title, inner.removeFromTop (34), juce::Justification::centredLeft, 1, 0.7f);
    inner.removeFromTop (6);
    g.setColour (ParagonColours::text);
    g.setFont (juce::FontOptions (14.5f));
    g.drawFittedText (subtitle, inner.removeFromTop (state == State::ready ? 24 : 120), juce::Justification::topLeft, 6, 1.0f);

    if (state == State::downloading)
    {
        const auto p = progress->load();
        auto bar = getLocalBounds().reduced (28, 0).withY (140).withHeight (22);
        ProgressBox::paintBar (g, bar.toFloat(), juce::jmax (0.0, p));
        g.setColour (ParagonColours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (p < 0.0 ? juce::String ("DOWNLOADING...") : juce::String (juce::roundToInt (p * 100.0)) + "%",
                    bar.translated (0, 30), juce::Justification::centredLeft, false);
    }
}

void UpdatePanel::resized()
{
    auto inner = getLocalBounds().reduced (28, 22);
    auto keys = inner.removeFromBottom (34);
    inner.removeFromBottom (14);
    inner.removeFromTop (34 + 6 + 24 + 8);
    notes.setBounds (inner);

    const auto place = [&keys] (juce::TextButton& key, int width)
    {
        if (! key.isVisible())
            return;
        key.setBounds (keys.removeFromLeft (width));
        keys.removeFromLeft (10);
    };
    place (updateKey, 140);
    place (downloadKey, 170);
    place (pageKey, 220);
    place (checkAgainKey, 150);
    place (openFolderKey, 150);
    place (laterKey, 110);
    place (cancelKey, 110);
    place (closeKey, 110);
}
