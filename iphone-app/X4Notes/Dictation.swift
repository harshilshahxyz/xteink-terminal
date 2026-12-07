import AVFoundation
import Speech

/// Speech-to-text that runs on the iPhone, using Apple's SpeechAnalyzer
/// (iOS 26 and later). Audio never leaves the phone.
///
/// While you talk it reports the phrase it is still working out through
/// `onPartial` (the whole phrase so far, replaced each time), and each phrase
/// once it is settled through `onFinal`.
@MainActor
final class Dictation {
    enum State: Equatable {
        case idle, preparing, listening, stopping
    }

    enum Problem: LocalizedError {
        case micDenied
        case unsupportedDevice
        case unsupportedLanguage(String)
        case noAudioFormat
        case noMicrophone

        var errorDescription: String? {
            switch self {
            case .micDenied:
                return "Microphone access is off. Turn it on in Settings > Apps > X4 Notes."
            case .unsupportedDevice:
                return "This iPhone can't run Apple's on-device speech-to-text."
            case .unsupportedLanguage(let id):
                return "On-device speech-to-text doesn't support this language yet (\(id))."
            case .noAudioFormat:
                return "The speech model isn't ready yet. Try again in a moment."
            case .noMicrophone:
                return "No microphone is available right now."
            }
        }
    }

    var onPartial: (String) -> Void = { _ in }
    var onFinal: (String) -> Void = { _ in }
    var onState: (State) -> Void = { _ in }
    var onProblem: (String) -> Void = { _ in }

    private(set) var state: State = .idle {
        didSet { onState(state) }
    }

    private let engine = AVAudioEngine()
    private var tapInstalled = false
    private var analyzer: SpeechAnalyzer?
    private var inputBuilder: AsyncStream<AnalyzerInput>.Continuation?
    private var resultsTask: Task<Void, Never>?
    private var observers: [NSObjectProtocol] = []

    // MARK: Start

    func start(locale preferred: Locale = .current) async {
        guard state == .idle else { return }
        state = .preparing
        do {
            guard await AVAudioApplication.requestRecordPermission() else {
                throw Problem.micDenied
            }
            guard SpeechTranscriber.isAvailable else {
                throw Problem.unsupportedDevice
            }
            guard let locale = await SpeechTranscriber.supportedLocale(equivalentTo: preferred) else {
                throw Problem.unsupportedLanguage(preferred.identifier)
            }

            // Volatile results are the "still working it out" text.
            let transcriber = SpeechTranscriber(locale: locale,
                                                transcriptionOptions: [],
                                                reportingOptions: [.volatileResults],
                                                attributeOptions: [])

            // The first run downloads the speech model for this language.
            if let request = try await AssetInventory.assetInstallationRequest(supporting: [transcriber]) {
                try await request.downloadAndInstall()
            }

            guard let format = await SpeechAnalyzer.bestAvailableAudioFormat(compatibleWith: [transcriber]) else {
                throw Problem.noAudioFormat
            }

            let analyzer = SpeechAnalyzer(modules: [transcriber])
            let (inputSequence, builder) = AsyncStream.makeStream(of: AnalyzerInput.self)
            self.analyzer = analyzer
            self.inputBuilder = builder

            resultsTask = Task { [weak self] in
                do {
                    for try await result in transcriber.results {
                        let text = String(result.text.characters)
                        if result.isFinal {
                            self?.onFinal(text)
                        } else {
                            self?.onPartial(text)
                        }
                    }
                } catch is CancellationError {
                    // Stopped on purpose.
                } catch {
                    self?.onProblem("Speech-to-text stopped: \(error.localizedDescription)")
                }
            }

            try startMicrophone(feeding: builder, in: format)
            try await analyzer.start(inputSequence: inputSequence)
            watchForAudioChanges()
            state = .listening
        } catch {
            await abandon()
            onProblem(error.localizedDescription)
        }
    }

