import SwiftUI

struct ContentView: View {
    @StateObject private var audioEngine = CVAudioEngine()
    @State private var bpm: Double = 120.0
    @State private var direction: ClockGenerator.Direction = .forward
    @State private var sequenceLength: Int = 8

    // Step states (pitch, time, strength knobs)
    @State private var stepStates: [StepState] = Array(repeating: .default, count: 8)
    @State private var stepActive: [Bool] = Array(repeating: true, count: 8)

    // Make Noise color palette
    private let goldColor = Color(red: 0.85, green: 0.75, blue: 0.45)
    private let darkGray = Color(red: 0.15, green: 0.15, blue: 0.15)
    private let creamColor = Color(red: 0.95, green: 0.92, blue: 0.85)
    private let backgroundColor = Color(red: 0.12, green: 0.12, blue: 0.12)

    var body: some View {
        ZStack {
            backgroundColor
                .ignoresSafeArea()

            VStack(spacing: 24) {
                // Header
                headerView

                // Device Selection
                deviceSelectionView

                // Transport Controls
                transportControlsView

                // Step Buttons
                stepButtonsView

                // Parameter Knobs (3 rows x 8 steps)
                parameterKnobsView

                // LED Meters
                ledMetersView

                Spacer()

                // Status Bar
                statusBarView
            }
            .padding(24)
        }
        .frame(width: 1200, height: 900)
        .preferredColorScheme(.dark)
    }

    // MARK: - Header

    private var headerView: some View {
        VStack(spacing: 8) {
            Text("ZERO CTRL")
                .font(.system(size: 42, weight: .black, design: .monospaced))
                .foregroundColor(goldColor)

            Text("8-Step CV Sequencer")
                .font(.system(size: 14, weight: .medium))
                .foregroundColor(creamColor.opacity(0.7))
        }
    }

    // MARK: - Device Selection

    private var deviceSelectionView: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("AUDIO DEVICE")
                .font(.system(size: 12, weight: .bold))
                .foregroundColor(goldColor)

