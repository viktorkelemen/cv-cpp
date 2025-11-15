#include "MainComponent.h"

#include "ErrorHandler.h"

#include <algorithm>

//==============================================================================
MainComponent::MainComponent()
{
    // Initialize controls
    initialiseControls();

    // Set up audio device manager
    deviceManager_.initialiseWithDefaultDevices(0, 8);  // 0 inputs, 8 outputs for ES-8

    // Populate device list
    updateAudioDeviceList();

    deviceManager_.addAudioCallback(this);

    // Start UI update timer (30 fps)
    startTimer(33);

    setSize(800, 600);
}

MainComponent::~MainComponent()
{
    deviceManager_.removeAudioCallback(this);
    stopTimer();
}

void MainComponent::initialiseControls()
{
    // Create 8 step buttons (touchplate style)
    for (int i = 0; i < 8; ++i)
    {
        stepButtons_[i] = std::make_unique<StepButton>(i + 1);
        addAndMakeVisible(stepButtons_[i].get());

        stepButtons_[i]->onClick = [this, i](int step)
        {
            // Select this step for editing
            selectStep(i);
        };
    }

    // Create 8 LED meters for CV outputs
    const char* meterLabels[] = {"PITCH", "GATE", "TIME", "STRN", "CH5", "CH6", "CH7", "CH8"};
    for (int i = 0; i < 8; ++i)
    {
        cvMeters_[i] = std::make_unique<LedMeter>(meterLabels[i]);
        addAndMakeVisible(cvMeters_[i].get());
        cvMeters_[i]->setRange(-5.0f, 5.0f);  // -5V to +5V range
    }

    // Step editor panel
    addAndMakeVisible(stepEditorTitle_);
    stepEditorTitle_.setText("STEP 1 EDITOR", juce::dontSendNotification);
    stepEditorTitle_.setJustificationType(juce::Justification::centred);
    stepEditorTitle_.setColour(juce::Label::textColourId, juce::Colour(0xFFE8E0D5));

    // Pitch knob
    addAndMakeVisible(pitchKnob_);
    pitchKnob_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    pitchKnob_.setRange(-5.0, 5.0, 0.01);
    pitchKnob_.setValue(0.0);
    pitchKnob_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    pitchKnob_.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xFFFFB000));
    pitchKnob_.setColour(juce::Slider::thumbColourId, juce::Colour(0xFFE8E0D5));
    pitchKnob_.onValueChange = [this]()
    {
        auto state = model_.getStepState(selectedStep_);
        state.pitchCv = static_cast<float>(pitchKnob_.getValue());
        model_.setStepState(selectedStep_, state);
    };

    addAndMakeVisible(pitchLabel_);
    pitchLabel_.setText("PITCH", juce::dontSendNotification);
    pitchLabel_.setJustificationType(juce::Justification::centred);
    pitchLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFCCCCCC));
    pitchLabel_.attachToComponent(&pitchKnob_, false);

    // Time knob
    addAndMakeVisible(timeKnob_);
    timeKnob_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    timeKnob_.setRange(0.0, 5.0, 0.01);
    timeKnob_.setValue(2.5);
    timeKnob_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    timeKnob_.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xFFFFB000));
    timeKnob_.setColour(juce::Slider::thumbColourId, juce::Colour(0xFFE8E0D5));
    timeKnob_.onValueChange = [this]()
    {
        auto state = model_.getStepState(selectedStep_);
        state.timeCv = static_cast<float>(timeKnob_.getValue());
        model_.setStepState(selectedStep_, state);
    };

    addAndMakeVisible(timeLabel_);
    timeLabel_.setText("TIME", juce::dontSendNotification);
    timeLabel_.setJustificationType(juce::Justification::centred);
    timeLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFCCCCCC));
    timeLabel_.attachToComponent(&timeKnob_, false);

    // Strength knob
    addAndMakeVisible(strengthKnob_);
    strengthKnob_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    strengthKnob_.setRange(0.0, 5.0, 0.01);
    strengthKnob_.setValue(5.0);
    strengthKnob_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    strengthKnob_.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xFFFFB000));
    strengthKnob_.setColour(juce::Slider::thumbColourId, juce::Colour(0xFFE8E0D5));
    strengthKnob_.onValueChange = [this]()
    {
        auto state = model_.getStepState(selectedStep_);
        state.strengthCv = static_cast<float>(strengthKnob_.getValue());
        model_.setStepState(selectedStep_, state);
    };

    addAndMakeVisible(strengthLabel_);
    strengthLabel_.setText("STRENGTH", juce::dontSendNotification);
    strengthLabel_.setJustificationType(juce::Justification::centred);
    strengthLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFCCCCCC));
    strengthLabel_.attachToComponent(&strengthKnob_, false);

    // Play/Stop button
    addAndMakeVisible(playStopButton_);
    playStopButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF2A2A2A));
    playStopButton_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFE8E0D5));
    playStopButton_.onClick = [this]()
    {
        if (model_.isRunning())
        {
            model_.stop();
        }
        else
        {
            model_.start();
        }
        updatePlayButtonState();
    };

    // BPM slider
    addAndMakeVisible(bpmSlider_);
    bpmSlider_.setRange(20.0, 300.0, 0.1);
    bpmSlider_.setValue(120.0);
    bpmSlider_.setTextValueSuffix(" BPM");
    bpmSlider_.onValueChange = [this]()
    {
        model_.setBpm(bpmSlider_.getValue());
    };

    addAndMakeVisible(bpmLabel_);
    bpmLabel_.setText("BPM", juce::dontSendNotification);
    bpmLabel_.attachToComponent(&bpmSlider_, true);

    // Direction selector
    addAndMakeVisible(directionSelector_);
    directionSelector_.addItem("Forward", 1);
    directionSelector_.addItem("Backward", 2);
    directionSelector_.addItem("Random", 3);
    directionSelector_.addItem("Ping-Pong", 4);
    directionSelector_.setSelectedId(1);
    directionSelector_.onChange = [this]()
    {
        int selection = directionSelector_.getSelectedId();
        cvseq::ClockGenerator::Direction dir;

        switch (selection)
        {
            case 1: dir = cvseq::ClockGenerator::Direction::Forward; break;
            case 2: dir = cvseq::ClockGenerator::Direction::Backward; break;
            case 3: dir = cvseq::ClockGenerator::Direction::Random; break;
            case 4: dir = cvseq::ClockGenerator::Direction::PingPong; break;
            default: dir = cvseq::ClockGenerator::Direction::Forward; break;
        }

        model_.setDirection(dir);
    };

    addAndMakeVisible(directionLabel_);
    directionLabel_.setText("Direction", juce::dontSendNotification);
    directionLabel_.attachToComponent(&directionSelector_, true);

    // Sequence length selector
    addAndMakeVisible(sequenceLengthSelector_);
    for (int i = 1; i <= 8; ++i)
    {
        sequenceLengthSelector_.addItem(juce::String(i) + " steps", i);
    }
    sequenceLengthSelector_.setSelectedId(8);
    sequenceLengthSelector_.onChange = [this]()
    {
        model_.setSequenceLength(sequenceLengthSelector_.getSelectedId());
    };

    addAndMakeVisible(sequenceLengthLabel_);
    sequenceLengthLabel_.setText("Length", juce::dontSendNotification);
    sequenceLengthLabel_.attachToComponent(&sequenceLengthSelector_, true);

    // Status label
    addAndMakeVisible(statusLabel_);
    statusLabel_.setText("Ready", juce::dontSendNotification);
    statusLabel_.setJustificationType(juce::Justification::centred);

    // Remove old step indicator - now using step buttons

    // Audio device selector
    addAndMakeVisible(audioDeviceSelector_);
    audioDeviceSelector_.onChange = [this]()
    {
        selectAudioDevice(audioDeviceSelector_.getSelectedItemIndex());
    };

    addAndMakeVisible(audioDeviceLabel_);
    audioDeviceLabel_.setText("Audio Device", juce::dontSendNotification);
    audioDeviceLabel_.attachToComponent(&audioDeviceSelector_, true);

    // Refresh devices button
    addAndMakeVisible(refreshDevicesButton_);
    refreshDevicesButton_.onClick = [this]()
    {
        updateAudioDeviceList();
    };
}

