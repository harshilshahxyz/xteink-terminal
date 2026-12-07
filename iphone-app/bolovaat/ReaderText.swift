import Foundation

/// Shapes text into what the reader can show.
///
/// The reader's fonts are ASCII. Newer X4 Pro Terminal firmware also draws
/// Western European accented letters (Latin-1) and says so in GET /status
/// ("accents": true); older firmware drops them. So accents are kept only when
/// the reader reports it can draw them, and folded to the plain letter
/// otherwise ("cafe" rather than "caf"). The note on the phone keeps its
/// original characters; only the copy that is sent gets shaped.
enum ReaderText {
    private static let swaps: [(String, String)] = [
        ("\u{2018}", "'"), ("\u{2019}", "'"),
        ("\u{201C}", "\""), ("\u{201D}", "\""),
        ("\u{2014}", "--"), ("\u{2013}", "-"),
        ("\u{2026}", "..."), ("\u{2022}", "*"),
        ("\u{00B0}", " deg"), ("\u{00A0}", " "),
    ]

    private static let posix = Locale(identifier: "en_US_POSIX")

    static func forReader(_ text: String, accents: Bool) -> String {
        var s = text.replacingOccurrences(of: "\r", with: "")
        s = s.replacingOccurrences(of: "\t", with: "    ")
        for (from, to) in swaps {
            s = s.replacingOccurrences(of: from, with: to)
        }
        // One code point per accented letter, which is how the reader stores them.
        s = s.precomposedStringWithCanonicalMapping

        var out = String.UnicodeScalarView()
        for character in s {
            let scalars = character.unicodeScalars
            if scalars.count == 1, let scalar = scalars.first, keeps(scalar, accents: accents) {
                out.append(scalar)
                continue
            }
            // Anything else: strip the accent and keep what is left if it is plain ASCII.
            let plain = String(character).folding(options: .diacriticInsensitive, locale: posix)
            for scalar in plain.unicodeScalars {
                if keeps(scalar, accents: false) {
                    out.append(scalar)
                }
            }
        }
        return String(out)
    }

    /// Newline, printable ASCII, and (when the reader draws accents) the
    /// Latin-1 letters plus the inverted marks.
    private static func keeps(_ scalar: Unicode.Scalar, accents: Bool) -> Bool {
        let value = scalar.value
        if value == 0x0A || (value >= 0x20 && value < 0x7F) {
            return true
        }
        return accents && (value == 0xA1 || value == 0xBF || (value >= 0xC0 && value <= 0xFF))
    }

    /// The reader keeps the last `maxCount` characters of a note, so only that
    /// tail is worth sending. Call this on text that `forReader` has shaped.
    static func tail(_ shaped: String, maxCount: Int) -> String {
        shaped.count <= maxCount ? shaped : String(shaped.suffix(maxCount))
    }
}
