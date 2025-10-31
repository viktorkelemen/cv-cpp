#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>

class CalibrationMainComponent final : public juce::Component,
                                       private juce::AudioIODeviceCallback
{
public:
    CalibrationMainComponent();
    ~CalibrationMainComponent() override;

    void resized() override;

private:
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    void attemptToSelectEs8();
    void updateStatusLabel();
    void updateNoteSelection(int midiNote);
    static juce::String noteNameForMidi(int midiNote);
    static float digitalValueForMidi(int midiNote);
    static float voltageForMidi(int midiNote);

    juce::AudioDeviceManager deviceManager;
    juce::AudioDeviceSelectorComponent deviceSelector;
    juce::Label deviceHeading;
    juce::Label channelHeading;
    juce::ComboBox channelSelector;
    juce::Label noteHeading;
    juce::ComboBox noteSelector;
    juce::ToggleButton enableCvToggle { "Enable CV" };
    juce::Label statusLabel;

    std::atomic<int> selectedChannel { 0 };
    std::atomic<int> selectedMidiNote { 60 }; // C4
    std::atomic<float> currentDigitalValue { 0.0f };
    std::atomic<bool> sendCv { false };
};