            HStack {
                Picker("Device", selection: Binding(
                    get: { audioEngine.selectedDevice?.id ?? 0 },
                    set: { deviceID in
                        if let device = audioEngine.availableDevices.first(where: { $0.id == deviceID }) {
                            audioEngine.selectDevice(device)
                        }
                    }
                )) {
                    ForEach(audioEngine.availableDevices) { device in
                        HStack {
                            Text(device.name)
                            if device.isES8 {
                                Text("⭐").foregroundColor(goldColor)
                            }
                            Text("(\(device.outputChannels) ch)")
                                .foregroundColor(creamColor.opacity(0.5))
                        }
                        .tag(device.id)
                    }
                }
                .frame(maxWidth: .infinity)

                Button(action: {
                    audioEngine.refreshDevices()
                }) {
                    Image(systemName: "arrow.clockwise")
                        .foregroundColor(goldColor)
                }
            }
        }
        .padding()
        .background(darkGray.opacity(0.5))
        .cornerRadius(8)
    }

    // MARK: - Transport Controls

    private var transportControlsView: some View {
        HStack(spacing: 24) {
            // BPM Control
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text("TEMPO")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(goldColor)
                    Spacer()
                    Text("\(Int(bpm)) BPM")
                        .font(.system(size: 16, weight: .bold, design: .monospaced))
                        .foregroundColor(creamColor)
                }

                Slider(value: $bpm, in: 30...300, step: 1) {
                    Text("BPM")
                }
                .tint(goldColor)
                .onChange(of: bpm) { newValue in
                    audioEngine.setBPM(newValue)
                }
            }
            .frame(maxWidth: 300)

            // Play/Stop
            Button(action: {
                if audioEngine.isRunning {
                    audioEngine.stop()
                } else {
                    do {
                        try audioEngine.start()
                    } catch {
                        print("Failed to start: \(error)")
                    }
                }
            }) {
                HStack {
                    Image(systemName: audioEngine.isRunning ? "stop.fill" : "play.fill")
                    Text(audioEngine.isRunning ? "STOP" : "PLAY")
                }
                .font(.system(size: 16, weight: .bold))
                .foregroundColor(backgroundColor)
                .padding(.horizontal, 32)
                .padding(.vertical, 12)
                .background(audioEngine.isRunning ? Color.red : goldColor)
                .cornerRadius(8)
            }
            .buttonStyle(.plain)

            // Direction
            VStack(alignment: .leading, spacing: 8) {
                Text("DIRECTION")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundColor(goldColor)

                Picker("Direction", selection: $direction) {
                    Text("▶").tag(ClockGenerator.Direction.forward)
                    Text("◀").tag(ClockGenerator.Direction.backward)
                    Text("⟷").tag(ClockGenerator.Direction.pingPong)
                    Text("🎲").tag(ClockGenerator.Direction.random)
                }
                .pickerStyle(.segmented)
                .onChange(of: direction) { newValue in
                    audioEngine.setDirection(newValue)
                }
            }
            .frame(maxWidth: 200)

            // Length
            VStack(alignment: .leading, spacing: 8) {
                Text("LENGTH")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundColor(goldColor)

                Picker("Length", selection: $sequenceLength) {
                    ForEach(1...8, id: \.self) { length in
                        Text("\(length)").tag(length)
                    }
                }
                .pickerStyle(.segmented)
                .onChange(of: sequenceLength) { newValue in
                    audioEngine.setSequenceLength(newValue)
                }
            }
            .frame(maxWidth: 200)
        }
        .padding()
        .background(darkGray.opacity(0.5))
        .cornerRadius(8)
    }

    // MARK: - Step Buttons

    private var stepButtonsView: some View {
        HStack(spacing: 16) {
            ForEach(0..<8) { stepIndex in
                StepButton(
                    stepNumber: stepIndex + 1,
                    isActive: Binding(
                        get: { stepActive[stepIndex] },
                        set: { newValue in
                            stepActive[stepIndex] = newValue
                            updateStepState(stepIndex: stepIndex)
                        }
                    ),
                    isCurrentStep: audioEngine.currentStep == stepIndex && audioEngine.isRunning
                )
            }
        }
    }

    // MARK: - Parameter Knobs

    private var parameterKnobsView: some View {
        VStack(spacing: 20) {
            // Pitch row
            knobRow(
                label: "PITCH",
                parameter: .pitch,
                minValue: -5.0,
                maxValue: 5.0
            )

            // Time row
            knobRow(
                label: "TIME",
                parameter: .time,
                minValue: 0.0,
                maxValue: 5.0
            )

            // Strength row
            knobRow(
                label: "STRENGTH",
                parameter: .strength,
                minValue: 0.0,
                maxValue: 5.0
            )
        }
    }

    private func knobRow(label: String, parameter: StepParameter, minValue: Float, maxValue: Float) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(label)
                .font(.system(size: 12, weight: .bold))
                .foregroundColor(goldColor)

            HStack(spacing: 12) {
                ForEach(0..<8) { stepIndex in
                    RotaryKnob(
                        value: Binding(
                            get: {
                                let value = getValue(stepIndex: stepIndex, parameter: parameter)
                                return (value - minValue) / (maxValue - minValue)
                            },
                            set: { normalized in
                                let value = minValue + (normalized * (maxValue - minValue))
                                setValue(stepIndex: stepIndex, parameter: parameter, value: value)
                            }
                        ),
                        label: "\(stepIndex + 1)",
                        minValue: minValue,
                        maxValue: maxValue
                    )
                }
            }
        }
        .padding()
        .background(darkGray.opacity(0.3))
        .cornerRadius(8)
    }

    // MARK: - LED Meters

    private var ledMetersView: some View {
        HStack(spacing: 32) {
            meterView(label: "PITCH CV", value: currentPitchCV)
            meterView(label: "GATE CV", value: currentGateCV)
            meterView(label: "TIME CV", value: currentTimeCV)
            meterView(label: "STRENGTH CV", value: currentStrengthCV)
        }
        .padding()
        .background(darkGray.opacity(0.3))
        .cornerRadius(8)
    }

    private func meterView(label: String, value: Float) -> some View {
        VStack(spacing: 8) {
            Text(label)
                .font(.system(size: 10, weight: .bold))
                .foregroundColor(goldColor)

            LedMeter(value: value)
        }
    }

    // MARK: - Status Bar

    private var statusBarView: some View {
        HStack {
            if audioEngine.isRunning {
                HStack(spacing: 6) {
                    Circle()
                        .fill(Color.green)
                        .frame(width: 8, height: 8)
                    Text("Running at 96kHz")
                        .font(.system(size: 10))
                        .foregroundColor(creamColor.opacity(0.7))
                }
            }

            Spacer()

            if let device = audioEngine.selectedDevice {
                Text("\(device.name) • \(device.outputChannels) channels")
                    .font(.system(size: 10))
                    .foregroundColor(creamColor.opacity(0.7))
            }

            Spacer()

            Text("🤖 Generated with Claude Code")
                .font(.system(size: 10))
                .foregroundColor(creamColor.opacity(0.5))
        }
        .padding(.horizontal)
    }

    // MARK: - Helper Methods

    enum StepParameter {
        case pitch, time, strength
    }

    private func getValue(stepIndex: Int, parameter: StepParameter) -> Float {
        guard stepIndex >= 0 && stepIndex < 8 else { return 0.0 }

        switch parameter {
        case .pitch:
            return stepStates[stepIndex].pitchCv
        case .time:
            return stepStates[stepIndex].timeCv
        case .strength:
            return stepStates[stepIndex].strengthCv
        }
    }

    private func setValue(stepIndex: Int, parameter: StepParameter, value: Float) {
        guard stepIndex >= 0 && stepIndex < 8 else { return }

        switch parameter {
        case .pitch:
            stepStates[stepIndex].pitchCv = value
        case .time:
            stepStates[stepIndex].timeCv = value
        case .strength:
            stepStates[stepIndex].strengthCv = value
        }

        updateStepState(stepIndex: stepIndex)
    }

    private func updateStepState(stepIndex: Int) {
        var state = stepStates[stepIndex]
        state.active = stepActive[stepIndex]
        audioEngine.setStepState(stepIndex: stepIndex, state: state)
    }

    // Current CV values for display
    private var currentPitchCV: Float {
        let state = audioEngine.getModel().getCurrentStepState()
        return state.pitchCv
    }

    private var currentGateCV: Float {
        return audioEngine.isRunning ? 5.0 : 0.0
    }

    private var currentTimeCV: Float {
        let state = audioEngine.getModel().getCurrentStepState()
        return state.timeCv
    }

    private var currentStrengthCV: Float {
        let state = audioEngine.getModel().getCurrentStepState()
        return state.strengthCv
    }
}

#Preview {
    ContentView()
}
