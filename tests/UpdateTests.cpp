// CHECK FOR UPDATES (0.5.0): engine/Updates.h (PR7-S 0.299.1's, unchanged) with PR7-A's own source, the plug-in's
// side (finding its .vst3, the install plan, the states), SETTINGS' key and the panel, with answers handed in (no
// network). Parts copied from PR7-S's tests/UpdateTests.cpp. `[.updates-live]` really asks GitHub (run it by hand).
#include <catch2/catch_test_macros.hpp>

#include "engine/Updates.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "PluginUpdater.h"
#include "ui/MainView.h"

#include <thread>

using namespace paragon::updates;
using State = PluginUpdater::State;

namespace
{
    // Shaped like GitHub's answer for PR7-A (fields we don't read left out): newest first, a draft and a prerelease
    // that mustn't count, one release with no Linux zip yet.
    const char* releasesJson = R"([
      { "tag_name": "v9.2.0", "name": "Paragon PR7-A v9.2.0", "draft": true, "prerelease": false,
        "body": "a draft", "html_url": "https://example.com/draft", "assets": [] },
      { "tag_name": "v9.1.1-beta", "name": "beta", "draft": false, "prerelease": true,
        "body": "a prerelease", "html_url": "https://example.com/beta", "assets": [] },
      { "tag_name": "v9.1.0", "name": "Paragon PR7-A v9.1.0", "draft": false, "prerelease": false,
        "html_url": "https://github.com/ARYEZ/Paragon-PR7-A/releases/tag/v9.1.0",
        "body": "PR7-I 9.9.9:\n\n- **Bold news.** The `code` and [a link](https://example.com).\n* two\n",
        "assets": [
          { "name": "ParagonPR7-A-v9.1.0-Linux-VST3.zip", "size": 9000000,
            "browser_download_url": "https://github.com/ARYEZ/Paragon-PR7-A/releases/download/v9.1.0/ParagonPR7-A-v9.1.0-Linux-VST3.zip" },
          { "name": "ParagonPR7-A-v9.1.0-Windows-VST3.zip", "size": 12000000,
            "browser_download_url": "https://github.com/ARYEZ/Paragon-PR7-A/releases/download/v9.1.0/ParagonPR7-A-v9.1.0-Windows-VST3.zip" } ] },
      { "tag_name": "v9.0.0", "name": "Paragon PR7-A v9.0.0", "draft": false, "prerelease": false,
        "body": "- **Seven** things.", "html_url": "x",
        "assets": [ { "name": "ParagonPR7-A-v9.0.0-Windows-VST3.zip", "size": 10, "browser_download_url": "w" } ] },
      { "tag_name": "v0.4.4", "name": "Paragon PR7-A v0.4.4", "draft": false, "prerelease": false,
        "body": "old", "html_url": "y", "assets": [] }
    ])";

    std::vector<Release> releases()
    {
        juce::String error;
        return parseReleases (releasesJson, error);
    }

    UpdateSource sourceAt (const juce::String& version)
    {
        auto s = PluginUpdater::source();
        s.currentVersion = version;
        return s;
    }

    // A folder shaped as an installed or unpacked VST3: <name>.vst3/Contents/<arch>/<name>.vst3 (the binary).
    juce::File makeBundle (const juce::File& parent, const juce::String& binaryText)
    {
        const auto bundle = parent.getChildFile (PluginUpdater::bundleName);
        const auto arch = bundle.getChildFile ("Contents").getChildFile ("x86_64-win");
        arch.createDirectory();
        arch.getChildFile (PluginUpdater::bundleName).replaceWithText (binaryText);
        return bundle;
    }

    struct Plugin
    {
        Plugin()
        {
            p.getUpdater().setForTests (settings.getFile());
            p.getUpdater().setCheckerForTests ([] { return Answer(); });   // (never GitHub)
        }
        juce::TemporaryFile settings { ".settings" };
        ParagonX1AudioProcessor p;
    };
}