void MainComponent::resized()
{
    auto area = getLocalBounds();

    // Top section: Step buttons (touchplates)
    auto stepArea = area.removeFromTop(160);
    stepArea = stepArea.reduced(20, 30);

    int stepWidth = stepArea.getWidth() / 8;
    for (int i = 0; i < 8; ++i)
    {
        auto buttonBounds = stepArea.removeFromLeft(stepWidth).reduced(5);
        stepButtons_[i]->setBounds(buttonBounds);
    }

    // Step editor panel (below step buttons)
    auto editorArea = area.removeFromTop(140);
    editorArea = editorArea.reduced(20, 10);

    auto titleArea = editorArea.removeFromTop(25);
    stepEditorTitle_.setBounds(titleArea);

    editorArea.removeFromTop(5);

    // Three knobs side by side
    int knobWidth = editorArea.getWidth() / 3;

    auto pitchArea = editorArea.removeFromLeft(knobWidth);
    pitchArea.removeFromTop(20);  // Space for label
    pitchKnob_.setBounds(pitchArea.reduced(10));

    auto timeArea = editorArea.removeFromLeft(knobWidth);
    timeArea.removeFromTop(20);
    timeKnob_.setBounds(timeArea.reduced(10));

    auto strengthArea = editorArea.removeFromLeft(knobWidth);
    strengthArea.removeFromTop(20);
    strengthKnob_.setBounds(strengthArea.reduced(10));

    // Bottom section: Controls and meters
    auto bottomArea = area.reduced(20, 5);

    // Left side: LED Meters (8 channels)
    auto metersArea = bottomArea.removeFromLeft(400);
    int meterWidth = metersArea.getWidth() / 8;
    for (int i = 0; i < 8; ++i)
    {
        auto meterBounds = metersArea.removeFromLeft(meterWidth).reduced(4);
        cvMeters_[i]->setBounds(meterBounds);
    }

    bottomArea.removeFromLeft(20);  // Spacing

    // Right side: Transport controls
    auto controlsArea = bottomArea;

    // Play/Stop button
    auto buttonArea = controlsArea.removeFromTop(50);
    playStopButton_.setBounds(buttonArea.reduced(0, 5));

    controlsArea.removeFromTop(10);

    // BPM slider
    auto bpmArea = controlsArea.removeFromTop(40);
    bpmLabel_.setBounds(bpmArea.removeFromLeft(60));
    bpmSlider_.setBounds(bpmArea);

    controlsArea.removeFromTop(5);

    // Direction selector
    auto dirArea = controlsArea.removeFromTop(35);
    directionLabel_.setBounds(dirArea.removeFromLeft(80));
    directionSelector_.setBounds(dirArea);

    controlsArea.removeFromTop(5);

    // Sequence length selector
    auto lengthArea = controlsArea.removeFromTop(35);
    sequenceLengthLabel_.setBounds(lengthArea.removeFromLeft(80));
    sequenceLengthSelector_.setBounds(lengthArea);

    controlsArea.removeFromTop(10);

    // Audio device selector
    auto deviceArea = controlsArea.removeFromTop(35);
    audioDeviceLabel_.setBounds(deviceArea.removeFromLeft(100));
    auto deviceControls = deviceArea;
    audioDeviceSelector_.setBounds(deviceControls.removeFromLeft(deviceControls.getWidth() - 120));
    refreshDevicesButton_.setBounds(deviceControls.reduced(2, 0));

    controlsArea.removeFromTop(5);

    // Status at bottom
    statusLabel_.setBounds(controlsArea.removeFromTop(25));
}

