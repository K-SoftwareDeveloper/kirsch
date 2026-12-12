#include "bindgen/bindgen.hpp"

#include "bindgen/vk_registry.hpp"
#include "i18n/i18n.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if KIRX_HAVE_LIBCLANG
#include "platform/platform.hpp"

#include <clang-c/Index.h>
#endif

namespace kirx::bindgen {

namespace {

using diag::Code;
using diag::Diagnostic;

Diagnostic failed(std::string message) {
    return Diagnostic::error(Code::BindgenFailed, std::move(message));
}

#if KIRX_HAVE_LIBCLANG

// 使う libclang の関数（dlopen して dlsym で引く）。関数の名前は libclang のもの。
// NOLINTBEGIN(cppcoreguidelines-macro-usage,bugprone-macro-parentheses,readability-identifier-naming)
#define KIRX_CLANG_FUNCTIONS(X)                                                                    \
    X(clang_createIndex)                                                                           \
    X(clang_disposeIndex)                                                                          \
    X(clang_parseTranslationUnit2)                                                                 \
    X(clang_disposeTranslationUnit)                                                                \
    X(clang_getTranslationUnitCursor)                                                              \
    X(clang_visitChildren)                                                                         \
    X(clang_getCursorKind)                                                                         \
    X(clang_getCursorSpelling)                                                                     \
    X(clang_getCString)                                                                            \
    X(clang_disposeString)                                                                         \
    X(clang_getCursorType)                                                                         \
    X(clang_getCanonicalType)                                                                      \
    X(clang_getTypeSpelling)                                                                       \
    X(clang_getTypedefName)                                                                        \
    X(clang_getPointeeType)                                                                        \
    X(clang_isConstQualifiedType)                                                                  \
    X(clang_getResultType)                                                                         \
    X(clang_getNumArgTypes)                                                                        \
    X(clang_getArgType)                                                                            \
    X(clang_isFunctionTypeVariadic)                                                                \
    X(clang_getTypeDeclaration)                                                                    \
    X(clang_getEnumConstantDeclValue)                                                              \
    X(clang_getArrayElementType)                                                                   \
    X(clang_getArraySize)                                                                          \
    X(clang_getTypedefDeclUnderlyingType)                                                          \
    X(clang_getCursorResultType)                                                                   \
    X(clang_Cursor_getNumArguments)                                                                \
    X(clang_Cursor_getArgument)                                                                    \
    X(clang_Cursor_isBitField)                                                                     \
    X(clang_Cursor_isAnonymous)                                                                    \
    X(clang_Cursor_isMacroFunctionLike)                                                            \
    X(clang_getCursorDefinition)                                                                   \
    X(clang_Cursor_isNull)                                                                         \
    X(clang_getCursorExtent)                                                                       \
    X(clang_Cursor_getTranslationUnit)                                                             \
    X(clang_tokenize)                                                                              \
    X(clang_getTokenSpelling)                                                                      \
    X(clang_getTokenKind)                                                                          \
    X(clang_disposeTokens)                                                                         \
    X(clang_getNumDiagnostics)                                                                     \
    X(clang_getDiagnostic)                                                                         \
    X(clang_getDiagnosticSeverity)                                                                 \
    X(clang_formatDiagnostic)                                                                      \
    X(clang_defaultDiagnosticDisplayOptions)                                                       \
    X(clang_disposeDiagnostic)                                                                     \
    X(clang_getCursorLocation)                                                                     \
    X(clang_Location_isInSystemHeader)                                                             \
    X(clang_getClangVersion)

// libclang を探す名前（KIRX_LIBCLANG のあと、この順に試す）。
#if defined(_WIN32)
// MSYS2 の mingw-w64-*-clang と、LLVM の公式のインストーラ
constexpr std::array kLibclangNames{
    "libclang.dll",
    "C:/Program Files/LLVM/bin/libclang.dll",
};
#elif defined(__APPLE__)
// Homebrew の llvm（Apple Silicon・Intel）と、Xcode のコマンドラインツール
constexpr std::array kLibclangNames{
    "libclang.dylib",
    "/opt/homebrew/opt/llvm/lib/libclang.dylib",
    "/usr/local/opt/llvm/lib/libclang.dylib",
    "/Library/Developer/CommandLineTools/usr/lib/libclang.dylib",
    "/Applications/Xcode.app/Contents/Developer/Toolchains/XcodeDefault.xctoolchain/usr/lib/"
    "libclang.dylib",
};
#else
constexpr std::array kLibclangNames{
    "libclang.so",      "libclang.so.1",    "libclang-21.so.1",
    "libclang-20.so.1", "libclang-19.so.1", "libclang-18.so.1",
};
#endif

// コンパイラ組み込みのヘッダの場所を clang に聞くコマンド（エラーの出力は捨てる）
#if defined(_WIN32)
constexpr const char* kResourceDirCommand = "clang -print-resource-dir 2>NUL";

// NOLINTNEXTLINE(bugprone-command-processor)
FILE* open_pipe(const char* command) {
    return _popen(command, "r");
}

void close_pipe(FILE* pipe) {
    _pclose(pipe);
}
#else
constexpr const char* kResourceDirCommand = "clang -print-resource-dir 2>/dev/null";

// NOLINTNEXTLINE(bugprone-command-processor)
FILE* open_pipe(const char* command) {
    return popen(command, "r");
}

void close_pipe(FILE* pipe) {
    pclose(pipe);
}
#endif

struct Clang {
    std::optional<platform::SharedLibrary> library;
#define KIRX_CLANG_MEMBER(name) decltype(&::name) name = nullptr;
    KIRX_CLANG_FUNCTIONS(KIRX_CLANG_MEMBER)
#undef KIRX_CLANG_MEMBER
    // NOLINTEND(cppcoreguidelines-macro-usage,bugprone-macro-parentheses,readability-identifier-naming)

    Clang() = default;
    Clang(const Clang&) = delete;
    Clang& operator=(const Clang&) = delete;
    Clang(Clang&&) = delete;
    Clang& operator=(Clang&&) = delete;

