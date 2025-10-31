#include "MainComponent.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <random>

namespace
{
constexpr float kHighVoltageValue = 1.0f;   // Represents +1.0 (depends on interface scaling)
constexpr float kGateHighVoltage = 0.8f;    // Gate/clock high level (digital)
constexpr int kStepsPerBeat = 4;            // 16th-note grid

struct ScaleDescriptor
{
    int id;
    const char* label;
    const char* key;
};

constexpr std::array<ScaleDescriptor, 8> kScaleOptions = {{
    { 1, "Major Pentatonic", "majorPentatonic" },
    { 2, "Minor Pentatonic", "minorPentatonic" },
    { 3, "Blues Pentatonic", "bluesPentatonic" },
    { 4, "Major Scale", "majorScale" },
    { 5, "Natural Minor", "minorScale" },
    { 6, "Dorian", "dorian" },
    { 7, "Mixolydian", "mixolydian" },
    { 8, "Phrygian", "phrygian" },
}};
} // namespace

MainComponent::MainComponent()
    : deviceSelector(deviceManager,
                     0, 0,   // no inputs
                     1, 8,   // allow 1-8 outputs for ES-8
                     false, false, true, false),
      gridComponent(gridModel),
      rng(std::random_device{}())
{
    addAndMakeVisible(sidebarViewport);
    sidebarViewport.setViewedComponent(&sidebarContent, false);
    sidebarViewport.setScrollBarsShown(true, false);

    sidebarContent.addAndMakeVisible(deviceSelector);

    testAudioButton.onClick = [this]()
    {
        // Play C4 (MIDI note 60, 261.626 Hz) for 500ms
        const double c4Frequency = 261.626;
        previewFrequency.store(static_cast<float>(c4Frequency));
        previewSamplesRemaining.store(static_cast<int>(currentSampleRate * 0.5)); // 500ms
    };
    sidebarContent.addAndMakeVisible(testAudioButton);

    sineWaveOutputButton.setToggleState(false, juce::dontSendNotification);
    sineWaveOutputButton.onClick = [this]()
    {
        sineWaveOutputEnabled.store(sineWaveOutputButton.getToggleState());
        // Reset phases when toggling
        for (auto& phase : sinePhases)
            phase = 0.0;
    };
    sidebarContent.addAndMakeVisible(sineWaveOutputButton);

    sendCvButton.setClickingTogglesState(true);
    sendCvButton.onClick = [this]()
    {
        const bool active = sendCvButton.getToggleState();
        outputValue.store(active ? kHighVoltageValue : 0.0f);
        updateButtonState();
    };
    sidebarContent.addAndMakeVisible(sendCvButton);

    startSequencerButton.setClickingTogglesState(true);
    startSequencerButton.onClick = [this]()
    {
        const bool shouldRun = startSequencerButton.getToggleState();
        if (shouldRun)
        {
            gridModel.start();
            startSequencerPlayback();
        }
        else
        {
            gridModel.stop();
            stopSequencerPlayback();
        }

        updateSequencerState(shouldRun);
    };
    sidebarContent.addAndMakeVisible(startSequencerButton);

    randomizeButton.onClick = [this]()
    {
        const int patternId = patternSelector.getSelectedId();
        const int depth = static_cast<int>(patternDepthSlider.getValue());

        cvseq::RandomizationPattern pattern = cvseq::RandomizationPattern::Random;
        switch (patternId)
        {
            case 1: pattern = cvseq::RandomizationPattern::Random; break;
            case 2: pattern = cvseq::RandomizationPattern::CantorDust; break;
            case 3: pattern = cvseq::RandomizationPattern::LSystemRows; break;
            case 4: pattern = cvseq::RandomizationPattern::LSystemColumns; break;
            case 5: pattern = cvseq::RandomizationPattern::LSystemCrosshatch; break;
            case 6: pattern = cvseq::RandomizationPattern::LogisticRows; break;
            case 7: pattern = cvseq::RandomizationPattern::HenonMap; break;
        }

        gridModel.randomizeWithPattern(rng, pattern, depth);
        gridComponent.refresh();
        currentStepIndex = 0;
        gridComponent.setPlayheadCell({ -1, -1 });
        updateSelectedCellInfo(gridComponent.getSelectedCell());
    };
    sidebarContent.addAndMakeVisible(randomizeButton);

    bpmLabel.setText("BPM", juce::dontSendNotification);
    bpmLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(bpmLabel);

    bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    bpmSlider.setRange(20.0, 300.0, 1.0);
    bpmSlider.setValue(gridModel.getCurrentBpm());
    bpmSlider.onValueChange = [this]()
    {
        gridModel.setBaseBpm(bpmSlider.getValue());
        gridModel.setCurrentBpm(bpmSlider.getValue());
    };
    sidebarContent.addAndMakeVisible(bpmSlider);

    patternLabel.setText("Pattern Type", juce::dontSendNotification);
    patternLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(patternLabel);

    patternSelector.addItem("Random", 1);
    patternSelector.addItem("Cantor Dust", 2);
    patternSelector.addItem("L-System (Rows)", 3);
    patternSelector.addItem("L-System (Columns)", 4);
    patternSelector.addItem("L-System (Crosshatch)", 5);
    patternSelector.addItem("Logistic Map", 6);
    patternSelector.addItem("Hénon Map", 7);
    patternSelector.setSelectedId(1);
    sidebarContent.addAndMakeVisible(patternSelector);

    patternDepthLabel.setText("Depth/Iterations", juce::dontSendNotification);
    patternDepthLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(patternDepthLabel);

    patternDepthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    patternDepthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 50, 20);
    patternDepthSlider.setRange(1, 8, 1);
    patternDepthSlider.setValue(3);
    sidebarContent.addAndMakeVisible(patternDepthSlider);

    scaleLabel.setText("Scale", juce::dontSendNotification);
    scaleLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(scaleLabel);

    initialiseScaleSelector();
    sidebarContent.addAndMakeVisible(scaleSelector);

    octaveLabel.setText("Base Octave", juce::dontSendNotification);
    octaveLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(octaveLabel);

    initialiseOctaveSelector();
    sidebarContent.addAndMakeVisible(octaveSelector);

    gridWidthLabel.setText("Grid Width", juce::dontSendNotification);
    gridWidthLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(gridWidthLabel);

    gridWidthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    gridWidthSlider.setRange(2, 64, 1);
    gridWidthSlider.setValue(gridModel.getWidth());
    gridWidthSlider.onValueChange = [this]()
    {
        gridModel.resize(static_cast<int>(gridWidthSlider.getValue()), gridModel.getHeight());
        gridComponent.refresh();
    };
    sidebarContent.addAndMakeVisible(gridWidthSlider);

    gridHeightLabel.setText("Grid Height", juce::dontSendNotification);
    gridHeightLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(gridHeightLabel);

    gridHeightSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    gridHeightSlider.setRange(2, 64, 1);
    gridHeightSlider.setValue(gridModel.getHeight());
    gridHeightSlider.onValueChange = [this]()
    {
        gridModel.resize(gridModel.getWidth(), static_cast<int>(gridHeightSlider.getValue()));
        gridComponent.refresh();
    };
    sidebarContent.addAndMakeVisible(gridHeightSlider);

    statusLabel.setJustificationType(juce::Justification::centredLeft);
    statusLabel.setText("Audio device idle", juce::dontSendNotification);
    sidebarContent.addAndMakeVisible(statusLabel);

    selectedCellLabel.setJustificationType(juce::Justification::centredLeft);
    selectedCellLabel.setText("Selected cell: none", juce::dontSendNotification);
    sidebarContent.addAndMakeVisible(selectedCellLabel);

    initialiseCellInspector();
    initialiseAdsrControls();
    initialiseVoiceControls();

    // Initialize voice states with presets
    voices[0].enabled = true;
    voices[0].noteOffset = 0;      // Lead voice
    voices[1].enabled = false;
    voices[1].noteOffset = 7;      // Harmony (fifth)
    voices[2].enabled = false;
    voices[2].noteOffset = -12;    // Bass (octave down)

    for (int i = 0; i < kVoiceCount; ++i)
    {
        voiceCalibrationDigital[i].store(0.0f);
        voicePitchDigital[i].store(0.0f);
        voiceGateDigital[i].store(0.0f);
        voiceGateSamplesRemaining[i].store(0);
        voiceNoteOnPending[i].store(false);
        voiceNoteOffPending[i].store(false);

        auto label = std::make_unique<juce::Label>();
        label->setJustificationType(juce::Justification::centredLeft);
        label->setText("Voice " + juce::String(i + 1) + " Offset", juce::dontSendNotification);
        voiceOffsetLabels[i] = std::move(label);
        sidebarContent.addAndMakeVisible(*voiceOffsetLabels[i]);

        auto slider = std::make_unique<juce::Slider>();
        slider->setSliderStyle(juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);
        slider->setRange(-1.0, 1.0, 0.0001);
        slider->setNumDecimalPlacesToDisplay(3);
        slider->setTextValueSuffix(" st");
        slider->setValue(0.0);
        slider->setTooltip("Fine-tune calibration in semitones for output " + juce::String(i + 1));
        slider->onValueChange = [this, i]()
        {
            if (voiceOffsetSliders[i])
                updateVoiceCalibration(i, voiceOffsetSliders[i]->getValue());
        };
        voiceOffsetSliders[i] = std::move(slider);
        sidebarContent.addAndMakeVisible(*voiceOffsetSliders[i]);

        updateVoiceCalibration(i, 0.0);
    }

    initialiseChannelSelectors();

    addAndMakeVisible(gridComponent);
    gridComponent.onCellSelected = [this](int x, int y)
    {
        updateSelectedCellInfo({ x, y });
        updateCellInspectorValues();
        previewCell({ x, y });
    };

    updateSequencerState(false);

    // Initialize with max channels first
    auto initialiseError = deviceManager.initialise(0, 8, nullptr, true);
    if (initialiseError.isNotEmpty())
        statusLabel.setText("Audio init error: " + initialiseError, juce::dontSendNotification);

    // Try to find and set ES-8 as the output device
    bool foundES8 = false;
    if (auto* currentType = deviceManager.getCurrentDeviceTypeObject())
    {
        auto outputDevices = currentType->getDeviceNames(false); // false = output devices
        for (const auto& deviceName : outputDevices)
        {
            if (deviceName.containsIgnoreCase("ES-8") ||
                deviceName.containsIgnoreCase("ES8") ||
                deviceName.containsIgnoreCase("ESX"))
            {
                juce::AudioDeviceManager::AudioDeviceSetup setup;
                deviceManager.getAudioDeviceSetup(setup);
                setup.outputDeviceName = deviceName;
                deviceManager.setAudioDeviceSetup(setup, true);
                foundES8 = true;
                break;
            }
        }
    }

    // Reinitialize with correct channel count for the device
    if (!foundES8)
    {
        // If not ES-8, reinitialize with 2 channels for regular audio devices
        deviceManager.closeAudioDevice();
        initialiseError = deviceManager.initialise(0, 2, nullptr, true);
        if (initialiseError.isNotEmpty())
            statusLabel.setText("Audio init error: " + initialiseError, juce::dontSendNotification);
    }

    deviceManager.addAudioCallback(this);

    setSize(1600, 900);
}

