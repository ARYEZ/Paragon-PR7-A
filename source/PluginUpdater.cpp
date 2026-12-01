#include "PluginUpdater.h"

#include <juce_audio_processors/juce_audio_processors.h>

using namespace paragon::updates;

namespace
{
    // PR7-A's settings file: the one FINISH keeps (it opens the file afresh each time too, so neither loses the other's keys).
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Paragon PR7-A";
        options.folderName = "Paragon";
        options.filenameSuffix = "settings";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    constexpr auto autoKey = "updateCheckAuto";             // CHECK ONCE A DAY (on by default)
    constexpr auto lastCheckKey = "updateLastCheck";        // when the last quiet check was (ms since 1970)
    constexpr auto justInstalledKey = "updateJustInstalled"; // the version UPDATE handed to the helper
    constexpr auto installPidKey = "updateInstallPid";      // the DAW's process id it waited for

    constexpr juce::int64 day = 24 * 60 * 60 * 1000;
}

PluginUpdater::PluginUpdater() = default;

PluginUpdater::~PluginUpdater()
{
    // (the jobs first: each cancels and waits for its thread)
    downloadJob.reset();
    job.reset();
}

UpdateSource PluginUpdater::source()
{
    UpdateSource s;
    s.repository = "ARYEZ/Paragon-PR7-A";
    s.product = "Paragon PR7-A";
    s.currentVersion = JucePlugin_VersionString;
    // As the release job names them: ParagonPR7-A-v0.5.0-Windows-VST3.zip, ...-Linux-VST3.zip (no macOS build).
    s.windowsAsset = "-Windows-VST3.zip";
    s.linuxAsset = "-Linux-VST3.zip";
    s.macAsset = {};
    s.downloadFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                           .getChildFile ("Paragon").getChildFile ("Paragon PR7-A").getChildFile ("Updates");
    s.timeoutMs = 10000;
    return s;
}

juce::File PluginUpdater::findVst3Bundle (const juce::File& module)
{
    // The binary itself is called "<name>.vst3" on Windows too, so start from the folder it's in.
    for (auto folder = module.getParentDirectory(); folder.getFullPathName().isNotEmpty(); folder = folder.getParentDirectory())
    {
        if (folder.isDirectory() && folder.hasFileExtension ("vst3"))
            return folder;
        if (folder == folder.getParentDirectory())
            break;   // (the root)
    }
    return {};
}

juce::File PluginUpdater::installedBundle()
{
    return findVst3Bundle (juce::File::getSpecialLocation (juce::File::currentExecutableFile));
}

juce::File PluginUpdater::findUnpackedBundle (const juce::File& folder)
{
    if (folder.getChildFile (bundleName).isDirectory())
        return folder.getChildFile (bundleName);
    for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*", juce::File::findDirectories))
        if (entry.getFile().getFileName() == bundleName)
            return entry.getFile();
    return {};
}

juce::String PluginUpdater::hostName()
{
    const juce::PluginHostType host;
    juce::String name (host.getHostDescription());
    if (name.isEmpty() || name == "Unknown")
        name = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileNameWithoutExtension();
    return name.isNotEmpty() ? name.toUpperCase() : juce::String ("YOUR DAW");
}

HelperPlan PluginUpdater::installPlan (const juce::File& newBundle, const juce::File& installed, int pid, const juce::File& log)
{
    HelperPlan plan;
    plan.copies.push_back ({ newBundle, installed });   // (a folder: its contents into the installed one)
    plan.waitForPid = pid;
    // A DAW stays open for hours: the helper waits up to a week (its log says so if it gave up).
    plan.waitSeconds = 7 * 24 * 60 * 60;
    plan.log = log;
    return plan;   // thenStart: none (a plug-in doesn't start its DAW again)
}

//==============================================================================
std::unique_ptr<juce::PropertiesFile> PluginUpdater::openSettings() const
{
    if (settingsForTests != juce::File())
        return std::make_unique<juce::PropertiesFile> (settingsForTests, juce::PropertiesFile::Options());
    return std::make_unique<juce::PropertiesFile> (settingsOptions());
}

bool PluginUpdater::getAutoCheck() const
{
    return openSettings()->getBoolValue (autoKey, true);
}

void PluginUpdater::setAutoCheck (bool on)
{
    auto settings = openSettings();
    settings->setValue (autoKey, on);
    settings->saveIfNeeded();
    sendChangeMessage();
}

void PluginUpdater::setForTests (const juce::File& settingsFile)
{
    settingsForTests = settingsFile;
    testing = true;
}

bool PluginUpdater::isBusy() const noexcept
{
    return state == State::checking || state == State::downloading
        || (job != nullptr && ! job->isFinished()) || (downloadJob != nullptr && ! downloadJob->isFinished());
}

void PluginUpdater::setState (State newState, const juce::String& why)
{
    state = newState;
    message = why;
    sendChangeMessage();
}

//==============================================================================
void PluginUpdater::check (bool quietly)
{
    if (isBusy())
        return;
    if (! quietly)
        setState (State::checking);
    job = std::make_unique<Job<Answer>> ([checker = checkerForTests] (const std::atomic<bool>& cancelled)
                                         { return checker != nullptr ? checker() : checkReleases (source(), &cancelled); },
                                         [this, quietly] (Answer a) { showAnswer (a, quietly); });
}