TEST_CASE ("0.5.0: PR7-A's own update source", "[updates]")
{
    const auto s = PluginUpdater::source();
    CHECK (s.repository == "ARYEZ/Paragon-PR7-A");
    CHECK (s.product == "Paragon PR7-A");
    CHECK (s.currentVersion == JucePlugin_VersionString);
    CHECK (s.releasesUrl() == "https://api.github.com/repos/ARYEZ/Paragon-PR7-A/releases?per_page=30");
    CHECK (s.assetEndingFor (Platform::windows) == "-Windows-VST3.zip");
    CHECK (s.assetEndingFor (Platform::linux) == "-Linux-VST3.zip");
    CHECK (s.assetEndingFor (Platform::mac).isEmpty());   // (no macOS build since PR7-D 0.46.0)
    CHECK (s.downloadFolder == juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                   .getChildFile ("Paragon").getChildFile ("Paragon PR7-A").getChildFile ("Updates"));
}

TEST_CASE ("0.5.0 (from PR7-S): versions compare number by number", "[updates]")
{
    CHECK (compareVersions ("0.4.4", "0.5.0") < 0);
    CHECK (compareVersions ("0.9.10", "0.9.9") > 0);      // (not as text)
    CHECK (compareVersions ("v0.5.0", "0.5.0") == 0);
    CHECK (compareVersions ("1.2", "1.2.0") == 0);
    CHECK (compareVersions ("1.2.3-beta", "1.2.3") == 0);
    CHECK (versionOfTag ("v0.5.0") == "0.5.0");
    CHECK (versionNumbers ("garbage").empty());
}

TEST_CASE ("0.5.0 (from PR7-S): releases read, the answer, the zip for this computer, the notes", "[updates]")
{
    const auto list = releases();
    REQUIRE (list.size() == 3);   // (no draft, no prerelease)
    CHECK (list[0].version == "9.1.0");

    const auto windows = answerFrom (sourceAt ("0.5.0"), list, Platform::windows);
    CHECK (windows.reached);
    CHECK (windows.newer);
    CHECK (windows.newest == "9.1.0");
    REQUIRE (windows.since.size() == 2);   // 9.1.0 and 9.0.0, not ours or older
    REQUIRE (windows.asset.has_value());
    CHECK (windows.asset->name == "ParagonPR7-A-v9.1.0-Windows-VST3.zip");
    CHECK (answerFrom (sourceAt ("0.5.0"), list, Platform::linux).asset->name == "ParagonPR7-A-v9.1.0-Linux-VST3.zip");
    const auto mac = answerFrom (sourceAt ("0.5.0"), list, Platform::mac);
    CHECK (! mac.asset.has_value());
    CHECK (mac.noAsset.contains ("macOS"));

    const auto notes = windows.notesText (PluginUpdater::source().notesEndAt);
    CHECK (notes.startsWith ("9.1.0\nPR7-I 9.9.9:"));
    CHECK (notes.contains ("- Bold news. The code and a link.\n- two"));
    CHECK (notes.contains ("9.0.0\n- Seven things."));
    CHECK (! notes.contains ("**"));

    CHECK (! answerFrom (sourceAt ("9.1.0"), list, Platform::windows).newer);
    CHECK (! answerFrom (sourceAt ("9.5.0"), list, Platform::windows).newer);   // (ahead of the releases: a build here)

    juce::String limited;
    CHECK (parseReleases (R"({ "message": "API rate limit exceeded" })", limited).empty());
    CHECK (limited.contains ("rate limit"));
}