MainComponent::~MainComponent()
{
    stopTimer();
    deviceManager.removeAudioCallback(this);
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds().reduced(12);
    const int sidebarWidth = juce::jlimit(400, 500, bounds.getWidth() / 3);  // Wider sidebar
    auto sidebarBounds = bounds.removeFromLeft(sidebarWidth);
    sidebarViewport.setBounds(sidebarBounds);

    const int scrollbarAllowance = sidebarViewport.getScrollBarThickness();
    const int contentWidth = juce::jmax(200, sidebarBounds.getWidth() - scrollbarAllowance);
    const int controlHeight = 36;
    const int gapSmall = 6;
    const int gapMedium = 8;
    const int gapLarge = 10;

    int y = 0;

    // Audio Device Selector at top (like grid_ui)
    const int deviceSelectorHeight = 220;
    deviceSelector.setBounds(0, y, contentWidth, deviceSelectorHeight);
    y += deviceSelectorHeight + gapMedium;

    testAudioButton.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapMedium;

    sineWaveOutputButton.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapMedium;

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        sendCvButton.setBounds(row.removeFromLeft(120));
        row.removeFromLeft(gapSmall);
        statusLabel.setBounds(row);
        y += controlHeight + gapLarge;
    }

    // Transport Controls
    startSequencerButton.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapMedium;

    randomizeButton.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapMedium;

    // BPM Control
    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        bpmLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        bpmSlider.setBounds(row);
        y += controlHeight + gapMedium;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        patternLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        patternSelector.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        patternDepthLabel.setBounds(row.removeFromLeft(120));
        row.removeFromLeft(gapSmall);
        patternDepthSlider.setBounds(row);
        y += controlHeight + gapMedium;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        scaleLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        scaleSelector.setBounds(row);
        y += controlHeight + gapMedium;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        octaveLabel.setBounds(row.removeFromLeft(120));
        row.removeFromLeft(gapSmall);
        octaveSelector.setBounds(row);
        y += controlHeight + gapMedium;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        gridWidthLabel.setBounds(row.removeFromLeft(120));
        row.removeFromLeft(gapSmall);
        gridWidthSlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        gridHeightLabel.setBounds(row.removeFromLeft(120));
        row.removeFromLeft(gapSmall);
        gridHeightSlider.setBounds(row);
        y += controlHeight + gapMedium;
    }

    selectedCellLabel.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapMedium;

    // Cell Inspector Section
    cellInspectorTitle.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapSmall;

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        cellProbabilityLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        cellProbabilitySlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        cellVelocityLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        cellVelocitySlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        cellRatchetLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        cellRatchetSlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        cellJumpLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        cellJumpSelector.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        cellCv1Label.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        cellCv1Slider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        cellCv2Label.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        cellCv2Slider.setBounds(row);
        y += controlHeight + gapMedium;
    }

    // ADSR Section
    adsrTitle.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapSmall;

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        adsrPresetLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        adsrPresetSelector.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        adsrAttackLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        adsrAttackSlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        adsrDecayLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        adsrDecaySlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        adsrSustainLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        adsrSustainSlider.setBounds(row);
        y += controlHeight + gapSmall;
    }

    {
        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        adsrReleaseLabel.setBounds(row.removeFromLeft(90));
        row.removeFromLeft(gapSmall);
        adsrReleaseSlider.setBounds(row);
        y += controlHeight + gapMedium;
    }

    // Voice Controls Section
    voiceTitle.setBounds(0, y, contentWidth, controlHeight);
    y += controlHeight + gapSmall;

    for (int i = 0; i < kVoiceCount; ++i)
    {
        if (!voiceLabels[i])
            continue;

        voiceLabels[i]->setBounds(0, y, contentWidth, controlHeight);
        y += controlHeight + gapSmall;

        if (voiceEnableButtons[i])
        {
            voiceEnableButtons[i]->setBounds(0, y, contentWidth, controlHeight);
            y += controlHeight + gapSmall;
        }

        if (voiceTempoLabels[i] && voiceTempoSelectors[i])
        {
            juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
            voiceTempoLabels[i]->setBounds(row.removeFromLeft(90));
            row.removeFromLeft(gapSmall);
            voiceTempoSelectors[i]->setBounds(row);
            y += controlHeight + gapSmall;
        }

        if (voiceNoteOffsetLabels[i] && voiceNoteOffsetSliders[i])
        {
            juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
            voiceNoteOffsetLabels[i]->setBounds(row.removeFromLeft(90));
            row.removeFromLeft(gapSmall);
            voiceNoteOffsetSliders[i]->setBounds(row);
            y += controlHeight + gapSmall;
        }

        if (voiceDensityLabels[i] && voiceDensitySliders[i])
        {
            juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
            voiceDensityLabels[i]->setBounds(row.removeFromLeft(90));
            row.removeFromLeft(gapSmall);
            voiceDensitySliders[i]->setBounds(row);
            y += controlHeight + gapMedium;
        }
    }

    // Calibration sliders
    for (int i = 0; i < kVoiceCount; ++i)
    {
        if (!voiceOffsetLabels[i] || !this->voiceOffsetSliders[i])
            continue;

        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        voiceOffsetLabels[i]->setBounds(row.removeFromLeft(140));
        row.removeFromLeft(gapSmall);
        voiceOffsetSliders[i]->setBounds(row);
        y += controlHeight + gapSmall;
    }

    y += gapMedium;

    for (int i = 0; i < kChannelSelectorCount; ++i)
    {
        if (!channelSelectorLabels[i] || !channelSelectors[i])
            continue;

        juce::Rectangle<int> row(0, y, contentWidth, controlHeight);
        channelSelectorLabels[i]->setBounds(row.removeFromLeft(140));
        row.removeFromLeft(gapSmall);
        channelSelectors[i]->setBounds(row);
        y += controlHeight + gapSmall;
    }

    y += gapMedium;

    sidebarContent.setSize(contentWidth, y);

    bounds.removeFromLeft(12);
    gridComponent.setBounds(bounds);
}