    ~Clang() = default;

    // libclang を読み込む。失敗したら理由を返す。
    std::optional<std::string> load() {
        std::vector<std::string> names;
        if (const char* path = std::getenv("KIRX_LIBCLANG"); path != nullptr && *path != '\0') {
            names.emplace_back(path);
        }
        for (const char* name : kLibclangNames) {
            names.emplace_back(name);
        }
        for (const std::string& name : names) {
            library = platform::SharedLibrary::open(name);
            if (library) {
                break;
            }
        }
        if (!library) {
            return i18n::tr("libclang が見つからない（環境変数 KIRX_LIBCLANG で場所を指定できる）");
        }
// NOLINTBEGIN(bugprone-macro-parentheses)
#define KIRX_CLANG_LOAD(name)                                                                      \
    name = reinterpret_cast<decltype(&::name)>(library->symbol(#name));                            \
    if (name == nullptr) {                                                                         \
        return i18n::format("libclang に関数 {} がない（古い libclang かもしれない）", #name);     \
    }
        KIRX_CLANG_FUNCTIONS(KIRX_CLANG_LOAD)
#undef KIRX_CLANG_LOAD
        // NOLINTEND(bugprone-macro-parentheses)
        return std::nullopt;
    }

    // コンパイラ組み込みのヘッダ（stddef.h など）のあるディレクトリ。`clang -print-resource-dir`
    // で、なければ libclang の場所（<lib>/clang/<版>）から探す。見つからなければ空。
    std::string resource_dir() const {
        const auto valid = [](const std::string& dir) {
            std::error_code ec;
            return !dir.empty() && std::filesystem::is_regular_file(
                                       std::filesystem::path{dir} / "include" / "stddef.h", ec);
        };
        // 決まったコマンドだけを走らせる（利用者の入力は渡さない）
        // NOLINTNEXTLINE(bugprone-command-processor)
        if (FILE* pipe = open_pipe(kResourceDirCommand); pipe != nullptr) {
            std::array<char, 512> buffer{};
            std::string dir;
            while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
                dir += buffer.data();
            }
            close_pipe(pipe);
            while (!dir.empty() && (dir.back() == '\n' || dir.back() == '\r')) {
                dir.pop_back();
            }
            if (valid(dir)) {
                return dir;
            }
        }
        if (const std::optional<std::filesystem::path> library_path =
                library->path("clang_createIndex")) {
            // "clang version 23.1.5 ..." の 23
            const std::string version = str(clang_getClangVersion());
            const std::size_t at = version.find("version ");
            if (at != std::string::npos) {
                const std::string major =
                    version.substr(at + 8, version.find('.', at + 8) - (at + 8));
                // Ubuntu の /usr/lib/x86_64-linux-gnu/libclang-19.so.1 のようなシンボリック
                // リンクは、実体（/usr/lib/llvm-19/lib）から探す
                std::error_code ec;
                const std::filesystem::path& file = *library_path;
                const std::filesystem::path real = std::filesystem::canonical(file, ec);
                for (const std::filesystem::path& lib : {file, ec ? file : real}) {
                    // Windows の libclang.dll は <prefix>/bin にあり、ヘッダは <prefix>/lib/clang
                    for (const std::filesystem::path& base :
                         {lib.parent_path(), lib.parent_path().parent_path() / "lib"}) {
                        const std::string dir = (base / "clang" / major).string();
                        if (valid(dir)) {
                            return dir;
                        }
                    }
                }
            }
        }
        return {};
    }

    std::string str(CXString s) const {
        const char* c = clang_getCString(s);
        std::string out = c != nullptr ? c : "";
        clang_disposeString(s);
        return out;
    }
};

// kirx の予約語（フィールドの名前にできない）。
bool is_keyword(std::string_view name) {
    static constexpr std::array<std::string_view, 50> kKeywords{
        "auto",      "break",  "case",      "class",  "const",  "continue", "default", "defer",
        "else",      "enum",   "escaping",  "extern", "false",  "fn",       "for",     "if",
        "import",    "in",     "interface", "match",  "null",   "override", "panic",   "private",
        "protected", "public", "ref",       "return", "self",   "shared",   "static",  "struct",
        "super",     "this",   "true",      "unique", "unsafe", "virtual",  "weak",    "while",
        "void",      "bool",   "int",       "string", "char",   "float",    "double",  "operator",
        "cpp",       "uint",
    };
    return std::ranges::find(kKeywords, name) != kKeywords.end();
}

bool starts_with_ci(std::string_view s, std::string_view prefix) {
    if (s.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(s.at(i))) !=
            std::tolower(static_cast<unsigned char>(prefix.at(i)))) {
            return false;
        }
    }
    return true;
}

class Generator {
public:
    Generator(Clang& clang, const Options& options, const VkRegistry* vk)
        : clang_(clang), options_(options), vk_(vk) {}