TEST_CASE ("0.5.0: the .vst3 bundle found from the plug-in's module path", "[updates]")
{
    const juce::TemporaryFile temp;
    const auto vst3Folder = temp.getFile().getChildFile ("Common Files").getChildFile ("VST3");
    const auto bundle = makeBundle (vst3Folder, "old");
    const auto windowsBinary = bundle.getChildFile ("Contents").getChildFile ("x86_64-win").getChildFile (PluginUpdater::bundleName);
    // Windows: the binary is itself called "<name>.vst3": the folder round it is the bundle, not the binary.
    CHECK (PluginUpdater::findVst3Bundle (windowsBinary) == bundle);
    // Linux: Contents/x86_64-linux/<name>.so.
    const auto linuxBinary = bundle.getChildFile ("Contents").getChildFile ("x86_64-linux").getChildFile ("Paragon PR7-A.so");
    linuxBinary.getParentDirectory().createDirectory();
    linuxBinary.replaceWithText ("so");
    CHECK (PluginUpdater::findVst3Bundle (linuxBinary) == bundle);
    // Not in a bundle (the tests' own program): none.
    CHECK (PluginUpdater::findVst3Bundle (temp.getFile().getChildFile ("ParagonX1Tests")) == juce::File());
    CHECK (PluginUpdater::findVst3Bundle (juce::File::getSpecialLocation (juce::File::currentExecutableFile)) == juce::File());

    // The new one in an unpacked zip: at its top, or below.
    const auto unpacked = temp.getFile().getChildFile ("Paragon PR7-A 9.1.0");
    CHECK (PluginUpdater::findUnpackedBundle (unpacked) == juce::File());
    const auto deeper = makeBundle (unpacked.getChildFile ("extra folder"), "new");
    CHECK (PluginUpdater::findUnpackedBundle (unpacked) == deeper);
    const auto top = makeBundle (unpacked, "new");
    CHECK (PluginUpdater::findUnpackedBundle (unpacked) == top);
}

TEST_CASE ("0.5.0: the install plan waits for the DAW, copies the bundle over the loaded one, starts nothing", "[updates]")
{
    const juce::File log ("/home/me/Documents/Paragon/Paragon PR7-A/Updates/update log.txt");
    const auto plan = PluginUpdater::installPlan (juce::File ("/home/me/Documents/Paragon/Paragon PR7-A/Updates/Paragon PR7-A 9.1.0/Paragon PR7-A.vst3"),
                                                  juce::File ("/home/me/.vst3/Paragon PR7-A.vst3"), 4321, log);
    REQUIRE (plan.copies.size() == 1);
    CHECK (plan.copies[0].to == juce::File ("/home/me/.vst3/Paragon PR7-A.vst3"));
    CHECK (plan.waitForPid == 4321);
    CHECK (plan.waitSeconds >= 24 * 60 * 60);   // (a DAW stays open for hours)
    CHECK (plan.thenStart == juce::File());     // (nothing restarted)
   #if ! JUCE_WINDOWS
    const auto sh = helperScript (plan, Platform::linux);
    CHECK (sh.contains ("while kill -0 4321"));
    CHECK (sh.contains ("cp -a '/home/me/Documents/Paragon/Paragon PR7-A/Updates/Paragon PR7-A 9.1.0/Paragon PR7-A.vst3'/. '/home/me/.vst3/Paragon PR7-A.vst3'/"));
    CHECK (! sh.contains ("nohup"));
   #endif
    // Windows: through cmd.exe itself, never the .cmd file's own association (PR7-S 0.299.1).
    CHECK (helperCommandLine ("C:\\Users\\me\\Documents\\Paragon\\Paragon PR7-A\\Updates\\update.cmd")
           == "/d /c \"\"C:\\Users\\me\\Documents\\Paragon\\Paragon PR7-A\\Updates\\update.cmd\"\"");
}

TEST_CASE ("0.5.0 (from PR7-S): a zip unpacked, a broken one refused, a folder tried for writing", "[updates]")
{
    const juce::TemporaryFile temp;
    const auto folder = temp.getFile();
    REQUIRE (folder.createDirectory());
    CHECK (canWriteTo (folder));
    CHECK (folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0);   // (the probe removed)
    CHECK (! canWriteTo (folder.getChildFile ("missing")));

    // A zip shaped as PR7-A's releases': "Paragon PR7-A.vst3" at its top.
    const auto source = folder.getChildFile ("source");
    makeBundle (source, "the new binary");
    juce::ZipFile::Builder builder;
    for (const auto& entry : juce::RangedDirectoryIterator (source, true, "*", juce::File::findFiles))
        builder.addFile (entry.getFile(), 6, entry.getFile().getRelativePathFrom (source).replaceCharacter ('\\', '/'));
    const auto zip = folder.getChildFile ("ParagonPR7-A-v9.1.0-Windows-VST3.zip");
    {
        juce::FileOutputStream out (zip);
        REQUIRE (builder.writeToStream (out, nullptr));
    }
    const auto into = folder.getChildFile ("Paragon PR7-A 9.1.0");
    juce::String error;
    REQUIRE (extractZip (zip, into, error));
    const auto bundle = PluginUpdater::findUnpackedBundle (into);
    REQUIRE (bundle != juce::File());
    CHECK (bundle.getChildFile ("Contents/x86_64-win").getChildFile (PluginUpdater::bundleName).loadFileAsString() == "the new binary");

    const auto broken = folder.getChildFile ("broken.zip");
    broken.replaceWithText ("not a zip");
    juce::String brokenError;
    CHECK (! extractZip (broken, folder.getChildFile ("b"), brokenError));
    CHECK (brokenError.isNotEmpty());
}