void MainComponent::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                     int numInputChannels,
                                                     float* const* outputChannelData,
                                                     int numOutputChannels,
                                                     int numSamples,
                                                     const juce::AudioIODeviceCallbackContext& context)
{
    juce::ignoreUnused(inputChannelData, numInputChannels, context);

    updateGateAndClockTimers(numSamples);

    const float manualValue = outputValue.load();
    const bool sequencerActive = useSequencerOutput.load();
    const bool previewActiveCv = previewCvActive.load();
    const bool cvActive = sequencerActive || previewActiveCv;
    const float clockValue = clockDigital.load();

    // Load all voice pitch and gate values with calibration
    std::array<float, kVoiceCount> voicePitches;
    std::array<float, kVoiceCount> voiceGates;
    for (int i = 0; i < kVoiceCount; ++i)
    {
        voicePitches[i] = voicePitchDigital[i].load() + voiceCalibrationDigital[i].load();
        voiceGates[i] = voiceGateDigital[i].load();
    }

    for (int channel = 0; channel < numOutputChannels; ++channel)
    {
        float sampleValue = 0.0f;
        const ChannelSource source = channel < kChannelSelectorCount ? channelAssignments[channel]
                                                                    : ChannelSource::none;

        switch (source)
        {
            case ChannelSource::manualCv:
                sampleValue = manualValue;
                break;
            case ChannelSource::sequencerPitch1:
                sampleValue = cvActive ? voicePitches[0] : 0.0f;
                break;
            case ChannelSource::sequencerGate1:
                sampleValue = cvActive ? voiceGates[0] : 0.0f;
                break;
            case ChannelSource::sequencerPitch2:
                sampleValue = (cvActive && voices[1].enabled) ? voicePitches[1] : 0.0f;
                break;
            case ChannelSource::sequencerGate2:
                sampleValue = (cvActive && voices[1].enabled) ? voiceGates[1] : 0.0f;
                break;
            case ChannelSource::sequencerPitch3:
                sampleValue = (cvActive && voices[2].enabled) ? voicePitches[2] : 0.0f;
                break;
            case ChannelSource::sequencerGate3:
                sampleValue = (cvActive && voices[2].enabled) ? voiceGates[2] : 0.0f;
                break;
            case ChannelSource::clockOut:
                sampleValue = (cvActive && sequencerActive) ? clockValue : 0.0f;
                break;
            case ChannelSource::none:
            default:
                sampleValue = 0.0f;
                break;
        }

        if (auto* channelData = outputChannelData[channel])
            juce::FloatVectorOperations::fill(channelData, juce::jlimit(-1.0f, 1.0f, sampleValue), numSamples);
    }

    // Generate sine wave audio output if enabled
    if (sineWaveOutputEnabled.load() && numOutputChannels > 0 && cvActive)
    {
        const double sampleRate = currentSampleRate;
        constexpr double twoPi = 2.0 * 3.14159265358979323846;
        constexpr double c4Frequency = 261.626; // C4 reference frequency

        // Mix all active voices into the first output channel
        if (auto* channelData = outputChannelData[0])
        {
            for (int sample = 0; sample < numSamples; ++sample)
            {
                float mixedSample = 0.0f;
                int activeVoiceCount = 0;

                for (int voice = 0; voice < kVoiceCount; ++voice)
                {
                    if (voices[voice].enabled && voiceGates[voice] > 0.01f)
                    {
                        // Convert CV voltage to frequency (1V/oct standard)
                        // voicePitches is in digital units where 0.1 = 1V
                        const float volts = voicePitches[voice] * 10.0f; // Convert to volts
                        const double frequency = c4Frequency * std::pow(2.0, volts);

                        // Generate sine wave sample
                        const float sineSample = static_cast<float>(std::sin(sinePhases[voice]));

                        // Apply gate envelope
                        mixedSample += sineSample * voiceGates[voice] * 0.3f; // Scale down to avoid clipping

                        // Advance phase
                        sinePhases[voice] += twoPi * frequency / sampleRate;
                        if (sinePhases[voice] >= twoPi)
                            sinePhases[voice] -= twoPi;

                        activeVoiceCount++;
                    }
                }

                // Normalize by number of active voices
                if (activeVoiceCount > 0)
                    mixedSample /= std::sqrt(static_cast<float>(activeVoiceCount));

                // Mix with existing channel data (don't replace CV output)
                channelData[sample] = juce::jlimit(-1.0f, 1.0f, channelData[sample] + mixedSample);
            }
        }
    }

    if (!isCvModeActive())
        renderPreviewAudio(outputChannelData, numOutputChannels, numSamples);
}

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    if (device != nullptr)
    {
        const double sampleRate = device->getCurrentSampleRate();
        if (sampleRate > 0.0)
            currentSampleRate = sampleRate;
    }

    gateHoldSamples = std::max(1, static_cast<int>(currentSampleRate * 0.01));
    clockHoldSamples = std::max(1, static_cast<int>(currentSampleRate * 0.005));

    for (int i = 0; i < kVoiceCount; ++i)
    {
        voiceGateSamplesRemaining[i].store(0);
        voiceGateDigital[i].store(0.0f);
    }
    clockSamplesRemaining.store(0);
    clockDigital.store(0.0f);

    juce::MessageManager::callAsync([this]()
    {
        statusLabel.setText("Streaming CV. Toggle the button to start/stop.", juce::dontSendNotification);
    });
}

