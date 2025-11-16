import Foundation
import AVFoundation
import CoreAudio
import Atomics

/// Audio engine that generates CV signals via ES-8 or compatible DC-coupled interface
class CVAudioEngine: ObservableObject {

    // MARK: - Published Properties

    @Published var availableDevices: [AudioDeviceManager.DeviceInfo] = []
    @Published var selectedDevice: AudioDeviceManager.DeviceInfo?
    @Published var isRunning: Bool = false
    @Published var currentStep: Int = 0
    @Published var errorMessage: String?

    // MARK: - Audio Components

    private var audioEngine: AVAudioEngine?
    private var sourceNode: AVAudioSourceNode?

    private let model: ZeroCtrlModel
    private let router: CvOutputRouter
    private let calibrationManager: CalibrationManager

    // MARK: - Audio Thread State

    // Gate timing (audio thread only)
    private var gateRemainingSamples: Int = 0
    private var lastStep: Int = -1

    // Atomics for UI thread communication
    private let currentStepAtomic = ManagedAtomic<Int>(0)

    // MARK: - Initialization

    init() {
        self.model = ZeroCtrlModel()
        self.router = CvOutputRouter()
        self.calibrationManager = CalibrationManager()

        // Load calibration
        let calibFile = CalibrationManager.getDefaultCalibrationFile()
        _ = calibrationManager.loadFromFile(calibFile)

        // Discover devices
        refreshDevices()

        // Start UI update timer
        startUITimer()
    }

    // MARK: - Device Management

    func refreshDevices() {
        availableDevices = AudioDeviceManager.getOutputDevices()

        // Auto-select ES-8 if available
        if selectedDevice == nil {
            selectedDevice = AudioDeviceManager.findES8Device()
                ?? availableDevices.first
        }
    }

    func selectDevice(_ device: AudioDeviceManager.DeviceInfo) {
        if isRunning {
            stop()
        }
        selectedDevice = device
    }

    // MARK: - Audio Engine Control

    func start() throws {
        print("🎵 CVAudioEngine.start() called")

        guard let device = selectedDevice else {
            print("❌ No device selected")
            throw CVAudioError.noDeviceSelected
        }

        print("✅ Selected device: \(device.name) (\(device.outputChannels) channels)")

        // Create audio engine
        let engine = AVAudioEngine()
        print("✅ AVAudioEngine created")

        // Determine sample rate and channel count
        let sampleRate: Double = 96000.0  // Prefer 96kHz for better CV accuracy
        let channelCount = min(device.outputChannels, 8)  // ES-8 has 8 outputs

        print("🔍 Requesting format - sampleRate: \(sampleRate), channels: \(channelCount)")

        guard let format = AVAudioFormat(
            standardFormatWithSampleRate: sampleRate,
            channels: AVAudioChannelCount(channelCount)
        ) else {
            print("❌ AVAudioFormat creation failed!")
            throw CVAudioError.invalidFormat
        }

        print("✅ Format created successfully: \(format)")

        // Create source node for CV generation
        let node = createSourceNode(format: format, sampleRate: sampleRate)

        // Connect nodes
        engine.attach(node)
        engine.connect(node, to: engine.mainMixerNode, format: format)

        // Configure output device using Core Audio
        _ = AudioDeviceManager.setSystemDefaultDevice(deviceID: device.id)

        // Start engine
        print("🔄 Preparing audio engine...")
        engine.prepare()
        print("🔄 Starting audio engine...")
        try engine.start()
        print("✅ Audio engine started successfully!")

        // Save references
        self.audioEngine = engine
        self.sourceNode = node

        // Start sequencer
        print("🔄 Starting sequencer...")
        model.start()
        print("✅ Sequencer started!")

        DispatchQueue.main.async {
            self.isRunning = true
            self.errorMessage = nil
            print("✅ UI updated - isRunning = true")
        }
    }

    func stop() {
        audioEngine?.stop()
        model.stop()

        DispatchQueue.main.async {
            self.isRunning = false
            self.currentStep = 0
        }
    }