void MainComponent::paint(juce::Graphics& g)
{
    // Make Noise inspired dark panel background
    g.fillAll(juce::Colour(0xFF1A1A1A));

    // Subtle gradient for depth
    juce::ColourGradient gradient(
        juce::Colour(0xFF222222), 0, 0,
        juce::Colour(0xFF1A1A1A), 0, static_cast<float>(getHeight()),
        false
    );
    g.setGradientFill(gradient);
    g.fillAll();

    // Draw title at top
    auto titleArea = getLocalBounds().removeFromTop(30);
    g.setColour(juce::Colour(0xFFE8E0D5));
    g.setFont(juce::Font(18.0f, juce::Font::bold));
    g.drawText("ZERO CTRL", titleArea, juce::Justification::centred);

    // Draw separator line
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawHorizontalLine(titleArea.getBottom(), 0, static_cast<float>(getWidth()));
}

void MainComponent::audioDeviceIOCallbackWithContext(
    const float* const* inputChannelData,
    int numInputChannels,
    float* const* outputChannelData,
    int numOutputChannels,
    int numSamples,
    const juce::AudioIODeviceCallbackContext& context)
{
    juce::ignoreUnused(inputChannelData, numInputChannels, context);

    // Validate inputs
    if (outputChannelData == nullptr || numSamples <= 0)
    {
        cvseq::ErrorHandler::setAudioThreadError(true);
        return;
    }

    // Clear all output buffers first
    for (int ch = 0; ch < numOutputChannels; ++ch)
    {
        if (outputChannelData[ch] != nullptr)
        {
            std::fill_n(outputChannelData[ch], numSamples, 0.0f);
        }
    }

    // Process sequencer
    double sampleRate = currentSampleRate_.load(std::memory_order_relaxed);
    model_.processBlock(nullptr, numSamples, sampleRate);

    // Get current step state
    int currentStep = model_.getCurrentStep();
    cvseq::StepState currentState = model_.getCurrentStepState();

    // Store for UI display
    currentStepForDisplay_.store(currentStep, std::memory_order_relaxed);

    // Detect step change and trigger new gate
    if (model_.isRunning())
    {
        if (currentStep != lastStep_ && currentState.active)
        {
            lastStep_ = currentStep;

            // Calculate gate length from time CV
            int gateLengthSamples = static_cast<int>(timeToGateLength(currentState.timeCv, sampleRate));
            gateRemainingSamples_ = gateLengthSamples;
        }
    }
    else
    {
        gateRemainingSamples_ = 0;
    }

    // Store current values for UI display (from first 4 channels)
    float pitchDisplay = router_.getChannelOutput(0, model_, currentStep);
    float timeDisplay = router_.getChannelOutput(2, model_, currentStep);
    float strengthDisplay = router_.getChannelOutput(3, model_, currentStep);

    currentPitchCv_.store(pitchDisplay, std::memory_order_relaxed);
    currentTimeCv_.store(timeDisplay, std::memory_order_relaxed);
    currentStrengthCv_.store(strengthDisplay, std::memory_order_relaxed);

    // Output to all 8 channels using router
    int channelsToUse = std::min(numOutputChannels, 8);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        // Determine gate state
        float gateOut = 0.0f;

        if (gateRemainingSamples_ > 0)
        {
            gateOut = 5.0f;  // Standard 5V gate
            gateRemainingSamples_--;
        }

        currentGateCv_.store(gateOut, std::memory_order_relaxed);

        // Route signals to all channels
        for (int ch = 0; ch < channelsToUse; ++ch)
        {
            float rawValue = 0.0f;

            // Special handling for gate channel (channel 1 by default)
            if (ch == 1)
            {
                rawValue = gateOut;
            }
            else
            {
                rawValue = router_.getChannelOutput(ch, model_, currentStep);
            }

            // Apply calibration
            float calibratedValue = calibrationManager_.applyCalibratedCV(ch, rawValue);

            // Output
            outputChannelData[ch][sample] = calibratedValue;
        }
    }
}

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    if (device != nullptr)
    {
        currentSampleRate_.store(device->getCurrentSampleRate(), std::memory_order_relaxed);
        statusLabel_.setText("Running at " + juce::String(device->getCurrentSampleRate()) + " Hz",
                           juce::dontSendNotification);
    }
}