    std::expected<std::string, Diagnostic> run() {
        const std::string source = options_.header.starts_with('<')
                                       ? std::format("#include {}\n", options_.header)
                                       : std::format("#include \"{}\"\n", options_.header);
        std::vector<std::string> args{"-x", "c", "-std=c11"};
        if (std::ranges::find(options_.clang_args, "-resource-dir") == options_.clang_args.end()) {
            if (const std::string dir = clang_.resource_dir(); !dir.empty()) {
                args.emplace_back("-resource-dir");
                args.push_back(dir);
            }
        }
        args.insert(args.end(), options_.clang_args.begin(), options_.clang_args.end());
        std::vector<const char*> argv;
        argv.reserve(args.size());
        for (const std::string& a : args) {
            argv.push_back(a.c_str());
        }
        CXUnsavedFile unsaved{
            .Filename = "kirx_bindgen.c",
            .Contents = source.c_str(),
            .Length = static_cast<unsigned long>(source.size()),
        };
        CXIndex index = clang_.clang_createIndex(0, 0);
        CXTranslationUnit tu = nullptr;
        const CXErrorCode code = clang_.clang_parseTranslationUnit2(
            index, "kirx_bindgen.c", argv.data(), static_cast<int>(argv.size()), &unsaved, 1,
            CXTranslationUnit_DetailedPreprocessingRecord | CXTranslationUnit_SkipFunctionBodies,
            &tu);
        if (code != CXError_Success || tu == nullptr) {
            clang_.clang_disposeIndex(index);
            return std::unexpected{failed(i18n::format("{} を読めない（libclang の誤り {}）",
                                                       options_.header, static_cast<int>(code)))};
        }
        std::string errors;
        for (unsigned i = 0; i < clang_.clang_getNumDiagnostics(tu); ++i) {
            CXDiagnostic d = clang_.clang_getDiagnostic(tu, i);
            if (clang_.clang_getDiagnosticSeverity(d) >= CXDiagnostic_Error) {
                errors += clang_.str(clang_.clang_formatDiagnostic(
                    d, clang_.clang_defaultDiagnosticDisplayOptions()));
                errors += '\n';
            }
            clang_.clang_disposeDiagnostic(d);
        }
        if (!errors.empty()) {
            clang_.clang_disposeTranslationUnit(tu);
            clang_.clang_disposeIndex(index);
            return std::unexpected{
                failed(i18n::format("{} を読めない", options_.header))
                    .note(errors)
                    .help(i18n::tr("インクルードパスは `--clang-arg -I<ディレクトリ>` で足す"))};
        }
        collect(clang_.clang_getTranslationUnitCursor(tu));
        std::string out = emit();
        clang_.clang_disposeTranslationUnit(tu);
        clang_.clang_disposeIndex(index);
        return out;
    }

private:
    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    Clang& clang_;
    const Options& options_;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)
    // --vk-xml で読んだ Vulkan の仕様（なければ nullptr）
    const VkRegistry* vk_;

    // 書き出した関数（vk.xml からラッパーを作るのに使う）
    struct Param {
        std::string type;
        std::string name;
        // デフォルト引数（なければ空）
        std::string default_value;
    };

    struct Emitted {
        std::string name;
        std::string ret;
        // C の戻り値の型の名前（`VkResult` など）
        std::string c_ret;
        std::vector<Param> params;
    };

    std::vector<Emitted> emitted_;

    struct Constant {
        std::string name;
        std::string type;
    };

    std::vector<CXCursor> functions_;
    std::set<std::string> function_names_;
    std::vector<Constant> constants_;
    std::vector<CXCursor> allowed_constants_;
    std::set<std::string> constant_names_;
    // 正規の型の綴り → typedef の名前（名前のない struct / enum に名前を付ける）
    std::map<std::string, std::string> typedef_names_;
    // 宣言の順に並べた struct / union と enum（正規の型の綴りで重なりを除く）
    std::vector<CXCursor> records_;
    std::set<std::string> record_keys_;
    std::vector<CXCursor> enums_;
    std::set<std::string> enum_keys_;
    // 書き出す struct / enum（正規の型の綴り）
    std::set<std::string> used_records_;
    std::set<std::string> used_enums_;
    std::vector<std::string> record_order_;
    std::vector<std::string> enum_order_;
    std::map<std::string, CXCursor> record_by_key_;
    std::map<std::string, CXCursor> enum_by_key_;
    // enum の名前 → 正規の型の綴り
    std::map<std::string, std::string> enum_key_by_name_;

    // 書き出す名前なら true。--prefix がなければ、システムのヘッダにない宣言すべて。
    [[nodiscard]] bool wanted(std::string_view name, CXCursor c) const {
        if (options_.prefixes.empty()) {
            return clang_.clang_Location_isInSystemHeader(clang_.clang_getCursorLocation(c)) == 0;
        }
        return std::ranges::any_of(options_.prefixes,
                                   [&](const std::string& p) { return starts_with_ci(name, p); });
    }

    [[nodiscard]] bool explicitly_allowed(std::string_view name) const {
        return std::ranges::find(options_.allow, name) != options_.allow.end();
    }

    std::string spelling(CXCursor c) { return clang_.str(clang_.clang_getCursorSpelling(c)); }

    std::string type_key(CXType t) {
        return clang_.str(clang_.clang_getTypeSpelling(clang_.clang_getCanonicalType(t)));
    }

    // トップレベルの宣言を集める。
    void collect(CXCursor root) {
        std::function<void(CXCursor)> visit = [&](CXCursor c) {
            switch (clang_.clang_getCursorKind(c)) {
                case CXCursor_FunctionDecl: {
                    const std::string name = spelling(c);
                    const bool allowed =
                        options_.allow.empty() || explicitly_allowed(name);
                    if (wanted(name, c) && allowed && function_names_.insert(name).second) {
                        functions_.push_back(c);
                    }
                    break;
                }
                case CXCursor_MacroDefinition:
                    if (!clang_.clang_Cursor_isMacroFunctionLike(c)) {
                        macro(c);
                    }
                    break;
                case CXCursor_VarDecl: {
                    const std::string name = spelling(c);
                    const CXType type = clang_.clang_getCursorType(c);
                    if (explicitly_allowed(name) && wanted(name, c) &&
                        clang_.clang_isConstQualifiedType(type) != 0) {
                        allowed_constants_.push_back(c);
                    }
                    break;
                }
                case CXCursor_TypedefDecl: {
                    const CXType under = clang_.clang_getTypedefDeclUnderlyingType(c);
                    const std::string key = type_key(under);
                    typedef_names_.emplace(key, spelling(c));
                    break;
                }
                case CXCursor_StructDecl:
                case CXCursor_UnionDecl: {
                    const std::string key = type_key(clang_.clang_getCursorType(c));
                    if (record_keys_.insert(key).second) {
                        records_.push_back(c);
                    }
                    break;
                }
                case CXCursor_EnumDecl: {
                    const std::string key = type_key(clang_.clang_getCursorType(c));
                    if (enum_keys_.insert(key).second) {
                        enums_.push_back(c);
                    }
                    break;
                }
                default:
                    break;
            }
        };
        visit_children(root, visit);
        for (const CXCursor c : records_) {
            record_by_key_.emplace(type_key(clang_.clang_getCursorType(c)), c);
        }
        for (const CXCursor c : enums_) {
            const std::string key = type_key(clang_.clang_getCursorType(c));
            enum_by_key_.emplace(key, c);
            if (const std::optional<std::string> name = decl_name(c)) {
                enum_key_by_name_.emplace(*name, key);
            }
        }
    }