#if ! JUCE_WINDOWS
TEST_CASE ("0.5.0: the Linux helper waits for the 'DAW' to end, then copies the new bundle over the installed one", "[updates]")
{
    const juce::TemporaryFile temp;
    const auto folder = temp.getFile();
    const auto newBundle = makeBundle (folder.getChildFile ("unpacked"), "new");
    const auto installed = makeBundle (folder.getChildFile ("vst3"), "old");
    installed.getChildFile ("Contents").getChildFile ("Resources").createDirectory();
    installed.getChildFile ("Contents").getChildFile ("Resources").getChildFile ("keep.txt").replaceWithText ("mine");

    juce::ChildProcess daw;   // (a process standing in for the DAW: says its own id, then sleeps)
    REQUIRE (daw.start (juce::StringArray { "/bin/sh", "-c", "echo $$; exec sleep 1" }));
    juce::String said;
    char buffer[1];
    for (int i = 0; i < 100 && ! said.containsChar ('\n'); ++i)
    {
        const auto got = daw.readProcessOutput (buffer, (int) sizeof (buffer));
        if (got > 0)
            said += juce::String::fromUTF8 (buffer, got);
        else
            juce::Thread::sleep (10);
    }
    const auto dawId = said.trim().getIntValue();
    REQUIRE (dawId > 0);
    const auto plan = PluginUpdater::installPlan (newBundle, installed, dawId, folder.getChildFile ("update log.txt"));
    const auto script = folder.getChildFile ("update.sh");
    script.replaceWithText (helperScript (plan, Platform::linux), false, false, "\n");
    std::thread reaper ([&daw] { daw.waitForProcessToFinish (10000); });   // (a zombie still answers kill -0)
    const auto started = juce::Time::getMillisecondCounterHiRes();
    juce::ChildProcess helper;
    REQUIRE (helper.start (juce::StringArray { "/bin/sh", script.getFullPathName() }));
    helper.waitForProcessToFinish (20000);
    reaper.join();
    INFO (script.loadFileAsString() + "\n---\n" + plan.log.loadFileAsString());
    CHECK (juce::Time::getMillisecondCounterHiRes() - started > 500.0);   // (it waited)
    CHECK (helper.getExitCode() == 0);
    CHECK (installed.getChildFile ("Contents/x86_64-win").getChildFile (PluginUpdater::bundleName).loadFileAsString() == "new");
    CHECK (installed.getChildFile ("Contents/Resources/keep.txt").loadFileAsString() == "mine");
    CHECK (plan.log.loadFileAsString().contains ("Copied."));
}
#endif

