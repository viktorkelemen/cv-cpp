#include "MainComponent.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
constexpr int kMinMidiNote = 60;   // C4
constexpr int kMaxMidiNote = 84;   // C6
constexpr int kReferenceMidiNote = 60; // C4 defines 0 V reference
constexpr float kDigitalPerVolt = 0.1f; // ES-8 needs ~0.1f digital per volt
constexpr float kSemitoneStep = kDigitalPerVolt / 12.0f;
} // namespace

CalibrationMainComponent::CalibrationMainComponent()
    : deviceSelector(deviceManager,
                     0, 0,
                     1, 8,
                     false, false, true, false)
{
    setSize(720, 520);

    deviceHeading.setText("Output Device", juce::dontSendNotification);
    const juce::Font headingFont { juce::FontOptions(16.0f, juce::Font::bold) };
    deviceHeading.setFont(headingFont);
    addAndMakeVisible(deviceHeading);

    addAndMakeVisible(deviceSelector);

    channelHeading.setText("Channel", juce::dontSendNotification);
    channelHeading.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(channelHeading);

    for (int i = 0; i < 8; ++i)
        channelSelector.addItem("Output " + juce::String(i + 1), i + 1);
    channelSelector.setSelectedId(1, juce::dontSendNotification);
    channelSelector.onChange = [this]()
    {
        const int selectedId = channelSelector.getSelectedId();
        if (selectedId > 0)
            selectedChannel.store(selectedId - 1);
        updateStatusLabel();
    };
    addAndMakeVisible(channelSelector);

    noteHeading.setText("Note (C4-C6)", juce::dontSendNotification);
    noteHeading.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(noteHeading);

    for (int midi = kMinMidiNote; midi <= kMaxMidiNote; ++midi)
        noteSelector.addItem(noteNameForMidi(midi), midi);
    noteSelector.setSelectedId(kMinMidiNote, juce::dontSendNotification);
    noteSelector.onChange = [this]()
    {
        const int midi = noteSelector.getSelectedId();
        if (midi > 0)
            updateNoteSelection(midi);
    };
    addAndMakeVisible(noteSelector);

    enableCvToggle.setClickingTogglesState(true);
    enableCvToggle.setToggleState(false, juce::dontSendNotification);
    enableCvToggle.onClick = [this]()
    {
        const bool active = enableCvToggle.getToggleState();
        if (active)
            currentDigitalValue.store(digitalValueForMidi(selectedMidiNote.load()));
        else
            currentDigitalValue.store(0.0f);

        sendCv.store(active);
        updateStatusLabel();
    };
    addAndMakeVisible(enableCvToggle);

    statusLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(statusLabel);

    auto initialiseError = deviceManager.initialise(0, 8, nullptr, true);
    if (initialiseError.isNotEmpty())
        statusLabel.setText("Audio init error: " + initialiseError, juce::dontSendNotification);
    else
        attemptToSelectEs8();

    updateNoteSelection(kMinMidiNote);
    updateStatusLabel();

    deviceManager.addAudioCallback(this);
}

CalibrationMainComponent::~CalibrationMainComponent()
{
    deviceManager.removeAudioCallback(this);
}

void CalibrationMainComponent::resized()
{
    auto bounds = getLocalBounds().reduced(20);
    const int controlHeight = 28;
    const int gap = 10;

    deviceHeading.setBounds(bounds.removeFromTop(controlHeight));
    bounds.removeFromTop(gap);

    const int selectorHeight = 200;
    deviceSelector.setBounds(bounds.removeFromTop(selectorHeight));
    bounds.removeFromTop(gap * 2);

    {
        auto row = bounds.removeFromTop(controlHeight);
        auto labelArea = row.removeFromLeft(120);
        channelHeading.setBounds(labelArea);
        row.removeFromLeft(8);
        channelSelector.setBounds(row.removeFromLeft(160));
    }

    bounds.removeFromTop(gap);

    {
        auto row = bounds.removeFromTop(controlHeight);
        auto labelArea = row.removeFromLeft(120);
        noteHeading.setBounds(labelArea);
        row.removeFromLeft(8);
        noteSelector.setBounds(row.removeFromLeft(180));
    }

    bounds.removeFromTop(gap);

    enableCvToggle.setBounds(bounds.removeFromTop(controlHeight));
    bounds.removeFromTop(gap);

    statusLabel.setBounds(bounds.removeFromTop(controlHeight));
}