void MainComponent::audioDeviceStopped()
{
    statusLabel_.setText("Audio stopped", juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    // Update UI
    updatePlayButtonState();

    // Update step buttons
    int currentStep = currentStepForDisplay_.load(std::memory_order_relaxed);
    for (int i = 0; i < 8; ++i)
    {
        stepButtons_[i]->setCurrent(i == currentStep);

        // Update active state from model
        auto state = model_.getStepState(i);
        stepButtons_[i]->setActive(state.active);
    }

    // Update LED meters with current CV values
    float pitch = currentPitchCv_.load(std::memory_order_relaxed);
    float gate = currentGateCv_.load(std::memory_order_relaxed);
    float time = currentTimeCv_.load(std::memory_order_relaxed);
    float strength = currentStrengthCv_.load(std::memory_order_relaxed);

    cvMeters_[0]->setValue(pitch);    // Pitch: -5V to +5V
    cvMeters_[1]->setValue(gate);     // Gate: 0V to 5V
    cvMeters_[2]->setValue(time);     // Time: 0V to 5V
    cvMeters_[3]->setValue(strength); // Strength: 0V to 5V

    // CH5-8 currently unused, set to 0
    for (int i = 4; i < 8; ++i)
    {
        cvMeters_[i]->setValue(0.0f);
    }

    // Check for audio thread errors
    if (cvseq::ErrorHandler::hasAudioThreadError())
    {
        statusLabel_.setText("Audio Error!", juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, juce::Colours::red);
    }
}

void MainComponent::updatePlayButtonState()
{
    if (model_.isRunning())
    {
        playStopButton_.setButtonText("■ STOP");
        playStopButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF8B0000));
        playStopButton_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        playStopButton_.setButtonText("▶ START");
        playStopButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF2A2A2A));
        playStopButton_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFE8E0D5));
    }
}

