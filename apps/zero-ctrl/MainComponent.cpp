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

    // Try to select ES-8 if available
    auto deviceType = deviceManager_.getCurrentDeviceTypeObject();
    if (deviceType != nullptr)
    {
        auto deviceNames = deviceType->getDeviceNames();
        for (const auto& name : deviceNames)
        {
            if (name.contains("ES-8") || name.contains("Expert Sleepers"))
            {
                juce::AudioDeviceManager::AudioDeviceSetup setup;
                deviceManager_.getAudioDeviceSetup(setup);
                setup.outputDeviceName = name;
                deviceManager_.setAudioDeviceSetup(setup, true);
                break;
            }
        }
    }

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
    // Play/Stop button
    addAndMakeVisible(playStopButton_);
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

    // Step indicator
    addAndMakeVisible(stepIndicatorLabel_);
    stepIndicatorLabel_.setText("Step: 1", juce::dontSendNotification);
    stepIndicatorLabel_.setJustificationType(juce::Justification::centred);
    stepIndicatorLabel_.setFont(juce::Font(24.0f, juce::Font::bold));
}

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced(20);

    // Title area
    auto titleArea = area.removeFromTop(40);
    stepIndicatorLabel_.setBounds(titleArea);

    area.removeFromTop(10);

    // Play/Stop button
    auto buttonArea = area.removeFromTop(40);
    playStopButton_.setBounds(buttonArea.removeFromLeft(200));

    area.removeFromTop(20);

    // BPM slider
    auto bpmArea = area.removeFromTop(40);
    bpmArea.removeFromLeft(80);  // Space for label
    bpmSlider_.setBounds(bpmArea.removeFromLeft(300));

    area.removeFromTop(10);

    // Direction selector
    auto dirArea = area.removeFromTop(40);
    dirArea.removeFromLeft(80);
    directionSelector_.setBounds(dirArea.removeFromLeft(200));

    area.removeFromTop(10);

    // Sequence length selector
    auto lengthArea = area.removeFromTop(40);
    lengthArea.removeFromLeft(80);
    sequenceLengthSelector_.setBounds(lengthArea.removeFromLeft(200));

    area.removeFromTop(20);

    // Status at bottom
    auto statusArea = area.removeFromBottom(40);
    statusLabel_.setBounds(statusArea);
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(16.0f));

    // Draw CV output values
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(300);  // Skip the control area

    g.drawText("CV Outputs:", area.removeFromTop(30), juce::Justification::left);

    float pitch = currentPitchCv_.load(std::memory_order_relaxed);
    float gate = currentGateCv_.load(std::memory_order_relaxed);
    float time = currentTimeCv_.load(std::memory_order_relaxed);
    float strength = currentStrengthCv_.load(std::memory_order_relaxed);

    g.drawText("CH1 (Pitch):    " + juce::String(pitch, 3) + " V",
               area.removeFromTop(25), juce::Justification::left);
    g.drawText("CH2 (Gate):     " + juce::String(gate, 3) + " V",
               area.removeFromTop(25), juce::Justification::left);
    g.drawText("CH3 (Time):     " + juce::String(time, 3) + " V",
               area.removeFromTop(25), juce::Justification::left);
    g.drawText("CH4 (Strength): " + juce::String(strength, 3) + " V",
               area.removeFromTop(25), juce::Justification::left);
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

    // Update step indicator
    int step = currentStepForDisplay_.load(std::memory_order_relaxed);
    stepIndicatorLabel_.setText("Step: " + juce::String(step + 1), juce::dontSendNotification);

    // Check for audio thread errors
    if (cvseq::ErrorHandler::hasAudioThreadError())
    {
        statusLabel_.setText("Audio Error!", juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, juce::Colours::red);
    }

    // Trigger repaint for CV display
    repaint();
}

void MainComponent::updatePlayButtonState()
{
    if (model_.isRunning())
    {
        playStopButton_.setButtonText("Stop");
        playStopButton_.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
    }
    else
    {
        playStopButton_.setButtonText("Start");
        playStopButton_.setColour(juce::TextButton::buttonColourId,
                                 getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    }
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