void MainComponent::audioDeviceStopped()
{
    for (int i = 0; i < kVoiceCount; ++i)
    {
        voiceGateSamplesRemaining[i].store(0);
        voiceGateDigital[i].store(0.0f);
    }
    clockSamplesRemaining.store(0);
    clockDigital.store(0.0f);

    juce::MessageManager::callAsync([this]()
    {
        statusLabel.setText("Audio device idle", juce::dontSendNotification);
    });
}

void MainComponent::updateButtonState()
{
    const bool active = sendCvButton.getToggleState();
    sendCvButton.setButtonText(active ? "Stop CV" : "Send CV");

    const juce::String message = active ? "CV active (+1.0f DC)" : "CV idle";
    statusLabel.setText(message, juce::dontSendNotification);
}

void MainComponent::updateSequencerState(bool isRunning)
{
    startSequencerButton.setButtonText(isRunning ? "Stop Sequencer" : "Start Sequencer");
    selectedCellLabel.setColour(juce::Label::textColourId,
                                isRunning ? juce::Colours::yellow : juce::Colours::lightgrey);
}

void MainComponent::updateSelectedCellInfo(juce::Point<int> cell)
{
    if (cell.x < 0 || cell.y < 0)
    {
        selectedCellLabel.setText("Selected cell: none", juce::dontSendNotification);
        return;
    }

    try
    {
        const auto& data = gridModel.cellAt(cell.x, cell.y);
        juce::String text;
        text << "Cell (" << cell.x << ", " << cell.y << ") "
             << "Prob " << juce::String(data.probability, 2)
             << " Vel " << juce::String(data.velocity, 2)
             << " Semitones " << data.semitones;
        selectedCellLabel.setText(text, juce::dontSendNotification);
    }
    catch (const std::exception&)
    {
        selectedCellLabel.setText("Selected cell: none", juce::dontSendNotification);
    }
}

void MainComponent::initialiseScaleSelector()
{
    scaleSelector.clear(juce::dontSendNotification);
    for (const auto& option : kScaleOptions)
        scaleSelector.addItem(option.label, option.id);

    auto applyScale = [this](int id)
    {
        const auto it = std::find_if(kScaleOptions.begin(), kScaleOptions.end(),
                                     [id](const ScaleDescriptor& descriptor)
                                     {
                                         return descriptor.id == id;
                                     });

        if (it != kScaleOptions.end())
            gridModel.setScale(it->key);
        else
            gridModel.setScale("majorPentatonic");

        gridComponent.refresh();
        updateSelectedCellInfo(gridComponent.getSelectedCell());
    };

    scaleSelector.onChange = [this, applyScale]()
    {
        applyScale(scaleSelector.getSelectedId());
    };

    if (!kScaleOptions.empty())
    {
        scaleSelector.setSelectedId(kScaleOptions.front().id, juce::dontSendNotification);
        applyScale(kScaleOptions.front().id);
    }
}

void MainComponent::initialiseChannelSelectors()
{
    static const char* labels[kChannelSelectorCount] = {
        "Channel 1",
        "Channel 2",
        "Channel 3",
        "Channel 4",
        "Channel 5",
        "Channel 6",
        "Channel 7",
        "Channel 8",
    };

    for (int i = 0; i < kChannelSelectorCount; ++i)
    {
        auto label = std::make_unique<juce::Label>();
        label->setJustificationType(juce::Justification::centredLeft);
        label->setText(labels[i], juce::dontSendNotification);
        channelSelectorLabels[i] = std::move(label);
        sidebarContent.addAndMakeVisible(*channelSelectorLabels[i]);

        auto combo = std::make_unique<juce::ComboBox>();
        combo->addItem("None", channelSourceToMenuId(ChannelSource::none));
        combo->addItem("Manual CV", channelSourceToMenuId(ChannelSource::manualCv));
        combo->addItem("Voice 1 Pitch", channelSourceToMenuId(ChannelSource::sequencerPitch1));
        combo->addItem("Voice 1 Gate", channelSourceToMenuId(ChannelSource::sequencerGate1));
        combo->addItem("Voice 2 Pitch", channelSourceToMenuId(ChannelSource::sequencerPitch2));
        combo->addItem("Voice 2 Gate", channelSourceToMenuId(ChannelSource::sequencerGate2));
        combo->addItem("Voice 3 Pitch", channelSourceToMenuId(ChannelSource::sequencerPitch3));
        combo->addItem("Voice 3 Gate", channelSourceToMenuId(ChannelSource::sequencerGate3));
        combo->addItem("Clock", channelSourceToMenuId(ChannelSource::clockOut));
        combo->onChange = [this, i]()
        {
            if (channelSelectors[i])
                updateChannelAssignment(i, channelSelectors[i]->getSelectedId());
        };
        channelSelectors[i] = std::move(combo);
        sidebarContent.addAndMakeVisible(*channelSelectors[i]);
    }

    channelAssignments = {
        ChannelSource::sequencerPitch1,
        ChannelSource::sequencerGate1,
        ChannelSource::manualCv,
        ChannelSource::manualCv,
        ChannelSource::manualCv,
        ChannelSource::manualCv,
        ChannelSource::manualCv,
        ChannelSource::clockOut,
    };

    for (int i = 0; i < kChannelSelectorCount; ++i)
        if (channelSelectors[i])
            channelSelectors[i]->setSelectedId(channelSourceToMenuId(channelAssignments[i]), juce::dontSendNotification);
}

int MainComponent::channelSourceToMenuId(ChannelSource source)
{
    switch (source)
    {
        case ChannelSource::none: return 1;
        case ChannelSource::manualCv: return 2;
        case ChannelSource::sequencerPitch1: return 3;
        case ChannelSource::sequencerGate1: return 4;
        case ChannelSource::sequencerPitch2: return 5;
        case ChannelSource::sequencerGate2: return 6;
        case ChannelSource::sequencerPitch3: return 7;
        case ChannelSource::sequencerGate3: return 8;
        case ChannelSource::clockOut: return 9;
    }
    return 1;
}

ChannelSource MainComponent::menuIdToChannelSource(int id)
{
    switch (id)
    {
        case 2: return ChannelSource::manualCv;
        case 3: return ChannelSource::sequencerPitch1;
        case 4: return ChannelSource::sequencerGate1;
        case 5: return ChannelSource::sequencerPitch2;
        case 6: return ChannelSource::sequencerGate2;
        case 7: return ChannelSource::sequencerPitch3;
        case 8: return ChannelSource::sequencerGate3;
        case 9: return ChannelSource::clockOut;
        case 1:
        default:
            return ChannelSource::none;
    }
}

void MainComponent::updateChannelAssignment(int channelIndex, int selectionId)
{
    if (channelIndex < 0 || channelIndex >= kChannelSelectorCount)
        return;

    channelAssignments[channelIndex] = menuIdToChannelSource(selectionId);
}

