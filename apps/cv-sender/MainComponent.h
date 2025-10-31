#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <array>
#include <memory>
#include <random>

#include "AdsrEnvelope.h"
#include "GridComponent.h"
#include "GridModel.h"

struct VoiceState
{
    bool enabled = true;
    float bpmRatio = 1.0f;      // Tempo multiplier (0.25× to 4×)
    float xWeight = 0.5f;       // X-axis weighting for grid navigation
    float yWeight = 0.5f;       // Y-axis weighting for grid navigation
    int noteOffset = 0;         // Semitone offset for harmony
    float density = 1.0f;       // Probability modifier (0-1)
    int phaseOffset = 0;        // Step offset (-32 to +32)

    // Runtime state
    int currentStep = 0;
    double stepAccumulator = 0.0;
};

enum class ChannelSource
{
    none = 0,
    manualCv,
    sequencerPitch1,
    sequencerGate1,
    sequencerPitch2,
    sequencerGate2,
    sequencerPitch3,
    sequencerGate3,
    clockOut,
};

class MainComponent final : public juce::Component,
                            private juce::AudioIODeviceCallback,
                            private juce::Timer
{
public:
    static constexpr int kVoiceCount = 3;

    MainComponent();
    ~MainComponent() override;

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

    void updateButtonState();
    void updateSequencerState(bool isRunning);
    void updateSelectedCellInfo(juce::Point<int> cell);
    void initialiseScaleSelector();
    void initialiseOctaveSelector();
    void initialiseCellInspector();
    void updateCellInspectorValues();
    void initialiseAdsrControls();
    void applyAdsrPreset(int presetId);
    void initialiseVoiceControls();
    void startSequencerPlayback();
    void stopSequencerPlayback();
    void timerCallback() override;
    void advanceSequencerStep();
    void advanceVoiceStep(int voiceIndex, double intervalMs);
    float cellSemitoneToVoltage(const cvseq::GridCell& cell, int semitoneOffset = 0) const;
    void updateVoiceCalibration(int index, double semitoneOffset);
    void initialiseChannelSelectors();
    void updateChannelAssignment(int channelIndex, int selectionId);
    static int channelSourceToMenuId(ChannelSource source);
    static ChannelSource menuIdToChannelSource(int id);
    void updateGateAndClockTimers(int samplesPerBlock);
    void previewCell(juce::Point<int> cell);
    bool isCvModeActive() const noexcept;
    void renderPreviewAudio(float* const* outputChannelData, int numOutputChannels, int numSamples);

    juce::AudioDeviceManager deviceManager;
    juce::Viewport sidebarViewport;
    juce::Component sidebarContent;
    juce::AudioDeviceSelectorComponent deviceSelector;
    juce::TextButton testAudioButton { "Test Audio" };
    juce::TextButton sendCvButton { "Send CV" };
    juce::ToggleButton sineWaveOutputButton { "Sine Wave Audio Output" };
    juce::TextButton startSequencerButton { "Start Sequencer" };
    juce::TextButton randomizeButton { "Randomize Grid" };
    juce::Slider bpmSlider;
    juce::Label bpmLabel;
    juce::ComboBox patternSelector;
    juce::Label patternLabel;
    juce::Slider patternDepthSlider;
    juce::Label patternDepthLabel;
    juce::ComboBox scaleSelector;
    juce::Label scaleLabel;
    juce::ComboBox octaveSelector;
    juce::Label octaveLabel;
    juce::Slider gridWidthSlider;
    juce::Slider gridHeightSlider;
    juce::Label gridWidthLabel;
    juce::Label gridHeightLabel;
    juce::Label statusLabel;
    juce::Label selectedCellLabel;

    // Cell Inspector Controls
    juce::Label cellInspectorTitle;
    juce::Slider cellProbabilitySlider;
    juce::Label cellProbabilityLabel;
    juce::Slider cellVelocitySlider;
    juce::Label cellVelocityLabel;
    juce::Slider cellRatchetSlider;
    juce::Label cellRatchetLabel;
    juce::ComboBox cellJumpSelector;
    juce::Label cellJumpLabel;
    juce::Slider cellCv1Slider;
    juce::Label cellCv1Label;
    juce::Slider cellCv2Slider;
    juce::Label cellCv2Label;

    // ADSR Controls
    juce::Label adsrTitle;
    juce::ComboBox adsrPresetSelector;
    juce::Label adsrPresetLabel;
    juce::Slider adsrAttackSlider;
    juce::Label adsrAttackLabel;
    juce::Slider adsrDecaySlider;
    juce::Label adsrDecayLabel;
    juce::Slider adsrSustainSlider;
    juce::Label adsrSustainLabel;
    juce::Slider adsrReleaseSlider;
    juce::Label adsrReleaseLabel;

    // Per-Voice Controls (3 voices)
    juce::Label voiceTitle;
    std::array<std::unique_ptr<juce::ToggleButton>, kVoiceCount> voiceEnableButtons;
    std::array<std::unique_ptr<juce::Label>, kVoiceCount> voiceLabels;
    std::array<std::unique_ptr<juce::ComboBox>, kVoiceCount> voiceTempoSelectors;
    std::array<std::unique_ptr<juce::Label>, kVoiceCount> voiceTempoLabels;
    std::array<std::unique_ptr<juce::Slider>, kVoiceCount> voiceNoteOffsetSliders;
    std::array<std::unique_ptr<juce::Label>, kVoiceCount> voiceNoteOffsetLabels;
    std::array<std::unique_ptr<juce::Slider>, kVoiceCount> voiceDensitySliders;
    std::array<std::unique_ptr<juce::Label>, kVoiceCount> voiceDensityLabels;

    cvseq::GridModel gridModel;
    cvseq::GridComponent gridComponent;
    std::atomic<float> outputValue { 0.0f };
    std::atomic<float> sequencerOutputValue { 0.0f };
    std::atomic<bool> useSequencerOutput { false };
    int currentStepIndex = 0;
    std::array<VoiceState, kVoiceCount> voices;
    std::array<std::unique_ptr<juce::Slider>, kVoiceCount> voiceOffsetSliders;
    std::array<std::unique_ptr<juce::Label>, kVoiceCount> voiceOffsetLabels;
    std::array<std::atomic<float>, kVoiceCount> voiceCalibrationDigital {};
    std::array<std::atomic<float>, kVoiceCount> voicePitchDigital {};
    std::array<std::atomic<float>, kVoiceCount> voiceGateDigital {};
    std::array<std::atomic<int>, kVoiceCount> voiceGateSamplesRemaining {};
    std::array<std::atomic<bool>, kVoiceCount> voiceNoteOnPending {};
    std::array<std::atomic<bool>, kVoiceCount> voiceNoteOffPending {};

    static constexpr int kChannelSelectorCount = 8;
    std::array<std::unique_ptr<juce::Label>, kChannelSelectorCount> channelSelectorLabels;
    std::array<std::unique_ptr<juce::ComboBox>, kChannelSelectorCount> channelSelectors;
    std::array<ChannelSource, kChannelSelectorCount> channelAssignments {};

    std::atomic<int> clockSamplesRemaining { 0 };
    std::atomic<float> clockDigital { 0.0f };
    double currentSampleRate = 48000.0;
    int gateHoldSamples = 480;
    int clockHoldSamples = 240;
    std::atomic<int> pitchReferenceSemitones { 48 }; // default C4 reference
    std::atomic<float> previewPhase { 0.0f };
    std::atomic<float> previewFrequency { 0.0f };
    std::atomic<int> previewSamplesRemaining { 0 };
    std::atomic<bool> previewCvActive { false };
    std::mt19937 rng;

    std::atomic<bool> sineWaveOutputEnabled { false };
    std::array<double, kVoiceCount> sinePhases { 0.0, 0.0, 0.0 };

    cvseq::AdsrParameters globalAdsrParams;
    std::array<cvseq::AdsrEnvelope, kVoiceCount> voiceEnvelopes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