    void visit_children(CXCursor parent, std::function<void(CXCursor)>& visit) const {
        clang_.clang_visitChildren(
            parent,
            [](CXCursor c, CXCursor /*parent*/, CXClientData data) {
                (*static_cast<std::function<void(CXCursor)>*>(data))(c);
                return CXChildVisit_Continue;
            },
            &visit);
    }

    // 値の書かれたマクロ（`#define GLFW_KEY_ESCAPE 256`、`#define NAME "x"`）を定数にする。
    void macro(CXCursor c) {
        const std::string name = spelling(c);
        if (!wanted(name, c) || name.starts_with("__")) {
            return;
        }
        CXTranslationUnit tu = clang_.clang_Cursor_getTranslationUnit(c);
        CXToken* tokens = nullptr;
        unsigned count = 0;
        clang_.clang_tokenize(tu, clang_.clang_getCursorExtent(c), &tokens, &count);
        std::vector<std::string> text;
        for (unsigned i = 1; i < count; ++i) { // 最初はマクロの名前
            text.push_back(clang_.str(clang_.clang_getTokenSpelling(tu, tokens[i])));
        }
        clang_.clang_disposeTokens(tu, tokens, count);
        // `(...)` を外す
        if (text.size() >= 3 && text.front() == "(" && text.back() == ")") {
            text = std::vector<std::string>(text.begin() + 1, text.end() - 1);
        }
        bool negative = false;
        if (text.size() == 2 && text.front() == "-") {
            negative = true;
            text.erase(text.begin());
        }
        if (text.size() == 2 && text.front() == "~") {
            // `~0U`（符号なしのすべてのビットが 1）
            const std::string& literal = text.back();
            if (literal == "0U" || literal == "0u") {
                text = {"0xFFFFFFFFU"};
            } else if (literal == "0ULL" || literal == "0ull" || literal == "0UL") {
                text = {"0xFFFFFFFFFFFFFFFFULL"};
            }
        }
        if (text.size() != 1) {
            return;
        }
        const std::optional<std::string> type = literal_type(text.front(), negative);
        if (type && constant_names_.insert(name).second) {
            constants_.push_back({.name = name, .type = *type});
        }
    }

