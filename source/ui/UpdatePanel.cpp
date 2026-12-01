#include "UpdatePanel.h"

#include "ui/Logo.h"
#include "ui/ParagonLookAndFeel.h"

using State = PluginUpdater::State;

namespace
{
    void styleKey (juce::TextButton& key, bool primary)
    {
        key.setColour (juce::TextButton::buttonColourId, primary ? ParagonColours::accentDim.withAlpha (0.6f) : juce::Colour (0xff151217));
        key.setColour (juce::TextButton::textColourOffId, primary ? ParagonColours::accent : ParagonColours::text);
    }

    const juce::String vst3Name (PluginUpdater::bundleName);
}

UpdatePanel::UpdatePanel (PluginUpdater& u) : updater (u)
{
    setInterceptsMouseClicks (true, true);   // over the window: nothing under it is clicked meanwhile
    body.setMultiLine (true, true);
    body.setReadOnly (true);
    body.setScrollbarsShown (true);
    body.setCaretVisible (false);
    body.setFont (juce::FontOptions (14.0f));
    // (the family's colours only: JUCE's own defaults include blue)
    body.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff070608));
    body.setColour (juce::TextEditor::textColourId, ParagonColours::text);
    body.setColour (juce::TextEditor::outlineColourId, ParagonColours::panelEdge);
    body.setColour (juce::TextEditor::focusedOutlineColourId, ParagonColours::panelEdge);
    body.setColour (juce::TextEditor::highlightColourId, ParagonColours::accentDim);
    body.setColour (juce::TextEditor::highlightedTextColourId, ParagonColours::text);
    addAndMakeVisible (body);
    for (auto* key : keys)
    {
        key->setWantsKeyboardFocus (false);
        addChildComponent (*key);
    }
    updater.addChangeListener (this);
    refresh();
}

UpdatePanel::~UpdatePanel()
{
    updater.removeChangeListener (this);
}

void UpdatePanel::setKeys (std::initializer_list<std::pair<juce::String, std::function<void()>>> list)
{
    size_t i = 0;
    for (const auto& [text, action] : list)
    {
        auto& key = *keys[i];
        key.setButtonText (text);
        key.onClick = action;
        key.setEnabled (action != nullptr);
        styleKey (key, i == 0);
        key.setVisible (true);
        ++i;
    }
    for (; i < 3; ++i)
        keys[i]->setVisible (false);
    resized();
}