void MainComponent::selectStep(int stepIndex)
{
    if (stepIndex < 0 || stepIndex >= 8)
        return;

    selectedStep_ = stepIndex;

    // Update editor title
    stepEditorTitle_.setText("STEP " + juce::String(stepIndex + 1) + " EDITOR", juce::dontSendNotification);

    // Load step values into knobs
    updateStepEditorValues();
}

void MainComponent::updateStepEditorValues()
{
    auto state = model_.getStepState(selectedStep_);

    pitchKnob_.setValue(state.pitchCv, juce::dontSendNotification);
    timeKnob_.setValue(state.timeCv, juce::dontSendNotification);
    strengthKnob_.setValue(state.strengthCv, juce::dontSendNotification);
}

float MainComponent::stepStateToCvVoltage(const cvseq::StepState& state) const noexcept
{
    // Pitch CV is already in volts
    return state.pitchCv;
}

float MainComponent::timeToGateLength(float timeCv, double sampleRate) const noexcept
{
    // Map timeCv (0-5V) to gate length (5ms - 2000ms)
    // Linear mapping for Phase 1
    float normalizedTime = std::clamp(timeCv / 5.0f, 0.0f, 1.0f);

    const float minGateLengthMs = 5.0f;
    const float maxGateLengthMs = 2000.0f;

    float gateLengthMs = minGateLengthMs + normalizedTime * (maxGateLengthMs - minGateLengthMs);

    // Convert to samples
    return (gateLengthMs / 1000.0f) * static_cast<float>(sampleRate);
}

void MainComponent::updateAudioDeviceList()
{
    audioDeviceSelector_.clear();

    auto deviceType = deviceManager_.getCurrentDeviceTypeObject();
    if (deviceType == nullptr)
    {
        statusLabel_.setText("No audio device types available", juce::dontSendNotification);
        return;
    }

    auto outputDevices = deviceType->getDeviceNames(false);  // false = output devices

    int es8Index = -1;
    int selectedIndex = 0;

    for (int i = 0; i < outputDevices.size(); ++i)
    {
        audioDeviceSelector_.addItem(outputDevices[i], i + 1);

        // Check if this is the ES-8
        if (outputDevices[i].contains("ES-8") ||
            outputDevices[i].contains("Expert Sleepers") ||
            outputDevices[i].contains("ES8"))
        {
            es8Index = i;
        }
    }

    // Get current device
    juce::AudioDeviceManager::AudioDeviceSetup currentSetup;
    deviceManager_.getAudioDeviceSetup(currentSetup);

    // Try to select ES-8 if found, otherwise select current device
    if (es8Index >= 0)
    {
        audioDeviceSelector_.setSelectedItemIndex(es8Index);
        selectAudioDevice(es8Index);
        statusLabel_.setText("ES-8 detected: " + outputDevices[es8Index], juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, juce::Colours::green);
    }
    else
    {
        // Select current device
        for (int i = 0; i < outputDevices.size(); ++i)
        {
            if (outputDevices[i] == currentSetup.outputDeviceName)
            {
                audioDeviceSelector_.setSelectedItemIndex(i);
                break;
            }
        }
        statusLabel_.setText("ES-8 not found - using: " + currentSetup.outputDeviceName, juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, juce::Colours::orange);
    }
}

void MainComponent::selectAudioDevice(int index)
{
    auto deviceType = deviceManager_.getCurrentDeviceTypeObject();
    if (deviceType == nullptr)
        return;

    auto outputDevices = deviceType->getDeviceNames(false);
    if (index < 0 || index >= outputDevices.size())
        return;

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager_.getAudioDeviceSetup(setup);
    setup.outputDeviceName = outputDevices[index];

    juce::String error = deviceManager_.setAudioDeviceSetup(setup, true);

    if (error.isEmpty())
    {
        statusLabel_.setText("Connected to: " + outputDevices[index], juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, juce::Colours::green);
    }
    else
    {
        statusLabel_.setText("Error: " + error, juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, juce::Colours::red);
    }
}
