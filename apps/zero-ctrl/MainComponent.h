#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "CalibrationManager.h"
#include "CvOutputRouter.h"
#include "ZeroCtrlModel.h"
#include "StepButton.h"
#include "LedMeter.h"

#include <atomic>
#include <memory>
#include <array>

class MainComponent final : public juce::Component,
                            private juce::AudioIODeviceCallback,
                            private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    // Audio callback
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    // Timer callback for UI updates
    void timerCallback() override;

    // UI initialization
    void initialiseControls();
    void updatePlayButtonState();
    void updateAudioDeviceList();
    void selectAudioDevice(int index);
    void createStepKnob(juce::Slider& knob, int stepIndex, float minVal, float maxVal, float defaultVal,
                        std::function<void(int, float)> onChange);

    // CV voltage calculation
    float stepStateToCvVoltage(const cvseq::StepState& state) const noexcept;
    float timeToGateLength(float timeCv, double sampleRate) const noexcept;

    // Audio device management
    juce::AudioDeviceManager deviceManager_;

    // Sequencer model
    cvseq::ZeroCtrlModel model_;
    cvseq::CvOutputRouter router_;
    cvseq::CalibrationManager calibrationManager_;

    // UI Components - Hardware Style
    std::array<std::unique_ptr<StepButton>, 8> stepButtons_;

    // Per-step knobs (3 per step: pitch, time, strength)
    std::array<std::unique_ptr<juce::Slider>, 8> pitchKnobs_;
    std::array<std::unique_ptr<juce::Slider>, 8> timeKnobs_;
    std::array<std::unique_ptr<juce::Slider>, 8> strengthKnobs_;

    // Labels for knob rows
    juce::Label pitchRowLabel_;
    juce::Label timeRowLabel_;
    juce::Label strengthRowLabel_;

    juce::TextButton playStopButton_{"■ STOP"};
    juce::Slider bpmSlider_;
    juce::Label bpmLabel_;
    juce::ComboBox directionSelector_;
    juce::Label directionLabel_;
    juce::ComboBox sequenceLengthSelector_;
    juce::Label sequenceLengthLabel_;
    juce::Label statusLabel_;
    juce::ComboBox audioDeviceSelector_;
    juce::Label audioDeviceLabel_;
    juce::TextButton refreshDevicesButton_{"Refresh Devices"};

    // Audio state
    std::atomic<double> currentSampleRate_{48000.0};
    std::atomic<int> currentStepForDisplay_{0};
    int lastStep_{-1};  // Track step changes (audio thread only)

    // Gate timing (audio thread only - no atomics needed)
    int gateRemainingSamples_{0};

    // Display values (atomic for UI thread access)
    std::atomic<float> currentPitchCv_{0.0f};
    std::atomic<float> currentGateCv_{0.0f};
    std::atomic<float> currentTimeCv_{0.0f};
    std::atomic<float> currentStrengthCv_{0.0f};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
