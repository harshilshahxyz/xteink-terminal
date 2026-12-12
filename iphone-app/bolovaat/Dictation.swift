import AVFoundation
import os
import Speech

/// Speech-to-text that runs on the iPhone, using Apple's SpeechAnalyzer
/// (iOS 26 and later). Audio never leaves the phone.
///
/// Two engines can sit behind it: SpeechTranscriber, the newer and more
/// accurate model, where the phone supports it; otherwise DictationTranscriber,
/// the model behind keyboard dictation, which older phones can run.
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
                return "Microphone access is off. Turn it on in Settings > Apps > bolovaat."
            case .unsupportedDevice:
                #if targetEnvironment(simulator)
                return "The simulator has no speech-to-text. Run the app on your iPhone to use the mic."
                #else
                return "This iPhone can't run Apple's on-device speech-to-text."
                #endif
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
    /// How far the first-run download of the speech model has got, 0 to 1.
    /// nil when no download is running.
    var onDownload: (Double?) -> Void = { _ in }
    /// How loud the microphone is, a few values (0 to 1) for each chunk of
    /// audio, in time order. This is what the waveform draws.
    var onLevels: ([Float]) -> Void = { _ in }

    private(set) var state: State = .idle {
        didSet { onState(state) }
    }

    private let engine = AVAudioEngine()
    private var tapInstalled = false
    private var analyzer: SpeechAnalyzer?
    private var inputBuilder: AsyncStream<AnalyzerInput>.Continuation?
    private var resultsTask: Task<Void, Never>?
    private var observers: [NSObjectProtocol] = []
    /// Set from the audio thread once the microphone delivers anything other
    /// than pure silence.
    private var heard = OSAllocatedUnfairLock(initialState: false)
    private var silenceCheck: Task<Void, Never>?
    private var levelBuilder: AsyncStream<[Float]>.Continuation?
    /// Goes up on every start and every cancel. A start that finds it changed
    /// while it was waiting (say, on a slow model download) gives up quietly.
    private var attempt = 0

    // MARK: Start

    func start(locale preferred: Locale = .current) async {
        guard state == .idle else { return }
        attempt += 1
        let mine = attempt
        var ownsAudio = false
        state = .preparing
        do {
            guard await AVAudioApplication.requestRecordPermission() else {
                throw Problem.micDenied
            }
            guard attempt == mine else { return }
            // Pick the engine. Volatile results are the "still working it out" text.
            let module: any SpeechModule
            let listen: () -> Task<Void, Never>
            if SpeechTranscriber.isAvailable,
               let locale = await SpeechTranscriber.supportedLocale(equivalentTo: preferred) {
                let transcriber = SpeechTranscriber(locale: locale,
                                                    transcriptionOptions: [],
                                                    reportingOptions: [.volatileResults],
                                                    attributeOptions: [])
                module = transcriber
                listen = { [weak self] in
                    Task { @MainActor in
                        do {
                            for try await result in transcriber.results {
                                self?.deliver(String(result.text.characters), isFinal: result.isFinal)
                            }
                        } catch {
                            self?.resultsFailed(error)
                        }
                    }
                }
            } else if let locale = await DictationTranscriber.supportedLocale(equivalentTo: preferred) {
                let transcriber = DictationTranscriber(locale: locale,
                                                       contentHints: [],
                                                       transcriptionOptions: [],
                                                       reportingOptions: [.volatileResults],
                                                       attributeOptions: [])
                module = transcriber
                listen = { [weak self] in
                    Task { @MainActor in
                        do {
                            for try await result in transcriber.results {
                                self?.deliver(String(result.text.characters), isFinal: result.isFinal)
                            }
                        } catch {
                            self?.resultsFailed(error)
                        }
                    }
                }
            } else if SpeechTranscriber.isAvailable {
                throw Problem.unsupportedLanguage(preferred.identifier)
            } else {
                throw Problem.unsupportedDevice
            }

            guard attempt == mine else { return }
            // The first run downloads the speech model for this language.
            if let request = try await AssetInventory.assetInstallationRequest(supporting: [module]) {
                guard attempt == mine else { return }
                let progress = request.progress
                let ticker = Task { [weak self] in
                    while !Task.isCancelled && self?.attempt == mine {
                        self?.onDownload(progress.fractionCompleted)
                        try? await Task.sleep(nanoseconds: 300_000_000)
                    }
                }
                defer {
                    ticker.cancel()
                    if attempt == mine { onDownload(nil) }
                }
                try await request.downloadAndInstall()
            }

            guard attempt == mine else { return }
            guard let format = await SpeechAnalyzer.bestAvailableAudioFormat(compatibleWith: [module]) else {
                throw Problem.noAudioFormat
            }

            // The slow steps are done. Stop here if this start was cancelled meanwhile.
            guard attempt == mine else { return }

            let analyzer = SpeechAnalyzer(modules: [module])
            let (inputSequence, builder) = AsyncStream.makeStream(of: AnalyzerInput.self)
            ownsAudio = true
            self.analyzer = analyzer
            self.inputBuilder = builder
            resultsTask = listen()

            // Turning the audio session on can block for a moment, so it is
            // done off the main thread, then the start is checked again.
            try await Dictation.activateSession()
            guard attempt == mine else {
                await abandon()
                return
            }
            try startMicrophone(feeding: builder, in: format)
            try await analyzer.start(inputSequence: inputSequence)
            guard attempt == mine else {
                await abandon()
                return
            }
            watchForAudioChanges()
            state = .listening
            watchForSilence()
        } catch {
            if attempt != mine {
                if ownsAudio { await abandon() }
                return
            }
            state = .stopping
            await abandon()
            onProblem(error.localizedDescription)
        }
    }

    /// Gives up on a start that is still getting ready.
    func cancelStart() {
        guard state == .preparing else { return }
        attempt += 1
        // Once audio setup has started, the in-flight start must release its
        // resources before another session can claim the same engine.
        state = analyzer == nil ? .idle : .stopping
    }

    private func deliver(_ text: String, isFinal: Bool) {
        if isFinal {
            onFinal(text)
        } else {
            onPartial(text)
        }
    }

    private func resultsFailed(_ error: Error) {
        if error is CancellationError { return }     // stopped on purpose
        if state == .listening { Task { await self.stop() } }
        onProblem("Speech-to-text stopped: \(error.localizedDescription)")
    }

    private func startMicrophone(feeding builder: AsyncStream<AnalyzerInput>.Continuation,
                                 in format: AVAudioFormat) throws {
        // The audio session is already on (activateSession).
        // A plugged-in USB or Lightning microphone becomes the input automatically.
        let input = engine.inputNode
        let micFormat = input.outputFormat(forBus: 0)
        guard micFormat.sampleRate > 0, micFormat.channelCount > 0,
              let converter = AVAudioConverter(from: micFormat, to: format) else {
            throw Problem.noMicrophone
        }
        // Give up a little quality in the first samples to avoid timing drift.
        converter.primeMethod = .none

        let heard = OSAllocatedUnfairLock(initialState: false)
        self.heard = heard

        // Loudness comes off the audio thread through a stream and is handed
        // on from the main actor.
        let (levelStream, levelBuilder) = AsyncStream.makeStream(of: [Float].self)
        self.levelBuilder = levelBuilder
        Task { [weak self] in
            for await values in levelStream {
                self?.onLevels(values)
            }
        }

        input.removeTap(onBus: 0)
        input.installTap(onBus: 0, bufferSize: 4096, format: micFormat,
                         block: Dictation.makeTap(converter: converter, format: format,
                                                  builder: builder, heard: heard,
                                                  levels: levelBuilder))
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
        silenceCheck?.cancel()
        silenceCheck = nil
        levelBuilder?.finish()
        levelBuilder = nil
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
        Dictation.deactivateSession()
    }

    // MARK: Audio session

    // Turning the audio session on and off can block for a moment, which would
    // freeze the screen if done on the main thread. Both go through one queue
    // (audioSessionQueue, at the end of this file), so an "off" asked for first
    // always lands before the next "on".

    private nonisolated static func activateSession() async throws {
        try await withCheckedThrowingContinuation { (done: CheckedContinuation<Void, Error>) in
            audioSessionQueue.async {
                do {
                    let session = AVAudioSession.sharedInstance()
                    try session.setCategory(.record, mode: .measurement, options: .duckOthers)
                    try session.setActive(true, options: .notifyOthersOnDeactivation)
                    done.resume()
                } catch {
                    done.resume(throwing: error)
                }
            }
        }
    }

    private nonisolated static func deactivateSession() {
        audioSessionQueue.async {
            try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
        }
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

    /// Something else can hold the microphone and leave this app with pure
    /// silence: a call, or a Mac that is showing this iPhone's screen (Xcode's
    /// Device Hub does this). Say so, rather than look as if it is listening.
    private func watchForSilence() {
        silenceCheck?.cancel()
        let heard = self.heard
        silenceCheck = Task { [weak self] in
            try? await Task.sleep(nanoseconds: 4_000_000_000)
            guard !Task.isCancelled, let self, self.state == .listening else { return }
            let heardSomething = heard.withLock { $0 }
            if !heardSomething {
                self.onProblem("The microphone is sending silence, so something else is holding it: a call, or a Mac that is showing this iPhone's screen. Close that, then tap the mic again.")
            }
        }
    }

    // MARK: Audio thread

    /// Builds the block that the audio engine calls with each chunk of microphone
    /// audio. It runs on an audio thread, so it is built outside the main actor
    /// and touches nothing but its own arguments.
    private nonisolated static func makeTap(converter: AVAudioConverter,
                                            format: AVAudioFormat,
                                            builder: AsyncStream<AnalyzerInput>.Continuation,
                                            heard: OSAllocatedUnfairLock<Bool>,
                                            levels: AsyncStream<[Float]>.Continuation) -> AVAudioNodeTapBlock {
        return { buffer, _ in
            // About twenty loudness values a second, whatever size the chunks are.
            let seconds = Double(buffer.frameLength) / max(1, buffer.format.sampleRate)
            let pieces = max(1, Int((seconds * 20).rounded()))
            if let values = Dictation.loudness(of: buffer, pieces: pieces) {
                // A working microphone always has a little noise, even in a
                // quiet room. All zeros means something else is holding it.
                if values.contains(where: { $0 > 0 }) {
                    heard.withLock { $0 = true }
                }
                levels.yield(values)
            } else {
                heard.withLock { $0 = true }    // a sample format this can't inspect
            }
            guard let converted = Dictation.convert(buffer, with: converter, to: format) else { return }
            builder.yield(AnalyzerInput(buffer: converted))
        }
    }

    /// How loud one microphone buffer is: the buffer cut into `pieces` parts,
    /// each measured as RMS (0 to 1). nil for a sample format this can't read.
    private nonisolated static func loudness(of buffer: AVAudioPCMBuffer, pieces: Int) -> [Float]? {
        let frames = Int(buffer.frameLength)
        guard frames > 0 else { return [] }
        let size = max(1, frames / max(1, pieces))
        var values: [Float] = []
        var start = 0
        if let channels = buffer.floatChannelData {
            let samples = channels[0]
            while start < frames {
                let end = min(frames, start + size)
                var sum: Float = 0
                for index in start..<end {
                    let sample = samples[index]
                    sum += sample * sample
                }
                values.append((sum / Float(end - start)).squareRoot())
                start = end
            }
            return values
        }
        if let channels = buffer.int16ChannelData {
            let samples = channels[0]
            while start < frames {
                let end = min(frames, start + size)
                var sum: Float = 0
                for index in start..<end {
                    let sample = Float(samples[index]) / 32768
                    sum += sample * sample
                }
                values.append((sum / Float(end - start)).squareRoot())
                start = end
            }
            return values
        }
        return nil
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

/// The one queue the audio session is switched on and off from.
private let audioSessionQueue = DispatchQueue(label: "com.bolovaat.audio-session")
