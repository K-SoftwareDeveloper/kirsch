#include "diag/diagnostic.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace kirsch::diag {

const Label* Diagnostic::primary_label() const {
    const auto it = std::ranges::find_if(labels, &Label::primary);
    return it == labels.end() ? nullptr : &*it;
}

void Diagnostic::add_label(source::Span span, std::string label_message, bool is_primary) {
    labels.push_back({.span = span, .message = std::move(label_message), .primary = is_primary});
}

void Diagnostic::add_child(SubMessage::Kind kind, std::string text) {
    children.push_back({.kind = kind, .text = std::move(text)});
}

Diagnostic load_error_diagnostic(const source::LoadError& error) {
    const Code code = error.kind == source::LoadError::Kind::InvalidUtf8 ? Code::InvalidUtf8
                                                                         : Code::CannotReadFile;
    return Diagnostic::error(code, error.message);
}

void DiagnosticEngine::report(Diagnostic diagnostic) {
    switch (diagnostic.severity) {
        case Severity::Error:
            ++error_count_;
            break;
        case Severity::Warning:
            ++warning_count_;
            break;
    }
    diagnostics_.push_back(std::move(diagnostic));
}

} // namespace kirsch::diag