    // MARK: - Model Access

    func getModel() -> ZeroCtrlModel {
        return model
    }

    func getRouter() -> CvOutputRouter {
        return router
    }

    func getCalibrationManager() -> CalibrationManager {
        return calibrationManager
    }

    // MARK: - Parameter Updates

    func setBPM(_ bpm: Double) {
        model.setBpm(bpm)
    }

    func setDirection(_ direction: ClockGenerator.Direction) {
        model.setDirection(direction)
    }

    func setSequenceLength(_ length: Int) {
        model.setSequenceLength(length)
    }

    func setStepState(stepIndex: Int, state: StepState) {
        model.setStepState(stepIndex: stepIndex, state: state)
    }

    // MARK: - Audio Render Callback

    private func createSourceNode(format: AVAudioFormat, sampleRate: Double) -> AVAudioSourceNode {
        var renderCallCount = 0

        let node = AVAudioSourceNode(format: format) { [weak self] _, timestamp, frameCount, audioBufferList -> OSStatus in
            guard let self = self else { return noErr }

            // Debug: Log first few render calls
            renderCallCount += 1
            if renderCallCount <= 3 {
                print("🎵 Audio render callback #\(renderCallCount) - frameCount: \(frameCount)")
            }

            // Get buffer pointers
            let ablPointer = UnsafeMutableAudioBufferListPointer(audioBufferList)

            // Process each frame (sample)
            for frame in 0..<Int(frameCount) {
                // Process sequencer model (generates clock events)
                let stepChanges = self.model.processBlock(
                    externalClockInput: nil,
                    numSamples: 1,
                    sampleRate: sampleRate
                )

                // Handle step changes
                if let change = stepChanges.first {
                    self.lastStep = change.step
                    self.currentStepAtomic.store(change.step, ordering: .relaxed)

                    // Calculate gate length from time CV
                    let timeCv = change.state.timeCv
                    // Gate length: 0V = 10ms, 5V = 500ms (at 120 BPM, quarter note = 500ms)
                    let gateLengthMs = 10.0 + (Double(timeCv) / 5.0) * 490.0
                    let gateLengthSamples = Int((gateLengthMs / 1000.0) * sampleRate)
                    self.gateRemainingSamples = gateLengthSamples
                }

                // Determine gate state
                let gateActive = self.gateRemainingSamples > 0
                if self.gateRemainingSamples > 0 {
                    self.gateRemainingSamples -= 1
                }

                // Generate CV for each output channel
                let currentStep = self.model.getCurrentStep()

                for channelIndex in 0..<ablPointer.count {
                    guard let channelData = ablPointer[channelIndex].mData?.assumingMemoryBound(to: Float.self) else {
                        continue
                    }

                    // Get routed CV value
                    var cv = self.router.getChannelOutput(
                        channel: channelIndex,
                        model: self.model,
                        currentStep: currentStep,
                        gateActive: gateActive
                    )

                    // Apply calibration
                    cv = self.calibrationManager.applyCalibratedCV(
                        channel: channelIndex,
                        rawCV: cv
                    )

                    // Write to output
                    channelData[frame] = cv
                }
            }

            return noErr
        }

        return node
    }

    // MARK: - UI Update Timer

    private var uiTimer: Timer?

    private func startUITimer() {
        uiTimer = Timer.scheduledTimer(withTimeInterval: 1.0 / 30.0, repeats: true) { [weak self] _ in
            guard let self = self else { return }

            let step = self.currentStepAtomic.load(ordering: .relaxed)
            if self.currentStep != step {
                DispatchQueue.main.async {
                    self.currentStep = step
                }
            }
        }
    }
}

// MARK: - Errors

enum CVAudioError: LocalizedError {
    case noDeviceSelected
    case invalidFormat
    case engineStartFailed

    var errorDescription: String? {
        switch self {
        case .noDeviceSelected:
            return "No audio device selected"
        case .invalidFormat:
            return "Invalid audio format"
        case .engineStartFailed:
            return "Failed to start audio engine"
        }
    }
}