    // リテラルの綴りから kirx の型を決める。読めなければ nullopt。
    static std::optional<std::string> literal_type(std::string_view s, bool negative) {
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
            return negative ? std::nullopt : std::optional<std::string>{"string"};
        }
        if (s.empty() || (std::isdigit(static_cast<unsigned char>(s.front())) == 0)) {
            return std::nullopt;
        }
        const bool hex = s.starts_with("0x") || s.starts_with("0X");
        std::string_view body = s;
        std::string suffix;
        while (!body.empty() && std::string_view{"uUlLfF"}.contains(body.back()) &&
               (!hex || (body.back() != 'f' && body.back() != 'F'))) {
            suffix.insert(suffix.begin(), static_cast<char>(std::tolower(body.back())));
            body.remove_suffix(1);
        }
        if (!hex && (body.contains('.') || body.contains('e') || body.contains('E'))) {
            return suffix == "f" ? "f32" : "f64";
        }
        std::uint64_t value = 0;
        int base = 10;
        if (hex) {
            base = 16;
        } else if (body.size() > 1 && body.front() == '0') {
            base = 8;
        }
        const std::string_view digits = hex ? body.substr(2) : body;
        const auto [ptr, ec] =
            std::from_chars(digits.data(), digits.data() + digits.size(), value, base);
        if (ec != std::errc{} || ptr != digits.data() + digits.size()) {
            return std::nullopt;
        }
        const bool is_unsigned = suffix.contains('u');
        const bool is_long = suffix.contains('l');
        if (is_unsigned) {
            return !is_long && value <= std::numeric_limits<std::uint32_t>::max() ? "u32" : "u64";
        }
        if (is_long) {
            return "i64";
        }
        const std::uint64_t limit =
            negative ? std::uint64_t{1} << 31U
                     : static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max());
        return value <= limit ? "i32" : "i64";
    }

    // 名前のない struct / enum には、typedef の名前を使う。
    std::optional<std::string> decl_name(CXCursor decl) {
        std::string name = spelling(decl);
        if (!name.empty() && clang_.clang_Cursor_isAnonymous(decl) == 0 &&
            !name.contains("(unnamed") && !name.contains("(anonymous")) {
            return name;
        }
        const auto it = typedef_names_.find(type_key(clang_.clang_getCursorType(decl)));
        if (it != typedef_names_.end()) {
            return it->second;
        }
        return std::nullopt;
    }

    // enum を整数のどの型にするか（負の値がなければ u32、あれば i32）。
    std::string_view enum_type(CXCursor decl) {
        bool negative = false;
        std::function<void(CXCursor)> visit = [&](CXCursor c) {
            if (clang_.clang_getCursorKind(c) == CXCursor_EnumConstantDecl &&
                clang_.clang_getEnumConstantDeclValue(c) < 0) {
                negative = true;
            }
        };
        visit_children(decl, visit);
        return negative ? "i32" : "u32";
    }

    struct TypeContext {
        // 関数の引数か戻り値（`const char*` を string にする）
        bool boundary = false;
    };

    // C の型を kirx の型にする。書き出せなければ nullopt。使う struct / enum は書き出す
    // ものに加える。
    std::optional<std::string> map(CXType t, TypeContext ctx) {
        if (t.kind == CXType_Typedef) {
            const std::string name = clang_.str(clang_.clang_getTypedefName(t));
            // Vulkan の `VkQueueFlags` は整数の別名で、値は enum `VkQueueFlagBits` にある
            if (const std::size_t at = name.rfind("Flags"); at != std::string::npos) {
                std::string bits = name;
                bits.replace(at, 5, "FlagBits");
                if (const auto it = enum_key_by_name_.find(bits);
                    it != enum_key_by_name_.end() && used_enums_.insert(it->second).second) {
                    enum_order_.push_back(it->second);
                }
            }
            if (name == "size_t") {
                return "usize";
            }
            if (name == "ssize_t" || name == "ptrdiff_t" || name == "intptr_t") {
                return "isize";
            }
        }
        const CXType c = clang_.clang_getCanonicalType(t);
        switch (c.kind) {
            case CXType_Void:
                return "void";
            case CXType_Bool:
                return "bool";
            case CXType_Char_S:
            case CXType_Char_U:
            case CXType_UChar:
                return "u8";
            case CXType_SChar:
                return "i8";
            case CXType_Short:
                return "i16";
            case CXType_UShort:
                return "u16";
            case CXType_Int:
                return "i32";
            case CXType_UInt:
                return "u32";
            case CXType_Long:
            case CXType_LongLong:
                return "i64";
            case CXType_ULong:
            case CXType_ULongLong:
                return "u64";
            case CXType_Float:
                return "f32";
            case CXType_Double:
                return "f64";
            case CXType_Pointer: {
                const CXType pointee = clang_.clang_getPointeeType(c);
                const CXType canon = clang_.clang_getCanonicalType(pointee);
                if (canon.kind == CXType_FunctionProto || canon.kind == CXType_FunctionNoProto) {
                    return function_pointer(canon);
                }
                const bool is_const = clang_.clang_isConstQualifiedType(pointee) != 0;
                if (ctx.boundary && is_const &&
                    (canon.kind == CXType_Char_S || canon.kind == CXType_Char_U)) {
                    return "string";
                }
                std::optional<std::string> inner = map(pointee, {});
                if (!inner) {
                    inner = "void"; // 書き出せない型を指すポインタは *void にする
                }
                return std::format("*{}{}", is_const ? "const " : "", *inner);
            }
            case CXType_Record: {
                const CXCursor decl = clang_.clang_getTypeDeclaration(c);
                std::optional<std::string> name = decl_name(decl);
                if (!name) {
                    return std::nullopt;
                }
                // const の付いた型でも同じ struct として扱う（宣言の型で照合する）
                use_record(type_key(clang_.clang_getCursorType(decl)));
                return name;
            }
            case CXType_Enum: {
                const CXCursor decl = clang_.clang_getTypeDeclaration(c);
                const std::string key = type_key(clang_.clang_getCursorType(decl));
                if (used_enums_.insert(key).second) {
                    enum_order_.push_back(key);
                }
                return std::string{enum_type(decl)};
            }
            case CXType_ConstantArray: {
                const std::optional<std::string> element =
                    map(clang_.clang_getArrayElementType(c), {});
                if (!element || ctx.boundary) {
                    return std::nullopt;
                }
                return std::format("{}[{}]", *element, clang_.clang_getArraySize(c));
            }
            default:
                return std::nullopt;
        }
    }

    // 関数ポインタの型 `extern fn(...) -> R`。
    std::optional<std::string> function_pointer(CXType fn) {
        if (fn.kind != CXType_FunctionProto || clang_.clang_isFunctionTypeVariadic(fn) != 0) {
            return std::nullopt;
        }
        std::string params;
        const int n = clang_.clang_getNumArgTypes(fn);
        for (int i = 0; i < n; ++i) {
            const std::optional<std::string> p =
                map(clang_.clang_getArgType(fn, static_cast<unsigned>(i)), {});
            if (!p || *p == "void") {
                return std::nullopt;
            }
            params += params.empty() ? "" : ", ";
            params += *p;
        }
        const std::optional<std::string> ret = map(clang_.clang_getResultType(fn), {});
        if (!ret) {
            return std::nullopt;
        }
        return *ret == "void" ? std::format("extern fn({})", params)
                              : std::format("extern fn({}) -> {}", params, *ret);
    }

    void use_record(const std::string& key) {
        if (used_records_.insert(key).second) {
            record_order_.push_back(key);
        }
    }

    // struct / union の宣言（中身の見えないものはフィールドなし）。
    std::string record(CXCursor decl) {
        const std::string name = decl_name(decl).value_or("");
        const CXCursor def = clang_.clang_getCursorDefinition(decl);
        std::string fields;
        std::string skipped;
        if (clang_.clang_Cursor_isNull(def) == 0) {
            std::function<void(CXCursor)> visit = [&](CXCursor c) {
                if (clang_.clang_getCursorKind(c) != CXCursor_FieldDecl) {
                    return;
                }
                const std::string field = spelling(c);
                if (field.empty() || is_keyword(field)) {
                    skipped +=
                        std::format("        // {}: the name cannot be used in kirx\n", field);
                    return;
                }
                if (clang_.clang_Cursor_isBitField(c) != 0) {
                    skipped += std::format("        // {}: bit field\n", field);
                    return;
                }
                const std::optional<std::string> type = map(clang_.clang_getCursorType(c), {});
                if (!type) {
                    skipped += std::format("        // {}: the type cannot be expressed\n", field);
                    return;
                }
                const std::string value = member_value(name, field, clang_.clang_getCursorType(c));
                if (!value.empty()) {
                    fields += std::format("        {} {} = {};\n", *type, field, value);
                } else {
                    fields += std::format("        {} {};\n", *type, field);
                }
            };
            visit_children(def, visit);
        }
        if (fields.empty() && skipped.empty()) {
            return std::format("    public struct {} {{}}\n", name);
        }
        return std::format("    public struct {} {{\n{}{}    }}\n", name, fields, skipped);
    }

    // vk.xml にある struct のメンバの決まった値（`sType` の `VK_STRUCTURE_TYPE_...`）。その値が
    // メンバの型の enum になければ（ヘッダが古いなど）空。
    std::string member_value(std::string_view record, std::string_view field, CXType type) {
        if (vk_ == nullptr) {
            return {};
        }
        const std::string_view value = vk_->member_value(record, field);
        if (value.empty()) {
            return {};
        }
        const CXType canon = clang_.clang_getCanonicalType(type);
        if (canon.kind != CXType_Enum) {
            return {};
        }
        bool found = false;
        std::function<void(CXCursor)> visit = [&](CXCursor c) {
            if (clang_.clang_getCursorKind(c) == CXCursor_EnumConstantDecl &&
                spelling(c) == value) {
                found = true;
            }
        };
        visit_children(clang_.clang_getTypeDeclaration(canon), visit);
        return found ? std::string{value} : std::string{};
    }

    // 関数の宣言。書き出せなければ、理由のコメント。
    std::string function(CXCursor c) {
        const std::string name = spelling(c);
        const CXType type = clang_.clang_getCursorType(c);
        if (clang_.clang_isFunctionTypeVariadic(type) != 0) {
            return std::format("    // {}: variadic function\n", name);
        }
        const CXType result_type = clang_.clang_getCursorResultType(c);
        const std::optional<std::string> ret = map(result_type, {.boundary = true});
        if (!ret) {
            return std::format("    // {}: the return type cannot be expressed\n", name);
        }
        Emitted fn{
            .name = name,
            .ret = *ret,
            .c_ret = clang_.str(clang_.clang_getTypeSpelling(result_type)),
            .params = {},
        };
        const int n = clang_.clang_Cursor_getNumArguments(c);
        for (int i = 0; i < n; ++i) {
            const CXCursor arg = clang_.clang_Cursor_getArgument(c, static_cast<unsigned>(i));
            const std::optional<std::string> t =
                map(clang_.clang_getCursorType(arg), {.boundary = true});
            if (!t) {
                return std::format("    // {}: a parameter type cannot be expressed\n", name);
            }
            std::string arg_name = spelling(arg);
            if (arg_name.empty() || is_keyword(arg_name)) {
                arg_name = std::format("arg{}", i);
            }
            fn.params.push_back({.type = *t, .name = arg_name, .default_value = {}});
        }
        const VkCommand* cmd = vk_ != nullptr ? vk_->command(name) : nullptr;
        if (cmd != nullptr && cmd->params.size() == fn.params.size()) {
            std::vector<bool> optional;
            optional.reserve(cmd->params.size());
            for (std::size_t i = 0; i < cmd->params.size(); ++i) {
                optional.push_back(defaultable(cmd->params.at(i), fn.params.at(i)));
            }
            add_defaults(fn.params, optional);
        }
        std::string out = std::format("    public {} {}({});\n", fn.ret, name, join(fn.params));
        emitted_.push_back(std::move(fn));
        return out;
    }

    static std::string join(const std::vector<Param>& params) {
        std::string out;
        for (const Param& p : params) {
            out += out.empty() ? "" : ", ";
            out += std::format("{} {}", p.type, p.name);
            if (!p.default_value.empty()) {
                out += " = " + p.default_value;
            }
        }
        return out;
    }

    static bool is_integer(std::string_view type) {
        static constexpr std::array<std::string_view, 10> kIntegers{
            "u8", "i8", "u16", "i16", "u32", "i32", "u64", "i64", "usize", "isize",
        };
        return std::ranges::find(kIntegers, type) != kIntegers.end();
    }

    // デフォルト引数を付けてよい省略できる引数か。ハンドル（`VkFence` など。kirx ではポインタ）
    // は付けない（`vkDestroyFence(device)` のように、片付けるものを書き忘れられないように）。
    static bool defaultable(const VkParam& xml, const Param& param) {
        return xml.optional && (xml.pointers > 0 || !param.type.starts_with('*'));
    }

    // 末尾から続く省略できる引数に、デフォルト引数を付ける（ポインタは null、整数は 0）。
    // kirx のデフォルト引数は末尾にしか書けないので、付けられない引数があればそこで止める。
    static void add_defaults(std::vector<Param>& params, const std::vector<bool>& optional) {
        for (std::size_t i = params.size(); i-- > 0;) {
            Param& p = params.at(i);
            if (!optional.at(i)) {
                break;
            }
            if (p.type.starts_with('*')) {
                p.default_value = "null";
            } else if (is_integer(p.type)) {
                p.default_value = "0";
            } else {
                break;
            }
        }
    }

    // 要素の型の 0 の値（List を埋めるのに使う）。書けなければ空。
    static std::string zero_value(std::string_view type) {
        if (type.starts_with('*')) {
            return "null";
        }
        if (is_integer(type)) {
            return "0";
        }
        if (type == "f32" || type == "f64") {
            return "0.0";
        }
        if (type == "bool") {
            return "false";
        }
        if (type == "void" || type == "string" || type.contains('[') || type.contains(' ')) {
            return {};
        }
        return std::format("{}{{}}", type); // struct（sType の決まった値も入る）
    }

    // vk.xml の配列の長さ（len）を使って、List を受け取る・返すラッパー関数を作る。
    std::string vk_wrappers() {
        std::string out;
        std::set<std::string> names = function_names_;
        for (const Emitted& fn : emitted_) {
            const VkCommand* cmd = vk_->command(fn.name);
            if (cmd == nullptr || cmd->params.size() != fn.params.size()) {
                continue;
            }
            const std::string wrapper = fn.name + "List";
            if (names.contains(wrapper)) {
                continue;
            }
            std::string text = enumerate_wrapper(fn, *cmd, wrapper);
            if (text.empty()) {
                text = array_wrapper(fn, *cmd, wrapper);
            }
            if (!text.empty()) {
                names.insert(wrapper);
                out += "\n" + text;
            }
        }
        return out;
    }

    // 要素の数を受け取る引数と、要素を書き込む配列で終わる関数（`vkEnumeratePhysicalDevices(
    // instance, &count, devices)`）を、2 回呼んで List を返す関数にする。
    static std::string enumerate_wrapper(const Emitted& fn, const VkCommand& cmd,
                                         const std::string& wrapper) {
        const std::size_t n = fn.params.size();
        if (n < 2) {
            return {};
        }
        const VkParam& xml_count = cmd.params.at(n - 2);
        const VkParam& xml_array = cmd.params.at(n - 1);
        const Param& count = fn.params.at(n - 2);
        const Param& array = fn.params.at(n - 1);
        if (xml_array.len != xml_count.name || xml_array.pointers != 1 || xml_array.is_const ||
            xml_count.pointers != 1 || (count.type != "*u32" && count.type != "*usize") ||
            !array.type.starts_with('*') || array.type.starts_with("*const ")) {
            return {};
        }
        const bool vk_result = fn.c_ret == "VkResult";
        if (!vk_result && fn.ret != "void") {
            return {};
        }
        const std::string element = array.type.substr(1);
        const std::string zero = zero_value(element);
        if (zero.empty()) {
            return {};
        }
        const std::string count_type = count.type.substr(1);
        std::vector<Param> params(fn.params.begin(), fn.params.end() - 2);
        std::vector<bool> optional;
        for (std::size_t i = 0; i + 2 < n; ++i) {
            optional.push_back(defaultable(cmd.params.at(i), fn.params.at(i)));
            params.at(i).default_value.clear();
        }
        add_defaults(params, optional);
        std::string args;
        for (const Param& p : params) {
            args += p.name + ", ";
        }
        std::string body;
        const std::string fill =
            std::format("{0}List<{1}> item_list = [];\n"
                        "{0}for ({2} item_index = 0; item_index < item_count; item_index++) {{\n"
                        "{0}    item_list.push({3});\n"
                        "{0}}}\n",
                        vk_result ? "        " : "    ", element, count_type, zero);
        if (vk_result) {
            body = std::format("    while (true) {{\n"
                               "        {0} item_count = 0;\n"
                               "        i32 vk_result = {1}({2}&item_count, null);\n"
                               "        if (vk_result != VK_SUCCESS) {{\n"
                               "            return Err(vk_result);\n"
                               "        }}\n"
                               "{3}"
                               "        vk_result = {1}({2}&item_count, item_list.as_mut_ptr());\n"
                               "        if (vk_result == VK_SUCCESS) {{\n"
                               "            while (item_list.len > int(item_count)) {{\n"
                               "                item_list.pop();\n"
                               "            }}\n"
                               "            return Ok(item_list);\n"
                               "        }}\n"
                               "        if (vk_result != VK_INCOMPLETE) {{\n"
                               "            return Err(vk_result);\n"
                               "        }}\n"
                               "    }}\n",
                               count_type, fn.name, args, fill);
            return std::format(
                "/// Calls `{0}` to get the count and then all the elements (calls it again on\n"
                "/// VK_INCOMPLETE). Err is the VkResult.\n"
                "public unsafe Result<List<{1}>, i32> {2}({3}) {{\n{4}}}\n",
                fn.name, element, wrapper, join(params), body);
        }
        body = std::format("    {0} item_count = 0;\n"
                           "    {1}({2}&item_count, null);\n"
                           "{3}"
                           "    {1}({2}&item_count, item_list.as_mut_ptr());\n"
                           "    while (item_list.len > int(item_count)) {{\n"
                           "        item_list.pop();\n"
                           "    }}\n"
                           "    return item_list;\n",
                           count_type, fn.name, args, fill);
        return std::format("/// Calls `{0}` to get the count and then all the elements.\n"
                           "public unsafe List<{1}> {2}({3}) {{\n{4}}}\n",
                           fn.name, element, wrapper, join(params), body);
    }

    // 要素の数と、その数の要素の配列を受け取る関数（`vkQueueSubmit(queue, count, submits,
    // fence)`）を、List を受け取る関数にする（要素の数は List の長さにする）。
    static std::string array_wrapper(const Emitted& fn, const VkCommand& cmd,
                                     const std::string& wrapper) {
        const std::size_t n = fn.params.size();
        // 要素の数の引数の位置 → それを長さとする配列の引数の位置
        std::map<std::size_t, std::vector<std::size_t>> arrays;
        std::vector<int> role(n, 0); // 1: 要素の数、2: 配列
        for (std::size_t j = 0; j < n; ++j) {
            const VkParam& p = cmd.params.at(j);
            if (p.len.empty()) {
                continue;
            }
            const auto it =
                std::ranges::find_if(cmd.params, [&](const VkParam& q) { return q.name == p.len; });
            if (it == cmd.params.end()) {
                continue; // `pAllocateInfo->commandBufferCount` など
            }
            const auto i = static_cast<std::size_t>(it - cmd.params.begin());
            const std::string& count_type = fn.params.at(i).type;
            const std::string& type = fn.params.at(j).type;
            // 要素の数を値で受け取り、配列を読むだけの関数だけを包む
            if (it->pointers != 0 || (count_type != "u32" && count_type != "usize") ||
                p.pointers != 1 || !p.is_const || !type.starts_with("*const ") ||
                zero_value(type.substr(7)).empty()) {
                return {};
            }
            arrays[i].push_back(j);
            role.at(i) = 1;
            role.at(j) = 2;
        }
        if (arrays.empty()) {
            return {};
        }
        std::vector<Param> params;
        std::vector<bool> optional;
        for (std::size_t i = 0; i < n; ++i) {
            if (role.at(i) == 1) {
                continue;
            }
            Param p = fn.params.at(i);
            p.default_value.clear();
            if (role.at(i) == 2) {
                p.type = std::format("List<{}>", p.type.substr(7));
            }
            params.push_back(p);
            optional.push_back(role.at(i) == 0 && defaultable(cmd.params.at(i), fn.params.at(i)));
        }
        add_defaults(params, optional);
        std::string checks;
        for (const auto& [count, list] : arrays) {
            for (std::size_t k = 1; k < list.size(); ++k) {
                const std::string& first = fn.params.at(list.front()).name;
                const std::string& other = fn.params.at(list.at(k)).name;
                // panic の文はまだないので、Err の expect で止める
                checks += std::format("    if ({1}.len != {2}.len) {{\n"
                                      "        Result<void, string> lengths = Err(\"\");\n"
                                      "        lengths.expect(\"{0}: `{1}` and `{2}` have "
                                      "different lengths\");\n"
                                      "    }}\n",
                                      wrapper, first, other);
            }
        }
        std::string args;
        for (std::size_t i = 0; i < n; ++i) {
            const Param& p = fn.params.at(i);
            args += args.empty() ? "" : ", ";
            if (role.at(i) == 1) {
                args += std::format("{}({}.len)", p.type, fn.params.at(arrays.at(i).front()).name);
            } else if (role.at(i) == 2) {
                args += p.name + ".as_ptr()";
            } else {
                args += p.name;
            }
        }
        const std::string call = std::format("{}({})", fn.name, args);
        return std::format("/// Calls `{0}` with the lengths of the lists as the counts.\n"
                           "public unsafe {1} {2}({3}) {{\n{4}    {5}{6};\n}}\n",
                           fn.name, fn.ret, wrapper, join(params), checks,
                           fn.ret == "void" ? "" : "return ", call);
    }

    std::string emit() {
        // 関数を先に書いて、使う型を集める
        std::string functions;
        for (const CXCursor c : functions_) {
            functions += function(c);
        }
        // pNext などで渡される型は関数のシグネチャに現れないため、名前で選べる。
        for (const CXCursor c : records_) {
            if (const std::optional<std::string> name = decl_name(c);
                name && wanted(*name, c) && (options_.allow.empty() || explicitly_allowed(*name))) {
                use_record(type_key(clang_.clang_getCursorType(c)));
            }
        }
        for (const CXCursor c : enums_) {
            if (const std::optional<std::string> name = decl_name(c);
                name && wanted(*name, c) && (options_.allow.empty() || explicitly_allowed(*name))) {
                map(clang_.clang_getCursorType(c), {});
            }
        }
        for (const CXCursor c : allowed_constants_) {
            // Vulkan の VkFlags64 のフラグなど、明示されたスカラー定数を公開する。
            const auto type = map(clang_.clang_getCursorType(c), {});
            const std::string name = spelling(c);
            if (type && (is_integer(*type) || *type == "bool" || *type == "f32" || *type == "f64") &&
                constant_names_.insert(name).second) {
                constants_.push_back({.name = name, .type = *type});
            }
        }
        // struct を書くと、そのフィールドの型が増えることがある
        std::string records;
        // record() が record_order_ に足すことがあるので、添字でたどる
        for (std::size_t i = 0; i < record_order_.size(); ++i) { // NOLINT(modernize-loop-convert)
            const auto it = record_by_key_.find(record_order_.at(i));
            if (it != record_by_key_.end()) {
                records += record(it->second);
            }
        }
        std::string constants;
        for (const std::string& key : enum_order_) {
            const auto it = enum_by_key_.find(key);
            if (it == enum_by_key_.end()) {
                continue;
            }
            const std::string type{enum_type(it->second)};
            std::function<void(CXCursor)> visit = [&](CXCursor c) {
                if (clang_.clang_getCursorKind(c) != CXCursor_EnumConstantDecl) {
                    return;
                }
                const std::string name = spelling(c);
                if (constant_names_.insert(name).second) {
                    constants += std::format("    public const {} {};\n", type, name);
                }
            };
            visit_children(it->second, visit);
        }
        for (const Constant& m : constants_) {
            constants += std::format("    public const {} {};\n", m.type, m.name);
        }
        const std::string import =
            options_.import_header.empty() ? options_.header : options_.import_header;
        const std::string source = vk_ != nullptr ? std::format("{} and {}", options_.header,
                                                                options_.vk_xml.filename().string())
                                                  : options_.header;
        std::string out = std::format(
            "// Generated by kirx bindgen from {}. Do not edit.\n"
            "//\n"
            "// Raw layer: functions that pass raw pointers can only be called inside unsafe.\n"
            "\n"
            "import cpp \"{}\";\n"
            "\n"
            "extern cpp {{\n",
            source, import);
        if (!constants.empty()) {
            out += "    // ---- Constants ----\n" + constants + "\n";
        }
        if (!records.empty()) {
            out += "    // ---- Types ----\n" + records + "\n";
        }
        out += "    // ---- Functions ----\n" + functions + "}\n";
        if (vk_ != nullptr) {
            if (const std::string wrappers = vk_wrappers(); !wrappers.empty()) {
                out += "\n// ---- Wrappers that take and return List (from the array lengths in "
                       "vk.xml) ----\n" +
                       wrappers;
            }
        }
        return out;
    }
};