void CalibrationMainComponent::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                           int numInputChannels,
                                                           float* const* outputChannelData,
                                                           int numOutputChannels,
                                                           int numSamples,
                                                           const juce::AudioIODeviceCallbackContext& context)
{
    juce::ignoreUnused(inputChannelData, numInputChannels, context);

    const bool isActive = sendCv.load();
    const int channel = selectedChannel.load();
    const float value = isActive ? currentDigitalValue.load() : 0.0f;

    for (int ch = 0; ch < numOutputChannels; ++ch)
    {
        const float outputValue = (isActive && ch == channel) ? value : 0.0f;
        if (auto* channelData = outputChannelData[ch])
            juce::FloatVectorOperations::fill(channelData, juce::jlimit(-1.0f, 1.0f, outputValue), numSamples);
    }
}

void CalibrationMainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    juce::ignoreUnused(device);
    juce::MessageManager::callAsync([this]() { updateStatusLabel(); });
}

void CalibrationMainComponent::audioDeviceStopped()
{
    juce::MessageManager::callAsync([this]()
    {
        statusLabel.setText("Status: Audio device stopped", juce::dontSendNotification);
    });
}

void CalibrationMainComponent::attemptToSelectEs8()
{
    bool foundEs8 = false;

    if (auto* deviceType = deviceManager.getCurrentDeviceTypeObject())
    {
        const auto outputNames = deviceType->getDeviceNames(false);
        for (const auto& name : outputNames)
        {
            if (name.containsIgnoreCase("ES-8") ||
                name.containsIgnoreCase("ES8") ||
                name.containsIgnoreCase("ESX"))
            {
                juce::AudioDeviceManager::AudioDeviceSetup setup;
                deviceManager.getAudioDeviceSetup(setup);
                if (setup.outputDeviceName != name)
                {
                    setup.outputDeviceName = name;
                    deviceManager.setAudioDeviceSetup(setup, true);
                }
                foundEs8 = true;
                break;
            }
        }
    }

    if (!foundEs8)
        statusLabel.setText("Status: Select an output device (ES-8 preferred)", juce::dontSendNotification);
}

void CalibrationMainComponent::updateStatusLabel()
{
    const auto* device = deviceManager.getCurrentAudioDevice();
    const bool active = sendCv.load();
    const int channel = selectedChannel.load() + 1;
    const int midi = selectedMidiNote.load();
    const juce::String note = noteNameForMidi(midi);
    const float voltage = voltageForMidi(midi);

    juce::String status;
    if (device == nullptr)
    {
        status = "Status: No audio device";
    }
    else if (!active)
    {
        status = "Status: Armed for " + note + " on channel " + juce::String(channel) +
                 " (" + device->getName() + ")";
    }
    else
    {
        status = "Status: Sending " + note + " (" + juce::String(voltage, 2) + " V) on channel " +
                 juce::String(channel);
    }

    statusLabel.setText(status, juce::dontSendNotification);
}

void CalibrationMainComponent::updateNoteSelection(int midiNote)
{
    selectedMidiNote.store(midiNote);
    const float digitalValue = digitalValueForMidi(midiNote);
    if (sendCv.load())
        currentDigitalValue.store(digitalValue);
    updateStatusLabel();
}

juce::String CalibrationMainComponent::noteNameForMidi(int midiNote)
{
    static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int clamped = juce::jlimit(0, 127, midiNote);
    const int noteIndex = clamped % 12;
    const int octave = (clamped / 12) - 1;
    return juce::String(noteNames[noteIndex]) + juce::String(octave);
}

float CalibrationMainComponent::digitalValueForMidi(int midiNote)
{
    return static_cast<float>(midiNote - kReferenceMidiNote) * kSemitoneStep;
}

float CalibrationMainComponent::voltageForMidi(int midiNote)
{
    return digitalValueForMidi(midiNote) / kDigitalPerVolt;
}