bool PluginUpdater::checkIfDue (juce::Time now)
{
    if (isBusy() || ! getAutoCheck())
        return false;
    auto settings = openSettings();
    const auto last = (juce::int64) settings->getValue (lastCheckKey, "0").getLargeIntValue();
    if (last > 0 && now.toMilliseconds() - last < day && now.toMilliseconds() >= last)
        return false;
    settings->setValue (lastCheckKey, juce::String (now.toMilliseconds()));
    settings->saveIfNeeded();
    check (true);
    return true;
}

void PluginUpdater::showAnswer (const Answer& a, bool quietly)
{
    answer = a;
    lit = a.reached && a.newer;
    if (quietly)
    {
        // Only the key lit (or not): a quiet check never puts anything in front of the owner.
        if (state == State::checking)
            state = State::idle;
        sendChangeMessage();
        return;
    }
    if (! a.reached)
        setState (State::failed, a.error);
    else if (a.newer)
        setState (State::ready, a.asset.has_value() ? juce::String() : a.noAsset);
    else
        setState (State::upToDate);
}

void PluginUpdater::download (bool thenInstall)
{
    if (isBusy() || ! answer.asset.has_value())
        return;
    const auto asset = *answer.asset;
    const auto version = answer.newest;
    progress = 0.0;
    setState (State::downloading);
    downloadJob = std::make_unique<Job<Downloaded>> (
        [this, asset, version, thenInstall] (const std::atomic<bool>& cancelled)
        {
            Downloaded result;
            const auto src = source();
            result.zip = downloadAsset (asset, src.downloadFolder, src, result.error, &cancelled,
                                        [this] (double p) { progress = p; });
            result.cancelled = cancelled.load();
            if (result.error.isEmpty() && thenInstall)
            {
                result.unpacked = src.downloadFolder.getChildFile ("Paragon PR7-A " + version);
                if (! extractZip (result.zip, result.unpacked, result.error))
                    result.unpacked = juce::File();
            }
            return result;
        },
        [this, version, thenInstall] (Downloaded result)
        {
            if (result.error.isNotEmpty())
            {
                // (downloadAsset has deleted a failed or short download)
                setState (State::failed, result.error);
                return;
            }
            if (! thenInstall)
            {
                downloaded = result.zip;
                setState (State::downloaded);
                return;
            }
            install (result.unpacked, version);
        });
}

void PluginUpdater::cancel()
{
    if (state != State::downloading)
        return;
    // Destroying the job cancels it and waits for its thread: downloadAsset stops at its next read and deletes the
    // part file. Back to the notes, so UPDATE can be pressed again.
    downloadJob.reset();
    setState (State::ready);
}

void PluginUpdater::later()
{
    if (state == State::downloading)
        cancel();
    if (job != nullptr && ! job->isFinished())
        job.reset();   // (closing a check still asking)
    setState (State::idle);
}

void PluginUpdater::install (const juce::File& unpackedFolder, const juce::String& version)
{
    const auto newBundle = findUnpackedBundle (unpackedFolder);
    if (newBundle == juce::File())
    {
        setState (State::failed, "The zip has no " + juce::String (bundleName) + " in it");
        return;
    }
    downloaded = unpackedFolder;
    const auto installed = bundleForTests != juce::File() ? bundleForTests : installedBundle();
    const auto binaryFolder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    const auto writable = installed != juce::File() && paragon::updates::canWriteTo (installed.getParentDirectory())
                       && paragon::updates::canWriteTo (installed)
                       && (bundleForTests != juce::File() || paragon::updates::canWriteTo (binaryFolder));
    if (! writable)
    {
        // Program Files without admin rights (or not found): the owner copies it by hand, with the DAW closed.
        if (! testing)
            unpackedFolder.startAsProcess();
        setState (State::notWritable, installed != juce::File() ? installed.getParentDirectory().getFullPathName() : juce::String());
        return;
    }
    const auto folder = source().downloadFolder;
    const auto plan = installPlan (newBundle, installed, currentProcessId(), folder.getChildFile ("update log.txt"));
    if (testing)
        startedPlan = std::make_unique<HelperPlan> (plan);
    else
    {
        juce::String error;
        if (! startHelper (plan, folder, error))
        {
            setState (State::failed, error);
            return;
        }
    }
    auto settings = openSettings();
    settings->setValue (justInstalledKey, version);
    settings->setValue (installPidKey, currentProcessId());
    settings->saveIfNeeded();
    installedVersion = version;
    setState (State::waitingForHost, hostName());
}

void PluginUpdater::showAfterInstall()
{
    auto settings = openSettings();
    const auto version = settings->getValue (justInstalledKey);
    if (version.isEmpty())
        return;
    const auto running = juce::String (JucePlugin_VersionString);
    if (compareVersions (running, version) >= 0)
    {
        installedVersion = running;
        settings->removeValue (justInstalledKey);
        settings->removeValue (installPidKey);
        settings->saveIfNeeded();
        setState (State::installed);
        return;
    }
    // Still the old one. In the same DAW session that's expected (the helper waits for it to close): say nothing.
    if (settings->getIntValue (installPidKey) == currentProcessId())
        return;
    installedVersion = version;
    settings->removeValue (justInstalledKey);
    settings->removeValue (installPidKey);
    settings->saveIfNeeded();
    setState (State::notInstalled, source().downloadFolder.getChildFile ("update log.txt").getFullPathName());
}