void MainComponent::updateGateAndClockTimers(int samplesPerBlock)
{
    samplesPerBlock = std::max(1, samplesPerBlock);

    for (int i = 0; i < kVoiceCount; ++i)
    {
        // Handle note on/off signals from timer thread (thread-safe)
        if (voiceNoteOnPending[i].load())
        {
            voiceEnvelopes[i].noteOn();
            voiceNoteOnPending[i].store(false);
        }
        if (voiceNoteOffPending[i].load())
        {
            voiceEnvelopes[i].noteOff();
            voiceNoteOffPending[i].store(false);
        }

        const int remaining = voiceGateSamplesRemaining[i].load();

        // Process ADSR envelope for each sample
        float envelopeLevel = 0.0f;
        if (voiceEnvelopes[i].isActive())
        {
            // Get average envelope level for this block
            float sum = 0.0f;
            for (int s = 0; s < samplesPerBlock; ++s)
            {
                sum += voiceEnvelopes[i].getNextSample();
            }
            envelopeLevel = sum / static_cast<float>(samplesPerBlock);
        }

        if (remaining > 0)
        {
            // Use ADSR envelope to modulate gate
            voiceGateDigital[i].store(kGateHighVoltage * envelopeLevel);
            const int newRemaining = std::max(0, remaining - samplesPerBlock);
            voiceGateSamplesRemaining[i].store(newRemaining);

            // Signal note off when gate time expires
            if (newRemaining == 0)
            {
                voiceNoteOffPending[i].store(true);
                if (i == 0)
                    previewCvActive.store(false);
            }
        }
        else
        {
            // Continue processing envelope in release phase
            if (voiceEnvelopes[i].isActive())
            {
                voiceGateDigital[i].store(kGateHighVoltage * envelopeLevel);
            }
            else
            {
                voiceGateDigital[i].store(0.0f);
                if (i == 0)
                    previewCvActive.store(false);
            }
        }
    }

    const int clockRemaining = clockSamplesRemaining.load();
    if (clockRemaining > 0)
    {
        clockDigital.store(kGateHighVoltage);
        const int newRemaining = std::max(0, clockRemaining - samplesPerBlock);
        clockSamplesRemaining.store(newRemaining);
    }
    else
    {
        clockDigital.store(0.0f);
    }
}

bool MainComponent::isCvModeActive() const noexcept
{
    const auto type = deviceManager.getCurrentDeviceTypeObject();
    if (type == nullptr)
        return false;

    const juce::String name = type->getTypeName();
    return name.containsIgnoreCase("ES-8") || name.containsIgnoreCase("ES8") || name.containsIgnoreCase("ESX");
}

void MainComponent::renderPreviewAudio(float* const* outputChannelData, int numOutputChannels, int numSamples)
{
    int samplesLeft = previewSamplesRemaining.load();
    if (samplesLeft <= 0)
        return;

    const float frequency = previewFrequency.load();
    if (frequency <= 0.0f)
    {
        previewSamplesRemaining.store(0);
        return;
    }

    const double sampleRate = currentSampleRate > 0.0 ? currentSampleRate : 48000.0;
    const float phaseIncrement = static_cast<float>((frequency / sampleRate) * juce::MathConstants<double>::twoPi);
    float phase = previewPhase.load();

    const int channelsToFill = std::min(numOutputChannels, 2);
    float localAmplitude = 0.25f;
    int processed = 0;

    for (int i = 0; i < numSamples && samplesLeft > 0; ++i, --samplesLeft, ++processed)
    {
        const float envelope = samplesLeft < static_cast<int>(sampleRate * 0.02) ? static_cast<float>(samplesLeft) / static_cast<float>(sampleRate * 0.02f) : 1.0f;
        const float sample = std::sin(phase) * (localAmplitude * envelope);
        phase += phaseIncrement;
        if (phase > juce::MathConstants<float>::twoPi)
            phase -= juce::MathConstants<float>::twoPi;

        for (int ch = 0; ch < channelsToFill; ++ch)
        {
            if (auto* buffer = outputChannelData[ch])
                buffer[i] += sample;
        }
    }

    previewPhase.store(phase);
    previewSamplesRemaining.store(samplesLeft);
}

void MainComponent::initialiseOctaveSelector()
{
    struct OctaveOption { int id; const char* label; int startOctave; int referenceSemitones; };
    static constexpr std::array<OctaveOption, 7> options = {{
        { 1, "C0", -2, 0 },
        { 2, "C1", -1, 12 },
        { 3, "C2", 0, 24 },
        { 4, "C3", 1, 36 },
        { 5, "C4", 2, 48 },
        { 6, "C5", 3, 60 },
        { 7, "C6", 4, 72 },
    }};

    octaveSelector.clear(juce::dontSendNotification);
    for (const auto& option : options)
        octaveSelector.addItem(option.label, option.id);

    auto applyOctave = [this](int id)
    {
        const auto* found = std::find_if(options.begin(), options.end(),
                                         [id](const OctaveOption& opt) { return opt.id == id; });
        const int startOct = found != options.end() ? found->startOctave : 0;
        const int reference = found != options.end() ? found->referenceSemitones : 24;
        gridModel.setStartOctave(startOct);
        pitchReferenceSemitones.store(reference);
        gridComponent.refresh();
        updateSelectedCellInfo(gridComponent.getSelectedCell());
    };

    octaveSelector.onChange = [this, applyOctave]()
    {
        applyOctave(octaveSelector.getSelectedId());
    };

    const int defaultId = 5; // C4
    octaveSelector.setSelectedId(defaultId, juce::dontSendNotification);
    applyOctave(defaultId);
}