TEST_CASE ("0.5.0: the updater's states, with the answers handed in", "[updates]")
{
    Plugin t;
    auto& u = t.p.getUpdater();
    const auto list = releases();

    // A quiet check finding nothing: nothing shown, nothing lit.
    u.showAnswer (answerFrom (sourceAt (JucePlugin_VersionString), {}), true);
    CHECK (u.getState() == State::idle);
    CHECK (! u.isLit());
    // Finding a newer one quietly: lit, still nothing shown.
    u.showAnswer (answerFrom (sourceAt (JucePlugin_VersionString), list), true);
    CHECK (u.getState() == State::idle);
    CHECK (u.isLit());
    // Asked: READY.
    u.showAnswer (answerFrom (sourceAt (JucePlugin_VersionString), list), false);
    CHECK (u.getState() == State::ready);
    u.later();
    CHECK (u.getState() == State::idle);
    CHECK (u.isLit());   // (LATER: still lit)
    // Failed.
    Answer failed;
    failed.error = "Couldn't reach GitHub";
    u.showAnswer (failed, false);
    CHECK (u.getState() == State::failed);
    CHECK (u.getMessage() == "Couldn't reach GitHub");

    // Install: the VST3 folder writable: the helper's plan (not started in tests), waiting for the DAW.
    const juce::TemporaryFile temp;
    const auto installed = makeBundle (temp.getFile().getChildFile ("VST3"), "old");
    const auto unpacked = temp.getFile().getChildFile ("Paragon PR7-A 9.1.0");
    makeBundle (unpacked, "new");
    u.setInstalledBundleForTests (installed);
    u.install (unpacked, "9.1.0");
    CHECK (u.getState() == State::waitingForHost);
    CHECK (u.getMessage().isNotEmpty());   // (the DAW's name)
    REQUIRE (u.getStartedPlan() != nullptr);
    CHECK (u.getStartedPlan()->copies[0].from == unpacked.getChildFile (PluginUpdater::bundleName));
    CHECK (u.getStartedPlan()->copies[0].to == installed);
    CHECK (u.getStartedPlan()->waitForPid == currentProcessId());

    // Not writable (or not found): says so.
    u.setInstalledBundleForTests (temp.getFile().getChildFile ("Program Files").getChildFile (PluginUpdater::bundleName));
    u.install (unpacked, "9.1.0");
    CHECK (u.getState() == State::notWritable);
    CHECK (u.getDownloaded() == unpacked);
    // A zip with no bundle in it.
    u.install (temp.getFile().getChildFile ("empty"), "9.1.0");
    CHECK (u.getState() == State::failed);
}

TEST_CASE ("0.5.0: after the update, UPDATED TO once; nothing while the same DAW still runs", "[updates]")
{
    const juce::TemporaryFile settingsFile (".settings");
    PluginUpdater u;
    u.setForTests (settingsFile.getFile());
    const auto write = [&] (const juce::String& version, int pid)
    {
        juce::PropertiesFile f (settingsFile.getFile(), {});
        f.setValue ("updateJustInstalled", version);
        f.setValue ("updateInstallPid", pid);
        f.saveIfNeeded();
    };
    u.showAfterInstall();
    CHECK (u.getState() == State::idle);   // (nothing to say)

    write (JucePlugin_VersionString, 1);
    u.showAfterInstall();
    CHECK (u.getState() == State::installed);
    CHECK (u.getInstalledVersion() == JucePlugin_VersionString);
    u.later();
    u.showAfterInstall();
    CHECK (u.getState() == State::idle);   // (once)

    // Still the old version in the DAW that started the helper: it hasn't been closed yet. Nothing said.
    write ("99.0.0", currentProcessId());
    u.showAfterInstall();
    CHECK (u.getState() == State::idle);
    // In another DAW session and still old: it didn't install.
    write ("99.0.0", currentProcessId() + 1);
    u.showAfterInstall();
    CHECK (u.getState() == State::notInstalled);
    CHECK (u.getMessage().endsWith ("update log.txt"));
}

TEST_CASE ("0.5.0: the quiet check at most once a day, and off with CHECK ONCE A DAY off", "[updates]")
{
    const juce::TemporaryFile settingsFile (".settings");
    PluginUpdater u;
    u.setForTests (settingsFile.getFile());
    std::atomic<int> asked { 0 };
    u.setCheckerForTests ([&asked] { ++asked; return Answer(); });
    const auto waitForIt = [&u] { for (int i = 0; i < 200 && u.isBusy(); ++i) juce::Thread::sleep (5); };

    const auto now = juce::Time::getCurrentTime();
    CHECK (u.getAutoCheck());   // (on by default)
    CHECK (u.checkIfDue (now));
    waitForIt();
    CHECK (asked == 1);
    CHECK (u.getState() == State::idle);   // (quiet: nothing shown while it asks)
    CHECK (! u.checkIfDue (now + juce::RelativeTime::hours (23)));
    CHECK (u.checkIfDue (now + juce::RelativeTime::hours (25)));
    waitForIt();
    CHECK (asked == 2);
    u.setAutoCheck (false);
    CHECK (! u.getAutoCheck());
    CHECK (! u.checkIfDue (now + juce::RelativeTime::days (3)));
    CHECK (asked == 2);
}