    private func startMicrophone(feeding builder: AsyncStream<AnalyzerInput>.Continuation,
                                 in format: AVAudioFormat) throws {
        let session = AVAudioSession.sharedInstance()
        try session.setCategory(.record, mode: .measurement, options: .duckOthers)
        try session.setActive(true, options: .notifyOthersOnDeactivation)

        // A plugged-in USB or Lightning microphone becomes the input automatically.
        let input = engine.inputNode
        let micFormat = input.outputFormat(forBus: 0)
        guard micFormat.sampleRate > 0, micFormat.channelCount > 0,
              let converter = AVAudioConverter(from: micFormat, to: format) else {
            throw Problem.noMicrophone
        }
        // Give up a little quality in the first samples to avoid timing drift.
        converter.primeMethod = .none

        input.removeTap(onBus: 0)
        input.installTap(onBus: 0, bufferSize: 4096, format: micFormat,
                         block: Dictation.makeTap(converter: converter, format: format, builder: builder))
        tapInstalled = true
        engine.prepare()
        try engine.start()
    }

    // MARK: Stop

    /// Stops listening and waits for the last phrase to be finalized.
    func stop() async {
        guard state == .listening else { return }
        state = .stopping
        stopMicrophone()
        inputBuilder?.finish()
        inputBuilder = nil
        do {
            try await analyzer?.finalizeAndFinishThroughEndOfInput()
        } catch {
            await analyzer?.cancelAndFinishNow()
        }
        await resultsTask?.value
        resultsTask = nil
        analyzer = nil
        state = .idle
    }

    /// Tears everything down after a failed start.
    private func abandon() async {
        stopMicrophone()
        inputBuilder?.finish()
        inputBuilder = nil
        await analyzer?.cancelAndFinishNow()
        resultsTask?.cancel()
        resultsTask = nil
        analyzer = nil
        state = .idle
    }

    private func stopMicrophone() {
        for observer in observers {
            NotificationCenter.default.removeObserver(observer)
        }
        observers.removeAll()
        if tapInstalled {
            engine.inputNode.removeTap(onBus: 0)
            tapInstalled = false
        }
        if engine.isRunning {
            engine.stop()
        }
        try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
    }

    // MARK: Interruptions

    /// A phone call, or plugging a microphone in or out, stops the audio engine.
    /// Stop cleanly and say why, rather than sitting there deaf.
    private func watchForAudioChanges() {
        let center = NotificationCenter.default
        let names: [(Notification.Name, Any?)] = [
            (Notification.Name.AVAudioEngineConfigurationChange, engine),
            (AVAudioSession.interruptionNotification, nil),
        ]
        for (name, object) in names {
            let observer = center.addObserver(forName: name, object: object, queue: .main) { [weak self] _ in
                Task { @MainActor in
                    guard let self, self.state == .listening else { return }
                    await self.stop()
                    self.onProblem("Listening stopped because the microphone changed or a call came in. Tap the mic to carry on.")
                }
            }
            observers.append(observer)
        }
    }

    // MARK: Audio thread

    /// Builds the block that the audio engine calls with each chunk of microphone
    /// audio. It runs on an audio thread, so it is built outside the main actor
    /// and touches nothing but its own arguments.
    private nonisolated static func makeTap(converter: AVAudioConverter,
                                            format: AVAudioFormat,
                                            builder: AsyncStream<AnalyzerInput>.Continuation) -> AVAudioNodeTapBlock {
        return { buffer, _ in
            guard let converted = Dictation.convert(buffer, with: converter, to: format) else { return }
            builder.yield(AnalyzerInput(buffer: converted))
        }
    }

    /// Converts one microphone buffer to the format the speech model wants.
    private nonisolated static func convert(_ buffer: AVAudioPCMBuffer,
                                            with converter: AVAudioConverter,
                                            to format: AVAudioFormat) -> AVAudioPCMBuffer? {
        let ratio = format.sampleRate / buffer.format.sampleRate
        let capacity = AVAudioFrameCount((Double(buffer.frameLength) * ratio).rounded(.up)) + 32
        guard let output = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: capacity) else { return nil }

        let handedOver = HandedOver()
        var conversionError: NSError?
        let status = converter.convert(to: output, error: &conversionError) { _, inputStatus in
            if handedOver.done {
                inputStatus.pointee = .noDataNow
                return nil
            }
            handedOver.done = true
            inputStatus.pointee = .haveData
            return buffer
        }
        guard status != .error, conversionError == nil, output.frameLength > 0 else { return nil }
        return output
    }
}

/// Remembers that the converter has already been given its one buffer.
private final class HandedOver: @unchecked Sendable {
    var done = false
}