void MainComponent::initialiseCellInspector()
{
    cellInspectorTitle.setText("Cell Inspector", juce::dontSendNotification);
    cellInspectorTitle.setJustificationType(juce::Justification::centredLeft);
    cellInspectorTitle.setFont(juce::FontOptions(14.0f).withStyle("Bold"));
    sidebarContent.addAndMakeVisible(cellInspectorTitle);

    cellProbabilityLabel.setText("Probability", juce::dontSendNotification);
    cellProbabilityLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(cellProbabilityLabel);

    cellProbabilitySlider.setSliderStyle(juce::Slider::LinearHorizontal);
    cellProbabilitySlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    cellProbabilitySlider.setRange(0.0, 1.0, 0.01);
    cellProbabilitySlider.setValue(1.0);
    cellProbabilitySlider.onValueChange = [this]()
    {
        auto cell = gridComponent.getSelectedCell();
        if (cell.x >= 0 && cell.y >= 0)
        {
            gridModel.cellAt(cell.x, cell.y).probability = static_cast<float>(cellProbabilitySlider.getValue());
            gridComponent.refresh();
        }
    };
    sidebarContent.addAndMakeVisible(cellProbabilitySlider);

    cellVelocityLabel.setText("Velocity", juce::dontSendNotification);
    cellVelocityLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(cellVelocityLabel);

    cellVelocitySlider.setSliderStyle(juce::Slider::LinearHorizontal);
    cellVelocitySlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    cellVelocitySlider.setRange(0.0, 1.0, 0.01);
    cellVelocitySlider.setValue(1.0);
    cellVelocitySlider.onValueChange = [this]()
    {
        auto cell = gridComponent.getSelectedCell();
        if (cell.x >= 0 && cell.y >= 0)
        {
            gridModel.cellAt(cell.x, cell.y).velocity = static_cast<float>(cellVelocitySlider.getValue());
            gridComponent.refresh();
        }
    };
    sidebarContent.addAndMakeVisible(cellVelocitySlider);

    cellRatchetLabel.setText("Ratchets", juce::dontSendNotification);
    cellRatchetLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(cellRatchetLabel);

    cellRatchetSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    cellRatchetSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    cellRatchetSlider.setRange(1, 16, 1);
    cellRatchetSlider.setValue(1);
    cellRatchetSlider.onValueChange = [this]()
    {
        auto cell = gridComponent.getSelectedCell();
        if (cell.x >= 0 && cell.y >= 0)
        {
            gridModel.cellAt(cell.x, cell.y).ratchetCount = static_cast<int>(cellRatchetSlider.getValue());
        }
    };
    sidebarContent.addAndMakeVisible(cellRatchetSlider);

    cellJumpLabel.setText("Jump Back", juce::dontSendNotification);
    cellJumpLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(cellJumpLabel);

    cellJumpSelector.addItem("None", 1);
    cellJumpSelector.addItem("Back 1", 2);
    cellJumpSelector.addItem("Back 2", 3);
    cellJumpSelector.addItem("Back 3", 4);
    cellJumpSelector.setSelectedId(1);
    cellJumpSelector.onChange = [this]()
    {
        auto cell = gridComponent.getSelectedCell();
        if (cell.x >= 0 && cell.y >= 0)
        {
            const int jumpSteps = cellJumpSelector.getSelectedId() - 1;
            gridModel.cellAt(cell.x, cell.y).jumpBackSteps = jumpSteps;
        }
    };
    sidebarContent.addAndMakeVisible(cellJumpSelector);

    cellCv1Label.setText("CV 1", juce::dontSendNotification);
    cellCv1Label.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(cellCv1Label);

    cellCv1Slider.setSliderStyle(juce::Slider::LinearHorizontal);
    cellCv1Slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    cellCv1Slider.setRange(0.0, 1.0, 0.01);
    cellCv1Slider.setValue(0.0);
    cellCv1Slider.onValueChange = [this]()
    {
        auto cell = gridComponent.getSelectedCell();
        if (cell.x >= 0 && cell.y >= 0)
        {
            gridModel.cellAt(cell.x, cell.y).cv1 = static_cast<float>(cellCv1Slider.getValue());
        }
    };
    sidebarContent.addAndMakeVisible(cellCv1Slider);

    cellCv2Label.setText("CV 2", juce::dontSendNotification);
    cellCv2Label.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(cellCv2Label);

    cellCv2Slider.setSliderStyle(juce::Slider::LinearHorizontal);
    cellCv2Slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    cellCv2Slider.setRange(0.0, 1.0, 0.01);
    cellCv2Slider.setValue(0.0);
    cellCv2Slider.onValueChange = [this]()
    {
        auto cell = gridComponent.getSelectedCell();
        if (cell.x >= 0 && cell.y >= 0)
        {
            gridModel.cellAt(cell.x, cell.y).cv2 = static_cast<float>(cellCv2Slider.getValue());
        }
    };
    sidebarContent.addAndMakeVisible(cellCv2Slider);
}

void MainComponent::updateCellInspectorValues()
{
    auto cell = gridComponent.getSelectedCell();
    if (cell.x < 0 || cell.y < 0)
    {
        cellProbabilitySlider.setEnabled(false);
        cellVelocitySlider.setEnabled(false);
        cellRatchetSlider.setEnabled(false);
        cellJumpSelector.setEnabled(false);
        cellCv1Slider.setEnabled(false);
        cellCv2Slider.setEnabled(false);
        return;
    }

    cellProbabilitySlider.setEnabled(true);
    cellVelocitySlider.setEnabled(true);
    cellRatchetSlider.setEnabled(true);
    cellJumpSelector.setEnabled(true);
    cellCv1Slider.setEnabled(true);
    cellCv2Slider.setEnabled(true);

    const auto& cellData = gridModel.cellAt(cell.x, cell.y);
    cellProbabilitySlider.setValue(cellData.probability, juce::dontSendNotification);
    cellVelocitySlider.setValue(cellData.velocity, juce::dontSendNotification);
    cellRatchetSlider.setValue(cellData.ratchetCount, juce::dontSendNotification);
    cellJumpSelector.setSelectedId(cellData.jumpBackSteps + 1, juce::dontSendNotification);
    cellCv1Slider.setValue(cellData.cv1, juce::dontSendNotification);
    cellCv2Slider.setValue(cellData.cv2, juce::dontSendNotification);
}

void MainComponent::initialiseAdsrControls()
{
    adsrTitle.setText("ADSR Envelope", juce::dontSendNotification);
    adsrTitle.setJustificationType(juce::Justification::centredLeft);
    adsrTitle.setFont(juce::FontOptions(14.0f).withStyle("Bold"));
    sidebarContent.addAndMakeVisible(adsrTitle);

    adsrPresetLabel.setText("Preset", juce::dontSendNotification);
    adsrPresetLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(adsrPresetLabel);

    adsrPresetSelector.addItem("Custom", 1);
    adsrPresetSelector.addItem("Pluck", 2);
    adsrPresetSelector.addItem("Ping (short)", 3);
    adsrPresetSelector.addItem("Pad (slow)", 4);
    adsrPresetSelector.addItem("Organ (gate)", 5);
    adsrPresetSelector.addItem("Bass", 6);
    adsrPresetSelector.setSelectedId(2); // Default to Pluck
    adsrPresetSelector.onChange = [this]()
    {
        applyAdsrPreset(adsrPresetSelector.getSelectedId());
    };
    sidebarContent.addAndMakeVisible(adsrPresetSelector);

    adsrAttackLabel.setText("Attack", juce::dontSendNotification);
    adsrAttackLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(adsrAttackLabel);

    adsrAttackSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    adsrAttackSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    adsrAttackSlider.setRange(0.0, 2.0, 0.001);
    adsrAttackSlider.setValue(0.0);
    adsrAttackSlider.setTextValueSuffix(" s");
    adsrAttackSlider.onValueChange = [this]()
    {
        globalAdsrParams.attack = static_cast<float>(adsrAttackSlider.getValue());
        adsrPresetSelector.setSelectedId(1, juce::dontSendNotification); // Switch to Custom
    };
    sidebarContent.addAndMakeVisible(adsrAttackSlider);

    adsrDecayLabel.setText("Decay", juce::dontSendNotification);
    adsrDecayLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(adsrDecayLabel);

    adsrDecaySlider.setSliderStyle(juce::Slider::LinearHorizontal);
    adsrDecaySlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    adsrDecaySlider.setRange(0.0, 2.0, 0.001);
    adsrDecaySlider.setValue(0.1);
    adsrDecaySlider.setTextValueSuffix(" s");
    adsrDecaySlider.onValueChange = [this]()
    {
        globalAdsrParams.decay = static_cast<float>(adsrDecaySlider.getValue());
        adsrPresetSelector.setSelectedId(1, juce::dontSendNotification); // Switch to Custom
    };
    sidebarContent.addAndMakeVisible(adsrDecaySlider);

    adsrSustainLabel.setText("Sustain", juce::dontSendNotification);
    adsrSustainLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(adsrSustainLabel);

    adsrSustainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    adsrSustainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    adsrSustainSlider.setRange(0.0, 1.0, 0.01);
    adsrSustainSlider.setValue(0.0);
    adsrSustainSlider.onValueChange = [this]()
    {
        globalAdsrParams.sustain = static_cast<float>(adsrSustainSlider.getValue());
        adsrPresetSelector.setSelectedId(1, juce::dontSendNotification); // Switch to Custom
    };
    sidebarContent.addAndMakeVisible(adsrSustainSlider);

    adsrReleaseLabel.setText("Release", juce::dontSendNotification);
    adsrReleaseLabel.setJustificationType(juce::Justification::centredLeft);
    sidebarContent.addAndMakeVisible(adsrReleaseLabel);

    adsrReleaseSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    adsrReleaseSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    adsrReleaseSlider.setRange(0.001, 5.0, 0.001);
    adsrReleaseSlider.setValue(0.1);
    adsrReleaseSlider.setTextValueSuffix(" s");
    adsrReleaseSlider.onValueChange = [this]()
    {
        globalAdsrParams.release = static_cast<float>(adsrReleaseSlider.getValue());
        adsrPresetSelector.setSelectedId(1, juce::dontSendNotification); // Switch to Custom
    };
    sidebarContent.addAndMakeVisible(adsrReleaseSlider);

    // Apply default preset
    applyAdsrPreset(2); // Pluck
}