TEST_CASE ("0.5.0: SETTINGS' key, the SETTINGS tab's dot and the update box", "[updates]")
{
    Plugin t;
    auto& u = t.p.getUpdater();
    std::unique_ptr<juce::AudioProcessorEditor> editor (t.p.createEditor());
    editor->setSize (1600, 900);
    auto* view = dynamic_cast<MainView*> (editor->getChildComponent (0));
    REQUIRE (view != nullptr);
    auto& settings = view->getSettingsPage();
    auto& panel = view->getUpdatePanel();
    CHECK (settings.getCheckUpdatesKey().getButtonText() == "CHECK FOR UPDATES");
    CHECK (settings.getAutoUpdatesToggle().getToggleState());
    CHECK (! panel.isVisible());
    CHECK (! view->isSettingsTabLit());
    CHECK (u.getState() == State::idle);   // (no quiet check in the tests)

    const auto list = releases();
    // A quiet find: the key and the tab lit, no box.
    u.showAnswer (answerFrom (sourceAt (JucePlugin_VersionString), list), true);
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (settings.getCheckUpdatesKey().getButtonText() == "UPDATE READY: 9.1.0");
    CHECK (view->isSettingsTabLit());
    CHECK (! panel.isVisible());

    // Asked: the box, the notes, the three keys.
    u.showAnswer (answerFrom (sourceAt (JucePlugin_VersionString), list), false);
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (panel.isVisible());
    CHECK (panel.getTitle() == "9.1.0 IS READY");
    CHECK (panel.getBody().contains ("Bold news."));
    CHECK (panel.getBody().contains ("9.0.0"));
    CHECK (panel.getKey (0).getButtonText() == "UPDATE");
    CHECK (panel.getKey (1).getButtonText() == "DOWNLOAD ONLY");
    CHECK (panel.getKey (2).getButtonText() == "LATER");
    CHECK (panel.getKey (0).isEnabled());
    panel.getKey (2).onClick();   // LATER
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (! panel.isVisible());

    // Up to date.
    u.showAnswer (answerFrom (sourceAt (JucePlugin_VersionString), {}), false);
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (panel.isVisible());
    CHECK (panel.getTitle() == "UP TO DATE: " + juce::String (JucePlugin_VersionString));
    CHECK (! view->isSettingsTabLit());
    CHECK (settings.getCheckUpdatesKey().getButtonText() == "CHECK FOR UPDATES");

    // Waiting for the DAW: the message names it.
    const juce::TemporaryFile temp;
    const auto unpacked = temp.getFile().getChildFile ("Paragon PR7-A 9.1.0");
    makeBundle (unpacked, "new");
    u.setInstalledBundleForTests (makeBundle (temp.getFile().getChildFile ("VST3"), "old"));
    u.install (unpacked, "9.1.0");
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (panel.getTitle() == "THE UPDATE INSTALLS WHEN YOU CLOSE " + PluginUpdater::hostName());
    CHECK (panel.getBody().contains ("Paragon PR7-A.vst3"));
    // Not writable.
    u.setInstalledBundleForTests (temp.getFile().getChildFile ("Program Files").getChildFile (PluginUpdater::bundleName));
    u.install (unpacked, "9.1.0");
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (panel.getTitle() == "YOUR VST3 FOLDER NEEDS ADMIN RIGHTS");
    CHECK (panel.getKey (0).getButtonText() == "OPEN FOLDER");

    // CHECK ONCE A DAY off, from SETTINGS, kept in the settings file.
    settings.getAutoUpdatesToggle().setToggleState (false, juce::dontSendNotification);
    settings.getAutoUpdatesToggle().onClick();
    u.dispatchPendingMessages();   // (no message loop in the tests)
    CHECK (! u.getAutoCheck());
}

TEST_CASE ("0.5.0: GitHub really asked for PR7-A's releases (needs the internet)", "[.updates-live]")
{
    auto source = PluginUpdater::source();
    source.currentVersion = "0.1.0";
    const auto answer = checkReleases (source);
    INFO (answer.error);
    REQUIRE (answer.reached);
    CHECK (answer.newer);
    REQUIRE (answer.asset.has_value());
    CHECK (answer.asset->size > 1000000);
    std::printf ("Newest: %s, %d newer releases, this computer's zip: %s (%lld bytes)\n", answer.newest.toRawUTF8(),
                 (int) answer.since.size(), answer.asset->name.toRawUTF8(), (long long) answer.asset->size);
}

