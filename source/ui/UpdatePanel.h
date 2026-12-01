#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginUpdater.h"

// CHECK FOR UPDATES' box (0.5.0), over the window as the ProgressBox is (a plug-in shouldn't open windows of its own
// over a DAW), in its look: black pearl, the red glow along the edge, the PR7 mark. It follows the PluginUpdater: shown
// for every state but idle and downloading (the ProgressBox shows the download, with its CANCEL).
//
//   x.y.z IS READY       the notes of every newer version, UPDATE / DOWNLOAD ONLY / LATER
//   UP TO DATE: x.y.z    CHECK AGAIN / CLOSE
//   THE UPDATE INSTALLS WHEN YOU CLOSE <DAW>
//   YOUR VST3 FOLDER NEEDS ADMIN RIGHTS   OPEN FOLDER / CLOSE
//   UPDATED TO x.y.z     (the next time the window opens, once)
class UpdatePanel final : public juce::Component,
                          private juce::ChangeListener
{
public:
    explicit UpdatePanel (PluginUpdater&);
    ~UpdatePanel() override;

    static constexpr int boxWidth = 760, boxHeight = 500;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();   // follows the updater's state (its change messages call it)

    // For tests.
    juce::String getTitle() const { return title; }
    juce::String getSubtitle() const { return subtitle; }
    juce::String getBody() const { return body.getText(); }
    juce::TextButton& getKey (int index) { return *keys[(size_t) juce::jlimit (0, 2, index)]; }   // left to right

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    juce::Rectangle<int> boxArea() const;
    void setKeys (std::initializer_list<std::pair<juce::String, std::function<void()>>>);

    PluginUpdater& updater;
    juce::String title, subtitle;
    juce::TextEditor body;
    juce::TextButton key0, key1, key2;
    juce::TextButton* keys[3] { &key0, &key1, &key2 };
};