void MainComponent::applyAdsrPreset(int presetId)
{
    switch (presetId)
    {
        case 2: // Pluck
            globalAdsrParams.attack = 0.0f;
            globalAdsrParams.decay = 0.1f;
            globalAdsrParams.sustain = 0.0f;
            globalAdsrParams.release = 0.1f;
            break;
        case 3: // Ping (short)
            globalAdsrParams.attack = 0.001f;
            globalAdsrParams.decay = 0.05f;
            globalAdsrParams.sustain = 0.0f;
            globalAdsrParams.release = 0.05f;
            break;
        case 4: // Pad (slow)
            globalAdsrParams.attack = 0.5f;
            globalAdsrParams.decay = 0.3f;
            globalAdsrParams.sustain = 0.7f;
            globalAdsrParams.release = 1.0f;
            break;
        case 5: // Organ (gate)
            globalAdsrParams.attack = 0.01f;
            globalAdsrParams.decay = 0.0f;
            globalAdsrParams.sustain = 1.0f;
            globalAdsrParams.release = 0.01f;
            break;
        case 6: // Bass
            globalAdsrParams.attack = 0.0f;
            globalAdsrParams.decay = 0.15f;
            globalAdsrParams.sustain = 0.3f;
            globalAdsrParams.release = 0.2f;
            break;
        case 1: // Custom
        default:
            return; // Don't update sliders for custom
    }

    // Update UI sliders
    adsrAttackSlider.setValue(globalAdsrParams.attack, juce::dontSendNotification);
    adsrDecaySlider.setValue(globalAdsrParams.decay, juce::dontSendNotification);
    adsrSustainSlider.setValue(globalAdsrParams.sustain, juce::dontSendNotification);
    adsrReleaseSlider.setValue(globalAdsrParams.release, juce::dontSendNotification);
}

void MainComponent::initialiseVoiceControls()
{
    voiceTitle.setText("Voice Controls", juce::dontSendNotification);
    voiceTitle.setJustificationType(juce::Justification::centredLeft);
    voiceTitle.setFont(juce::FontOptions(14.0f).withStyle("Bold"));
    sidebarContent.addAndMakeVisible(voiceTitle);

    const char* voiceNames[kVoiceCount] = { "Lead (Voice 1)", "Harmony (Voice 2)", "Bass (Voice 3)" };

    for (int i = 0; i < kVoiceCount; ++i)
    {
        // Voice label
        auto label = std::make_unique<juce::Label>();
        label->setText(voiceNames[i], juce::dontSendNotification);
        label->setJustificationType(juce::Justification::centredLeft);
        label->setFont(juce::FontOptions(12.0f).withStyle("Bold"));
        voiceLabels[i] = std::move(label);
        sidebarContent.addAndMakeVisible(*voiceLabels[i]);

        // Enable button
        auto enableButton = std::make_unique<juce::ToggleButton>("Enable");
        enableButton->setToggleState(voices[i].enabled, juce::dontSendNotification);
        enableButton->onClick = [this, i]()
        {
            if (voiceEnableButtons[i])
                voices[i].enabled = voiceEnableButtons[i]->getToggleState();
        };
        voiceEnableButtons[i] = std::move(enableButton);
        sidebarContent.addAndMakeVisible(*voiceEnableButtons[i]);

        // Tempo multiplier
        auto tempoLabel = std::make_unique<juce::Label>();
        tempoLabel->setText("Tempo", juce::dontSendNotification);
        tempoLabel->setJustificationType(juce::Justification::centredLeft);
        voiceTempoLabels[i] = std::move(tempoLabel);
        sidebarContent.addAndMakeVisible(*voiceTempoLabels[i]);

        auto tempoSelector = std::make_unique<juce::ComboBox>();
        tempoSelector->addItem("1/4×", 1);
        tempoSelector->addItem("1/2×", 2);
        tempoSelector->addItem("3/4×", 3);
        tempoSelector->addItem("1×", 4);
        tempoSelector->addItem("1.5×", 5);
        tempoSelector->addItem("2×", 6);
        tempoSelector->addItem("3×", 7);
        tempoSelector->addItem("4×", 8);
        tempoSelector->setSelectedId(4); // Default to 1×
        tempoSelector->onChange = [this, i]()
        {
            if (!voiceTempoSelectors[i])
                return;

            const int selectedId = voiceTempoSelectors[i]->getSelectedId();
            switch (selectedId)
            {
                case 1: voices[i].bpmRatio = 0.25f; break;
                case 2: voices[i].bpmRatio = 0.5f; break;
                case 3: voices[i].bpmRatio = 0.75f; break;
                case 4: voices[i].bpmRatio = 1.0f; break;
                case 5: voices[i].bpmRatio = 1.5f; break;
                case 6: voices[i].bpmRatio = 2.0f; break;
                case 7: voices[i].bpmRatio = 3.0f; break;
                case 8: voices[i].bpmRatio = 4.0f; break;
                default: voices[i].bpmRatio = 1.0f; break;
            }
        };
        voiceTempoSelectors[i] = std::move(tempoSelector);
        sidebarContent.addAndMakeVisible(*voiceTempoSelectors[i]);

        // Note offset (semitones)
        auto offsetLabel = std::make_unique<juce::Label>();
        offsetLabel->setText("Offset (st)", juce::dontSendNotification);
        offsetLabel->setJustificationType(juce::Justification::centredLeft);
        voiceNoteOffsetLabels[i] = std::move(offsetLabel);
        sidebarContent.addAndMakeVisible(*voiceNoteOffsetLabels[i]);

        auto offsetSlider = std::make_unique<juce::Slider>();
        offsetSlider->setSliderStyle(juce::Slider::LinearHorizontal);
        offsetSlider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
        offsetSlider->setRange(-24, 24, 1);
        offsetSlider->setValue(voices[i].noteOffset);
        offsetSlider->onValueChange = [this, i]()
        {
            if (voiceNoteOffsetSliders[i])
                voices[i].noteOffset = static_cast<int>(voiceNoteOffsetSliders[i]->getValue());
        };
        voiceNoteOffsetSliders[i] = std::move(offsetSlider);
        sidebarContent.addAndMakeVisible(*voiceNoteOffsetSliders[i]);

        // Density
        auto densityLabel = std::make_unique<juce::Label>();
        densityLabel->setText("Density", juce::dontSendNotification);
        densityLabel->setJustificationType(juce::Justification::centredLeft);
        voiceDensityLabels[i] = std::move(densityLabel);
        sidebarContent.addAndMakeVisible(*voiceDensityLabels[i]);

        auto densitySlider = std::make_unique<juce::Slider>();
        densitySlider->setSliderStyle(juce::Slider::LinearHorizontal);
        densitySlider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
        densitySlider->setRange(0.0, 1.0, 0.05);
        densitySlider->setValue(voices[i].density);
        densitySlider->onValueChange = [this, i]()
        {
            if (voiceDensitySliders[i])
                voices[i].density = static_cast<float>(voiceDensitySliders[i]->getValue());
        };
        voiceDensitySliders[i] = std::move(densitySlider);
        sidebarContent.addAndMakeVisible(*voiceDensitySliders[i]);
    }
}