//==============================================================================
// GitHub's web pages when its API says no (Updates.cpp, the family's copy): the API answers 60 requests an hour
// per internet address, shared by every family app on the computer and PR7-U, which asks for all of them at once.
TEST_CASE ("Updates: the web pages stand in when GitHub's API says no", "[updates]")
{
    using namespace paragon::updates;
    const juce::String repo = "ARYEZ/Paragon-Example";

    // The latest release's page names its tag; a repository without one shows its releases list instead.
    REQUIRE (tagFromReleasePage ("<head><meta property=\"og:url\" content=\"/ARYEZ/Paragon-Example/releases/tag/v1.4.0\" />")
             == "v1.4.0");
    REQUIRE (tagFromReleasePage ("<meta property=\"og:url\" content=\"/ARYEZ/Paragon-Example/releases\" />").isEmpty());
    REQUIRE (tagFromReleasePage ("<html>nothing</html>").isEmpty());

    // The files list: every download link once (sizes aren't on the page).
    const auto files = assetsFromFilesList (
        "<a href=\"/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Windows-VST3.zip\" rel=\"nofollow\">"
        "<a href=\"/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Windows-VST3.zip\">"
        "<a href=\"/ARYEZ/Paragon-Example/archive/refs/tags/v1.4.0.zip\">"
        "<a href=\"/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Linux-VST3.zip\">");
    REQUIRE (files.size() == 2);
    CHECK (files[0].name == "Example-v1.4.0-Windows-VST3.zip");
    CHECK (files[0].url == "https://github.com/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Windows-VST3.zip");
    CHECK (files[0].size == 0);

    // The tag's CHANGELOG.md: each version's notes; nothing newer than the tag; the files on the tag's release.
    const juce::String changelog = "# Changelog\n\n## 1.5.0\n\n- Not out yet\n\n## 1.4.0\n\n- **New** sound\n- A fix\n\n"
                                   "## 1.3.2\n\n- Older\n\n## 1.2.0\n\n- Oldest\n";
    const auto releases = releasesFromChangelog (changelog, "v1.4.0", files, repo);
    REQUIRE (releases.size() == 3);
    CHECK (releases[0].version == "1.4.0");
    CHECK (releases[0].notes == "- **New** sound\n- A fix");
    CHECK (releases[0].page == "https://github.com/ARYEZ/Paragon-Example/releases/tag/v1.4.0");
    CHECK (releases[0].assets.size() == 2);
    CHECK (releases[1].version == "1.3.2");
    CHECK (releases[1].assets.empty());

    // The answer from them is the API's: every newer version's notes, the zip for this computer.
    UpdateSource source;
    source.repository = repo;
    source.product = "Paragon Example";
    source.currentVersion = "1.3.0";
    source.windowsAsset = "-Windows-VST3.zip";
    source.linuxAsset = "-Linux-VST3.zip";
    const auto answer = answerFrom (source, releases, Platform::windows);
    CHECK (answer.reached);
    CHECK (answer.newer);
    CHECK (answer.newest == "1.4.0");
    CHECK (answer.since.size() == 2);
    REQUIRE (answer.asset.has_value());
    CHECK (answer.asset->name == "Example-v1.4.0-Windows-VST3.zip");
    CHECK (answer.notesText().contains ("1.3.2"));

    // A CHANGELOG without the tag's section (or none at all): the release is still offered, without notes.
    const auto bare = releasesFromChangelog ({}, "v2.0.0", files, repo);
    REQUIRE (bare.size() == 1);
    CHECK (bare[0].version == "2.0.0");
    CHECK (bare[0].assets.size() == 2);

    CHECK (source.latestPageUrl() == "https://github.com/ARYEZ/Paragon-Example/releases/latest");
    CHECK (source.filesListUrl ("v1.4.0") == "https://github.com/ARYEZ/Paragon-Example/releases/expanded_assets/v1.4.0");
    CHECK (source.changelogUrl ("v1.4.0") == "https://raw.githubusercontent.com/ARYEZ/Paragon-Example/v1.4.0/CHANGELOG.md");
}