#endif

} // namespace

std::expected<std::string, diag::Diagnostic> generate(const Options& options) {
#if KIRX_HAVE_LIBCLANG
    Clang clang;
    if (const std::optional<std::string> error = clang.load()) {
        return std::unexpected{failed(*error).help(
            i18n::tr("libclang をインストールする（Arch: clang、Ubuntu: libclang-dev）"))};
    }
    std::optional<VkRegistry> vk;
    if (!options.vk_xml.empty()) {
        const std::ifstream in{options.vk_xml, std::ios::binary};
        if (!in) {
            return std::unexpected{failed(i18n::format("{} を読めない", options.vk_xml.string()))};
        }
        std::ostringstream text;
        text << in.rdbuf();
        auto registry = parse_vk_registry(text.str());
        if (!registry) {
            return std::unexpected{failed(i18n::format("{} を Vulkan の仕様の XML として読めない",
                                                       options.vk_xml.string()))
                                       .note(registry.error())};
        }
        vk = std::move(*registry);
    }
    return Generator{clang, options, vk ? &*vk : nullptr}.run();
#else
    static_cast<void>(options);
    return std::unexpected{
        failed(i18n::tr("この kirx は bindgen を使えない"))
            .note(i18n::tr("kirx をビルドしたときに libclang のヘッダ（clang-c/Index.h）"
                           "がなかった"))};
#endif
}

} // namespace kirx::bindgen