void MainComponent::startSequencerPlayback()
{
    const double bpm = std::max(20.0, gridModel.getCurrentBpm());
    const double intervalMs = std::max(1.0, 60000.0 / (bpm * static_cast<double>(kStepsPerBeat)));

    currentStepIndex = 0;
    useSequencerOutput.store(true);

    // Initialize all voices
    for (int i = 0; i < kVoiceCount; ++i)
    {
        voices[i].currentStep = voices[i].phaseOffset;
        voices[i].stepAccumulator = 0.0;
        voiceEnvelopes[i].setSampleRate(currentSampleRate);
        voiceEnvelopes[i].setParameters(globalAdsrParams);
        voiceEnvelopes[i].reset();
    }

    advanceSequencerStep();
    startTimer(static_cast<int>(std::round(intervalMs)));
}

void MainComponent::stopSequencerPlayback()
{
    stopTimer();
    useSequencerOutput.store(false);
    sequencerOutputValue.store(0.0f);
    currentStepIndex = 0;
    // Don't clear playhead - keep it at last position

    for (int i = 0; i < kVoiceCount; ++i)
    {
        voiceGateSamplesRemaining[i].store(0);
        voiceGateDigital[i].store(0.0f);
    }
    clockSamplesRemaining.store(0);
    clockDigital.store(0.0f);
    previewCvActive.store(false);
    previewSamplesRemaining.store(0);
}

void MainComponent::timerCallback()
{
    const double bpm = std::max(20.0, gridModel.getCurrentBpm());
    const double intervalMs = std::max(1.0, 60000.0 / (bpm * static_cast<double>(kStepsPerBeat)));

    // Advance each voice independently based on tempo multipliers
    for (int i = 0; i < kVoiceCount; ++i)
    {
        if (voices[i].enabled)
        {
            advanceVoiceStep(i, intervalMs);
        }
    }

    // Legacy single-voice step for backward compatibility (mainly for playhead)
    advanceSequencerStep();
}

void MainComponent::advanceVoiceStep(int voiceIndex, double intervalMs)
{
    if (voiceIndex < 0 || voiceIndex >= kVoiceCount)
        return;

    auto& voice = voices[voiceIndex];

    // Tempo multiplier logic: accumulate time and only step when threshold reached
    voice.stepAccumulator += voice.bpmRatio;

    if (voice.stepAccumulator < 1.0)
        return; // Not time to step yet

    voice.stepAccumulator -= 1.0;

    const int width = std::max(1, gridModel.getWidth());
    const int height = std::max(1, gridModel.getHeight());
    const int totalCells = width * height;

    if (totalCells <= 0)
        return;

    voice.currentStep = voice.currentStep % totalCells;
    const int step = voice.currentStep;
    const int x = step % width;
    const int y = step / width;

    const auto& cell = gridModel.cellAt(x, y);

    // Calculate pitch with voice offset (harmony)
    const float pitchValue = cellSemitoneToVoltage(cell, voice.noteOffset);
    voicePitchDigital[voiceIndex].store(pitchValue);

    // Apply density to probability
    const float effectiveProbability = cell.probability * voice.density;

    bool triggered = false;
    if (cell.active)
    {
        std::uniform_real_distribution<float> dist(0.0f, 1.0f);
        triggered = dist(rng) <= effectiveProbability;
    }

    if (triggered)
    {
        // Signal audio thread to trigger ADSR envelope
        voiceNoteOnPending[voiceIndex].store(true);
        voiceGateSamplesRemaining[voiceIndex].store(std::max(1, gateHoldSamples));
        voiceGateDigital[voiceIndex].store(kGateHighVoltage);
    }

    voice.currentStep = (voice.currentStep + 1) % totalCells;
}

void MainComponent::advanceSequencerStep()
{
    const int width = std::max(1, gridModel.getWidth());
    const int height = std::max(1, gridModel.getHeight());
    const int totalCells = width * height;

    if (totalCells <= 0)
        return;

    currentStepIndex = currentStepIndex % totalCells;
    const int step = currentStepIndex;
    const int x = step % width;
    const int y = step / width;

    const auto& cell = gridModel.cellAt(x, y);

    const float pitchValue = cellSemitoneToVoltage(cell);
    voicePitchDigital[0].store(pitchValue);

    bool triggered = false;
    if (cell.active)
    {
        std::uniform_real_distribution<float> dist(0.0f, 1.0f);
        triggered = dist(rng) <= cell.probability;
    }

    if (triggered)
    {
        voiceGateSamplesRemaining[0].store(std::max(1, gateHoldSamples));
        voiceGateDigital[0].store(kGateHighVoltage);
    }

    clockSamplesRemaining.store(std::max(1, clockHoldSamples));
    clockDigital.store(kGateHighVoltage);

    const float calibratedPitch = pitchValue + voiceCalibrationDigital[0].load();
    sequencerOutputValue.store(calibratedPitch);
    updateSelectedCellInfo({ x, y });
    gridComponent.setPlayheadCell({ x, y });

    currentStepIndex = (currentStepIndex + 1) % totalCells;
}

float MainComponent::cellSemitoneToVoltage(const cvseq::GridCell& cell, int semitoneOffset) const
{
    constexpr float voltsPerOctaveDigital = 0.1f; // digital units per volt in 1V/oct scaling
    constexpr int semitonesPerOctave = 12;
    const int reference = pitchReferenceSemitones.load();
    return static_cast<float>((cell.semitones + semitoneOffset) - reference) * (voltsPerOctaveDigital / static_cast<float>(semitonesPerOctave));
}

void MainComponent::updateVoiceCalibration(int index, double semitoneOffset)
{
    if (index < 0 || index >= kVoiceCount)
        return;

    constexpr float voltsPerOctaveDigital = 0.1f;
    constexpr float semitoneToDigital = voltsPerOctaveDigital / 12.0f;
    voiceCalibrationDigital[index].store(static_cast<float>(semitoneOffset) * semitoneToDigital);
}
void MainComponent::previewCell(juce::Point<int> cell)
{
    if (cell.x < 0 || cell.y < 0)
        return;

    const int width = gridModel.getWidth();
    const int height = gridModel.getHeight();
    if (cell.x >= width || cell.y >= height)
        return;

    const auto& data = gridModel.cellAt(cell.x, cell.y);
    const float pitch = cellSemitoneToVoltage(data);
    voicePitchDigital[0].store(pitch);
    voiceGateDigital[0].store(kGateHighVoltage);
    voiceGateSamplesRemaining[0].store(std::max(1, gateHoldSamples));
    clockDigital.store(0.0f);
    clockSamplesRemaining.store(0);

    if (channelAssignments[0] == ChannelSource::manualCv)
        useSequencerOutput.store(false);

    if (isCvModeActive())
    {
        previewCvActive.store(true);
        previewSamplesRemaining.store(0);
    }
    else
    {
        const double baseFrequency = 16.351597831287414; // C0 in Hz
        const double frequency = baseFrequency * std::pow(2.0, static_cast<double>(data.semitones) / 12.0);
        previewFrequency.store(static_cast<float>(frequency));
        previewSamplesRemaining.store(static_cast<int>(currentSampleRate * 0.25)); // ~250ms tone
        previewCvActive.store(false);
    }
}