void UpdatePanel::refresh()
{
    const auto state = updater.getState();
    const auto& answer = updater.getAnswer();
    const juce::String running (JucePlugin_VersionString);
    const auto close = [this] { updater.later(); };
    const auto checkAgain = [this] { updater.check(); };
    juce::String text;

    switch (state)
    {
        case State::idle:
        case State::downloading:
            setVisible (false);
            return;

        case State::checking:
            title = "CHECKING FOR UPDATES";
            subtitle = "ASKING GITHUB FOR PARAGON PR7-A'S RELEASES";
            text = "This takes a few seconds. PR7-A plays on meanwhile.";
            setKeys ({ { "CLOSE", close } });
            break;

        case State::upToDate:
            title = "UP TO DATE: " + running;
            subtitle = "THIS IS THE NEWEST PARAGON PR7-A";
            text = "Nothing to do. With CHECK ONCE A DAY on (SETTINGS > ABOUT), PR7-A looks for a new version once a day "
                   "when its window opens, and lights CHECK FOR UPDATES if there is one.";
            setKeys ({ { "CLOSE", close }, { "CHECK AGAIN", checkAgain } });
            break;

        case State::failed:
            title = answer.reached && answer.newer ? "THE UPDATE DIDN'T WORK" : "COULDN'T CHECK FOR UPDATES";
            subtitle = updater.getMessage().toUpperCase();
            text = answer.reached && answer.newer
                       ? "Nothing was changed: the PR7-A you have still works as before. A part-downloaded file has been "
                         "deleted. Try again, or download it from the release's page:\n" + (answer.since.empty() ? juce::String() : answer.since.front().page)
                       : juce::String ("Nothing was changed. Check the computer is online and try again in a while "
                                       "(GitHub only answers a computer 60 times an hour).");
            setKeys ({ { "CLOSE", close }, { "TRY AGAIN", checkAgain } });
            break;

        case State::ready:
        {
            title = answer.newest + " IS READY";
            subtitle = updater.getMessage().isNotEmpty() ? updater.getMessage().toUpperCase()
                                                         : "YOU HAVE " + running + ". WHAT'S NEW:";
            text = answer.notesText (PluginUpdater::source().notesEndAt);
            const auto canDownload = answer.asset.has_value();
            setKeys ({ { "UPDATE", canDownload ? std::function<void()> ([this] { updater.download (true); }) : nullptr },
                       { "DOWNLOAD ONLY", canDownload ? std::function<void()> ([this] { updater.download (false); }) : nullptr },
                       { "LATER", close } });
            break;
        }

        case State::downloaded:
            title = answer.newest + " DOWNLOADED";
            subtitle = "SAVED IN " + updater.getDownloaded().getParentDirectory().getFullPathName().toUpperCase();
            text = "To install it by hand: close your DAW, unzip " + updater.getDownloaded().getFileName() + " and copy "
                 + vst3Name + " over the old one in your VST3 folder (on Windows usually C:\\Program Files\\Common Files\\VST3).\n\n"
                 + "Or press UPDATE next time and PR7-A does it for you when you close your DAW.";
            setKeys ({ { "OPEN FOLDER", [this] { updater.getDownloaded().revealToUser(); } }, { "CLOSE", close } });
            break;

        case State::waitingForHost:
            title = "THE UPDATE INSTALLS WHEN YOU CLOSE " + updater.getMessage();
            subtitle = "PARAGON PR7-A " + updater.getInstalledVersion() + " IS DOWNLOADED AND UNPACKED";
            text = "PR7-A can't replace itself while " + updater.getMessage() + " has it loaded, so a small helper waits "
                   "for " + updater.getMessage() + " to close, then copies the new " + vst3Name + " over this one. "
                   "Nothing restarts: open your DAW again whenever you like, and PR7-A says UPDATED TO "
                 + updater.getInstalledVersion() + ".\n\n"
                   "Keep working meanwhile: this PR7-A plays on as it is. If a black command window appears, leave it open "
                   "(it's the helper waiting); it closes by itself after copying. What it did is written to "
                   "update log.txt in " + PluginUpdater::source().downloadFolder.getFullPathName() + ".";
            setKeys ({ { "CLOSE", close } });
            break;

        case State::notWritable:
            title = "YOUR VST3 FOLDER NEEDS ADMIN RIGHTS";
            subtitle = "PR7-A CAN'T COPY ITSELF INTO " + (updater.getMessage().isNotEmpty() ? updater.getMessage().toUpperCase()
                                                                                             : juce::String ("ITS VST3 FOLDER"));
            text = "Windows only lets programs run as administrator write there. The folder with the new version has "
                   "opened: close your DAW, then copy " + vst3Name + " from it into "
                 + (updater.getMessage().isNotEmpty() ? updater.getMessage() : juce::String ("your VST3 folder"))
                 + ", replacing the old one (Windows asks for permission).\n\nThe new version is in:\n"
                 + updater.getDownloaded().getFullPathName();
            setKeys ({ { "OPEN FOLDER", [this] { updater.getDownloaded().startAsProcess(); } }, { "CLOSE", close } });
            break;

        case State::installed:
            title = "UPDATED TO " + updater.getInstalledVersion();
            subtitle = "PARAGON PR7-A HAS BEEN UPDATED";
            text = "The new version is the one running now. Its notes are on its release page, and in CHECK FOR UPDATES "
                   "next time there's a newer one.";
            setKeys ({ { "CLOSE", close } });
            break;

        case State::notInstalled:
            title = "THE UPDATE TO " + updater.getInstalledVersion() + " DIDN'T INSTALL";
            subtitle = "STILL " + running + ": SEE UPDATE LOG.TXT";
            text = "The helper couldn't copy the new version over this one (a DAW still had it open, or the folder was "
                   "locked). What it did is in:\n" + updater.getMessage() + "\n\nCHECK FOR UPDATES and UPDATE again, or "
                   "copy it by hand from the Updates folder.";
            setKeys ({ { "OPEN LOG", [this] { juce::File (updater.getMessage()).revealToUser(); } }, { "CLOSE", close },
                       { "CHECK AGAIN", checkAgain } });
            break;
    }

    body.setText (text, false);
    body.moveCaretToTop (false);
    setVisible (true);
    toFront (false);
    repaint();
}

juce::Rectangle<int> UpdatePanel::boxArea() const
{
    return getLocalBounds().withSizeKeepingCentre (juce::jmin (boxWidth, getWidth() - 20), juce::jmin (boxHeight, getHeight() - 20));
}

void UpdatePanel::resized()
{
    auto area = boxArea().reduced (24, 20);
    auto keyRow = area.removeFromBottom (32);
    for (auto* key : keys)
        if (key->isVisible())
        {
            key->setBounds (keyRow.removeFromLeft (key == &key0 ? 170 : 150));
            keyRow.removeFromLeft (10);
        }
    area.removeFromBottom (14);
    area.removeFromTop (34 + 10 + 22 + 12);   // the mark and title, the subtitle
    body.setBounds (area);
}

void UpdatePanel::paint (juce::Graphics& g)
{
    // The window under it dimmed; the box in the ProgressBox's look.
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    const auto bounds = boxArea().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff0c0a0d));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (ParagonColours::glow.withAlpha (0.35f));
    g.drawRoundedRectangle (bounds.reduced (1.5f), 7.0f, 3.0f);
    g.setColour (ParagonColours::glow);
    g.drawRoundedRectangle (bounds, 8.0f, 1.2f);

    auto area = bounds.reduced (24.0f, 20.0f);
    auto top = area.removeFromTop (34.0f);
    Logo::drawMark (g, top.removeFromLeft (34.0f).reduced (2.0f), juce::Justification::centredLeft,
                    { juce::Colours::white, ParagonColours::glow, {}, {}, 1.0f, true });
    top.removeFromLeft (12.0f);
    g.setColour (ParagonColours::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawFittedText (title, top.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    area.removeFromTop (10.0f);
    g.setColour (updater.getState() == State::failed || updater.getState() == State::notInstalled ? ParagonColours::glow
                                                                                                    : ParagonColours::accent);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawFittedText (subtitle, area.removeFromTop (22.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
}
