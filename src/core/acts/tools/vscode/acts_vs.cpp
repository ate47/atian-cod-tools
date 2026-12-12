#include <includes.hpp>
#include <core/actsinfo.hpp>
#include <cli/cli_options.hpp>
#include <tools/vscode/acts_vs.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/writer.h>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#endif
#include <core/preprocessor.hpp>

namespace tool::vscode {
    // https://microsoft.github.io/language-server-protocol/specifications/lsp/3.18/specification
    using namespace tool::gsc::ast;
    using namespace hash::literals;

    constexpr const char* JSON_RPC_VERSION = "2.0";

    namespace {
        // convert a hexadecimal digit
        int HexValue(char c) {
            if (c >= '0' && c <= '9') {
                return c - '0';
            }
            if (c >= 'a' && c <= 'f') {
                return c - 'a' + 10;
            }
            if (c >= 'A' && c <= 'F') {
                return c - 'A' + 10;
            }
            return -1;
        }

        std::string LowerString(std::string str) {
            for (char& c : str) {
                c = (char)std::tolower((unsigned char)c);
            }
            return str;
        }

        // create a range
        core::config::RapidJsonGeneric MakeRange(
            JDocAllocatorType& allocator, size_t startLine, size_t startCharacter, size_t endLine, size_t endCharacter
        ) {
            core::config::RapidJsonGeneric start{ rapidjson::kObjectType };
            start.AddMember("line", (int)startLine, allocator);
            start.AddMember("character", (int)startCharacter, allocator);
            core::config::RapidJsonGeneric end{ rapidjson::kObjectType };
            end.AddMember("line", (int)endLine, allocator);
            end.AddMember("character", (int)endCharacter, allocator);
            core::config::RapidJsonGeneric range{ rapidjson::kObjectType };
            range.AddMember("start", std::move(start), allocator);
            range.AddMember("end", std::move(end), allocator);
            return range;
        }

        // check if a location contains a position (line 1-based, column 0-based, the end is excluded)
        bool Contains(const Location& loc, size_t line, size_t column) {
            if (!loc.line) {
                return false; // no location
            }
            if (line < loc.line || (line == loc.line && column < loc.column)) {
                return false;
            }
            return line < loc.endLine || (line == loc.endLine && column < loc.endColumn);
        }

        // check if a location is inside (or equal to) another one
        bool IsInside(const Location& inner, const Location& outer) {
            return std::tie(outer.line, outer.column) <= std::tie(inner.line, inner.column) &&
                   std::tie(inner.endLine, inner.endColumn) <= std::tie(outer.endLine, outer.endColumn);
        }

        // find the smallest node containing a position, the children are visited after their parents so the
        // children win if they have the same location
        class NodeFinder : public AbstractAstNodeVisitor {
            size_t line;
            size_t column;

          public:
            AstNode* found{};

            NodeFinder(size_t line, size_t column) : line(line), column(column) {}

            using AbstractAstNodeVisitor::Visit;

            void Visit(AstNode& node) override {
                if (Contains(node.loc, line, column) && (!found || IsInside(node.loc, found->loc))) {
                    found = &node;
                }
                node.VisitChildren(*this);
            }
        };

        // escape a string for the description of a constant
        std::string EscapeString(const std::string& str) {
            std::string res{};
            for (char c : str) {
                switch (c) {
                case '\n':
                    res += "\\n";
                    break;
                case '\t':
                    res += "\\t";
                    break;
                case '\r':
                    res += "\\r";
                    break;
                case '"':
                    res += "\\\"";
                    break;
                case '\\':
                    res += "\\\\";
                    break;
                default:
                    res += c;
                    break;
                }
            }
            return res;
        }

        // describe the value of a constant with the syntax of the language
        std::string DescribeConstant(const AstExpr& expr) {
            switch (expr.GetType()) {
            case AST_INTEGER:
                return std::to_string(expr.As<AstInteger>()->value);
            case AST_FLOAT:
                return std::format("{}", expr.As<AstFloat>()->value);
            case AST_BOOL:
                return expr.As<AstBool>()->value ? "true" : "false";
            case AST_UNDEFINED:
                return "undefined";
            case AST_STRING:
                return std::format("\"{}\"", EscapeString(expr.As<AstString>()->value));
            case AST_ISTRING:
                return std::format("&\"{}\"", EscapeString(expr.As<AstIString>()->value));
            case AST_HASH_STRING: {
                const AstHashString& hs{ *expr.As<AstHashString>() };
                // mapped type of the hash: x64, scr, dvar, asset
                std::string prefix{ hs.typeChar == 'x' ? std::string{ "#" } : std::string(1, hs.typeChar) };
                std::string res{ std::format("{}\"{}\"", prefix, EscapeString(hs.value)) };
                if (hs.hash) {
                    res += std::format(" (0x{:x})", hs.hash);
                }
                return res;
            }
            case AST_ANIMTREE:
                return std::format("${}", expr.As<AstAnimTree>()->name);
            case AST_ANIM_REF: {
                const AstAnimRef& ref{ *expr.As<AstAnimRef>() };
                return ref.tree.empty() ? std::format("%{}", ref.anim) : std::format("%{}::{}", ref.tree, ref.anim);
            }
            case AST_VECTOR: {
                const AstVector& vec{ *expr.As<AstVector>() };
                return std::format(
                    "({}, {}, {})",
                    DescribeConstant(*vec.x),
                    DescribeConstant(*vec.y),
                    DescribeConstant(*vec.z)
                );
            }
            case AST_FUNCTION_REF: {
                const AstFunctionRef& ref{ *expr.As<AstFunctionRef>() };
                switch (ref.kind) {
                case FUNCREF_NAMESPACE:
                    return std::format("&{}::{}", ref.nsp, ref.name);
                case FUNCREF_LAZY:
                    return std::format("@{}<{}>::{}", ref.nsp, ref.path, ref.name);
                default:
                    return std::format("&{}", ref.name);
                }
            }
            default:
                return expr.ToString();
            }
        }

        // collect the type hints of the assignments of the variables
        class TypeHintCollector : public AbstractAstNodeVisitor {
            // lines of the range, 1-based
            size_t m_startLine;
            size_t m_endLine;
            // lines of the #insert, 1-based: the nodes of the inserted text are located in them, no hint for them
            std::unordered_set<size_t> m_insertLines;
            // last types shown for each variable
            std::unordered_map<const AstSymbol*, AstTypeSet> m_shown{};

          public:
            std::vector<TypeHint> hints{};

            using AbstractAstNodeVisitor::Visit;

            TypeHintCollector(size_t startLine, size_t endLine, std::unordered_set<size_t> insertLines)
                : m_startLine(startLine), m_endLine(endLine), m_insertLines(std::move(insertLines)) {}

            void Visit(AstNode& node) override { node.VisitChildren(*this); }

            // #constexpr NAME: type = value;
            void Visit(AstConstExpr& node) override {
                node.VisitChildren(*this);

                const AstTypeSet& types{ node.types };
                if (!node.nameLoc.line || types.unknown || types.IsEmpty()) {
                    return;
                }
                if (node.nameLoc.endLine < m_startLine || node.nameLoc.endLine > m_endLine ||
                    m_insertLines.contains(node.nameLoc.endLine)) {
                    return;
                }
                hints.push_back({ node.nameLoc.endLine - 1, node.nameLoc.endColumn, ": " + types.ToString() });
            }

            void Visit(AstAssign& node) override {
                node.VisitChildren(*this);

                const AstIdentifier* target{ node.target ? node.target->As<AstIdentifier>() : nullptr };
                if (node.op != "=" || !target || !target->symbol ||
                    (target->symbol->kind != SYM_LOCAL && target->symbol->kind != SYM_PARAM)) {
                    return;
                }

                const AstSymbol* symbol{ target->symbol };
                const AstTypeSet& types{ target->types };
                if (types.unknown || types.IsEmpty()) {
                    // nothing to show for the unknown types, the next known type will be shown
                    m_shown.erase(symbol);
                    return;
                }

                std::unordered_map<const AstSymbol*, AstTypeSet>::iterator it{ m_shown.find(symbol) };
                if (it != m_shown.end() && it->second == types) {
                    return; // same type as the last hint
                }
                m_shown[symbol] = types;

                if (target->loc.endLine < m_startLine || target->loc.endLine > m_endLine ||
                    m_insertLines.contains(target->loc.endLine)) {
                    return;
                }
                hints.push_back({ target->loc.endLine - 1, target->loc.endColumn, ": " + types.ToString() });
            }
        };
    } // namespace

    std::filesystem::path UriToPath(const std::string& uri) {
        constexpr std::string_view prefix{ "file://" };
        if (!uri.starts_with(prefix)) {
            return {};
        }

        // decode the percent encoded chars
        std::string path{};
        for (size_t i = prefix.size(); i < uri.size(); i++) {
            if (uri[i] == '%' && i + 2 < uri.size() + 0 && HexValue(uri[i + 1]) >= 0 && HexValue(uri[i + 2]) >= 0) {
                path.push_back((char)(HexValue(uri[i + 1]) * 16 + HexValue(uri[i + 2])));
                i += 2;
            } else {
                path.push_back(uri[i]);
            }
        }

        // /c:/dir/file -> c:/dir/file
        if (path.size() >= 3 && path[0] == '/' && std::isalpha((unsigned char)path[1]) && path[2] == ':') {
            path.erase(0, 1);
        }
        return std::filesystem::path{ std::u8string{ path.begin(), path.end() } };
    }

    std::string PathToUri(const std::filesystem::path& path) {
        std::u8string u8{ path.generic_u8string() };
        std::string str{ u8.begin(), u8.end() };

        std::string uri{ "file://" };
        if (!str.starts_with("/")) {
            uri += "/"; // c:/dir/file -> /c:/dir/file
        }
        for (size_t i = 0; i < str.size(); i++) {
            unsigned char c{ (unsigned char)str[i] };
            // the colon of the drive is encoded, like the editor does
            bool keep{ std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '/' };
            if (keep) {
                uri.push_back((char)c);
            } else {
                uri += std::format("%{:02X}", c);
            }
        }
        return uri;
    }

    std::vector<std::filesystem::path> SourceRoots::Get(const std::string& vm) const {
        std::vector<std::filesystem::path> res{ common };
        std::unordered_map<std::string, std::vector<std::filesystem::path>>::const_iterator it{ perVm.find(vm) };
        if (it != perVm.end()) {
            res.insert(res.end(), it->second.begin(), it->second.end());
        }
        return res;
    }

    std::vector<std::filesystem::path> TextDocument::GetSearchDirectories() const {
        std::vector<std::filesystem::path> dirs{ roots };
        std::filesystem::path file{ UriToPath(uri) };
        if (file.has_parent_path()) {
            dirs.push_back(file.parent_path());
        }
        return dirs;
    }

    namespace {
        // find the #insert, #using and #include of a text
        std::vector<IncludeDirective> ScanIncludeDirectives(std::string_view text) {
            std::vector<IncludeDirective> directives{};

            size_t lineStart{};
            size_t lineIdx{};
            while (lineStart <= text.size()) {
                size_t lineEnd{ text.find('\n', lineStart) };
                if (lineEnd == std::string::npos) {
                    lineEnd = text.size();
                }
                std::string_view line{ text.data() + lineStart, lineEnd - lineStart };

                size_t i{};
                while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
                    i++;
                }

                bool insert{};
                size_t keywordLen{};
                if (line.substr(i).starts_with("#insert")) {
                    insert = true;
                    keywordLen = 7;
                } else if (line.substr(i).starts_with("#using")) {
                    keywordLen = 6;
                } else if (line.substr(i).starts_with("#include")) {
                    keywordLen = 8;
                }

                // the keyword should be followed by spaces (not #using_animtree)
                if (keywordLen && i + keywordLen < line.size() &&
                    (line[i + keywordLen] == ' ' || line[i + keywordLen] == '\t')) {
                    size_t start{ i + keywordLen };
                    while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) {
                        start++;
                    }
                    size_t end{ start };
                    while (end < line.size() && line[end] != ';' && line[end] != ' ' && line[end] != '\t' &&
                           line[end] != '\r') {
                        end++;
                    }
                    if (end > start) {
                        directives.push_back(
                            { insert, std::string{ line.substr(start, end - start) }, lineIdx, start, end }
                        );
                    }
                }

                lineStart = lineEnd + 1;
                lineIdx++;
            }
            return directives;
        }

        // find the file of a directive in the roots, then in the directory of the file using it
        std::optional<std::filesystem::path> ResolveIncludeFile(
            const IncludeDirective& directive, const std::filesystem::path& currentFile,
            const std::vector<std::filesystem::path>& roots
        ) {
            std::string relative{ directive.path };
            std::replace(relative.begin(), relative.end(), '\\', '/');

            // names of the possible files
            std::vector<std::string> names{};
            std::string extension{ LowerString(std::filesystem::path{ relative }.extension().string()) };
            if (directive.insert || extension == ".gsc" || extension == ".csc" || extension == ".gsh") {
                names.push_back(relative); // exact path
            } else {
                // the extension is omitted, the file has the type of the document
                std::string documentExtension{ LowerString(currentFile.extension().string()) };
                if (documentExtension == ".csc") {
                    names.push_back(relative + ".csc");
                } else if (documentExtension == ".gsc") {
                    names.push_back(relative + ".gsc");
                } else {
                    names.push_back(relative + ".gsc");
                    names.push_back(relative + ".csc");
                }
            }

            std::vector<std::filesystem::path> dirs{ roots };
            if (currentFile.has_parent_path()) {
                dirs.push_back(currentFile.parent_path());
            }

            for (const std::filesystem::path& dir : dirs) {
                for (const std::string& name : names) {
                    std::filesystem::path candidate{ dir / name };
                    std::error_code error{};
                    if (std::filesystem::is_regular_file(candidate, error)) {
                        return candidate.lexically_normal();
                    }
                }
            }
            return std::nullopt;
        }

        // find the definition of a constexpr (#constexpr NAME or #define NAME) in a file, the files inserted by the
        // file are also searched. The link only has the target.
        std::optional<DefinitionLink> FindConstexprInFile(
            const std::filesystem::path& file, const std::string& lowerName,
            const std::vector<std::filesystem::path>& roots, int depth
        ) {
            if (depth > 8) {
                return std::nullopt; // cyclic #insert
            }
            std::string content{};
            if (!utils::ReadFile(file, content)) {
                return std::nullopt;
            }

            size_t lineStart{};
            size_t lineIdx{};
            while (lineStart <= content.size()) {
                size_t lineEnd{ content.find('\n', lineStart) };
                if (lineEnd == std::string::npos) {
                    lineEnd = content.size();
                }
                std::string_view line{ content.data() + lineStart, lineEnd - lineStart };

                size_t i{};
                while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
                    i++;
                }
                size_t keywordLen{};
                if (line.substr(i).starts_with("#constexpr")) {
                    keywordLen = 10;
                } else if (line.substr(i).starts_with("#define")) {
                    keywordLen = 7;
                }
                if (keywordLen && i + keywordLen < line.size() &&
                    (line[i + keywordLen] == ' ' || line[i + keywordLen] == '\t')) {
                    size_t start{ i + keywordLen };
                    while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) {
                        start++;
                    }
                    size_t end{ start };
                    while (end < line.size() && (std::isalnum((unsigned char)line[end]) || line[end] == '_')) {
                        end++;
                    }
                    if (end > start && LowerString(std::string{ line.substr(start, end - start) }) == lowerName) {
                        return DefinitionLink{ 0, 0, 0, file, lineIdx, start, end };
                    }
                }

                lineStart = lineEnd + 1;
                lineIdx++;
            }

            // search in the inserted files
            for (const IncludeDirective& directive : ScanIncludeDirectives(content)) {
                if (!directive.insert) {
                    continue;
                }
                std::optional<std::filesystem::path> inserted{ ResolveIncludeFile(directive, file, roots) };
                if (!inserted) {
                    continue;
                }
                std::optional<DefinitionLink> found{ FindConstexprInFile(*inserted, lowerName, roots, depth + 1) };
                if (found) {
                    return found;
                }
            }
            return std::nullopt;
        }
    } // namespace

    std::vector<IncludeDirective> TextDocument::FindIncludeDirectives() const { return ScanIncludeDirectives(text); }

    std::optional<std::filesystem::path> TextDocument::ResolveInclude(const IncludeDirective& directive) const {
        return ResolveIncludeFile(directive, UriToPath(uri), roots);
    }

    std::vector<DefinitionLink> TextDocument::GetDefinitions(size_t line, size_t character) {
        std::vector<DefinitionLink> links{};
        std::vector<IncludeDirective> directives{ FindIncludeDirectives() };

        // paths of the directives
        for (const IncludeDirective& directive : directives) {
            if (directive.line != line || character < directive.startCharacter || character > directive.endCharacter) {
                continue;
            }
            std::optional<std::filesystem::path> target{ ResolveInclude(directive) };
            if (target) {
                links.push_back({ directive.line, directive.startCharacter, directive.endCharacter, *target, 0, 0, 0 });
            }
        }
        if (!links.empty()) {
            return links;
        }

        // variables and constexpr
        AstNode* node{ FindNodeAt(line, character) };
        const AstIdentifier* idf{ node ? node->As<AstIdentifier>() : nullptr };
        if (!idf || !idf->symbol || !idf->loc.line) {
            return links;
        }
        // the nodes of the inserted text are located in the line of the #insert, the position isn't the one of the text
        for (const IncludeDirective& directive : directives) {
            if (directive.insert && directive.line + 1 == idf->loc.line) {
                return links;
            }
        }

        const AstSymbol* symbol{ idf->symbol };
        DefinitionLink link{ idf->loc.line - 1, idf->loc.column, idf->loc.endColumn, {}, 0, 0, 0 };

        if (symbol->kind == SYM_LOCAL || symbol->kind == SYM_PARAM) {
            if (!symbol->decl.line) {
                return links;
            }
            link.targetLine = symbol->decl.line - 1;
            link.targetStartCharacter = symbol->decl.column;
            link.targetEndCharacter = symbol->decl.endColumn;
            links.push_back(link);
        } else if (symbol->kind == SYM_CONSTEXPR) {
            const AstConstExpr* constExpr{ symbol->node ? symbol->node->As<AstConstExpr>() : nullptr };
            if (!constExpr || !constExpr->nameLoc.line) {
                return links;
            }

            // the definition can be in a file inserted by a #insert, it is located in the line of the directive
            const IncludeDirective* inserted{};
            for (const IncludeDirective& directive : directives) {
                if (directive.insert && directive.line + 1 == constExpr->nameLoc.line) {
                    inserted = &directive;
                }
            }

            if (!inserted) {
                link.targetLine = constExpr->nameLoc.line - 1;
                link.targetStartCharacter = constExpr->nameLoc.column;
                link.targetEndCharacter = constExpr->nameLoc.endColumn;
                links.push_back(link);
                return links;
            }

            std::optional<std::filesystem::path> header{ ResolveInclude(*inserted) };
            if (!header) {
                return links;
            }
            std::optional<DefinitionLink> found{ FindConstexprInFile(*header, LowerString(symbol->name), roots, 0) };
            if (found) {
                link.target = found->target;
                link.targetLine = found->targetLine;
                link.targetStartCharacter = found->targetStartCharacter;
                link.targetEndCharacter = found->targetEndCharacter;
                links.push_back(link);
            }
        }
        return links;
    }

    void TextDocument::SetText(std::string_view view, ErrorMsgHandler& errorHandler) {
        text = view;

        std::string str{ view };

        // the #insert are searched in the roots and in the directory of the document
        core::preprocessor::PreProcessorOption preprocessor{};
        std::vector<std::filesystem::path> dirs{ GetSearchDirectories() };
        if (!dirs.empty()) {
            preprocessor.cwd = dirs.front();
            preprocessor.insertSearchPaths.assign(dirs.begin() + 1, dirs.end());
        }

        preprocessor.ApplyPreProcessor(
            str,
            [&errorHandler](core::logs::loglevel lvl, size_t line, const std::string& message) -> void {
                errorHandler(lvl, line, 0, line + 1, 0, message); // error the whole line
            }
        );

        ast = ParseGscAst(str);

        constexprValues.clear();
        constEvalValues.clear();
        if (ast.prog) {
            // the values of the constexpr, of the static asserts and of the constexpr() operators are computed by the
            // optimizer, it replaces the nodes by their value so it is applied on another AST to keep the nodes of the
            // first one. The errors and the warnings of the optimizer are reported.
            AstParseResult computed{ ParseGscAst(str) };
            if (computed.prog) {
                std::vector<AstDiagnostic> optimizeDiagnostics{};
                std::vector<AstConstEvalResult> evaluations{};
                OptimizeGscAst(*computed.prog, optimizeDiagnostics, nullptr, AST_OPTIMIZE_ALL, &evaluations);
                ast.diagnostics.insert(ast.diagnostics.end(), optimizeDiagnostics.begin(), optimizeDiagnostics.end());

                for (const AstConstEvalResult& evaluation : evaluations) {
                    uint64_t key{ ((uint64_t)evaluation.loc.line << 32) | evaluation.loc.column };
                    constEvalValues[key] = DescribeConstant(*evaluation.value);
                }

                for (const NodePtr& item : computed.prog->items) {
                    const AstConstExpr* constExpr{ item->As<AstConstExpr>() };
                    if (constExpr && constExpr->value && IsAstConstant(*constExpr->value)) {
                        // the last definition is the one used by the next uses
                        constexprValues[LowerString(constExpr->name)] = DescribeConstant(*constExpr->value);
                    }
                }
            }
        }

        for (const AstDiagnostic& diag : ast.diagnostics) {
            // the lines of the AST are 1-based, the diagnostics without location are put on the first character
            size_t line{ std::max<size_t>(diag.loc.line, 1) };
            size_t endLine{ std::max<size_t>(diag.loc.endLine, line) };
            size_t endColumn{ diag.loc.endColumn };
            if (endLine == line && endColumn <= diag.loc.column) {
                endColumn = diag.loc.column + 1; // at least one char
            }
            errorHandler(
                diag.level == AST_DIAG_ERROR     ? core::logs::LVL_ERROR
                : diag.level == AST_DIAG_WARNING ? core::logs::LVL_WARNING
                                                 : core::logs::LVL_INFO, // hint
                line,
                diag.loc.column,
                endLine,
                endColumn,
                diag.message
            );
        }
    }

    AstNode* TextDocument::FindNodeAt(size_t line, size_t character) {
        if (!ast.prog) {
            return nullptr;
        }
        NodeFinder finder{ line + 1, character };
        ast.prog->VisitChildren(finder);
        return finder.found;
    }

    std::string TextDocument::GetHoverText(const AstNode& node) const {
        std::string text{ std::format("```\n{}\n```\ntype: `{}`", node.ToString(), node.types.ToString()) };

        // the constexpr show their value, on the definition and on the uses
        std::string constexprName{};
        if (const AstConstExpr* constExpr = node.As<AstConstExpr>()) {
            constexprName = constExpr->name;
        } else if (const AstIdentifier* idf = node.As<AstIdentifier>()) {
            if (idf->symbol && idf->symbol->kind == SYM_CONSTEXPR) {
                constexprName = idf->symbol->name;
            }
        }
        if (const AstConstEval* eval = node.As<AstConstEval>()) {
            // constexpr(value), the value computed by the optimizer
            uint64_t key{ ((uint64_t)eval->loc.line << 32) | eval->loc.column };
            std::unordered_map<uint64_t, std::string>::const_iterator value{ constEvalValues.find(key) };
            if (value != constEvalValues.end()) {
                text += std::format("\n\nconstexpr value: `{}`", value->second);
            }
        }
        if (!constexprName.empty()) {
            std::unordered_map<std::string, std::string>::const_iterator value{
                constexprValues.find(LowerString(constexprName))
            };
            if (value != constexprValues.end()) {
                text += std::format("\n\nconstexpr `{}` = `{}`", constexprName, value->second);
            }
        }
        return text;
    }

    std::vector<TypeHint> TextDocument::GetTypeHints(size_t startLine, size_t endLine) {
        if (!ast.prog) {
            return {};
        }
        std::unordered_set<size_t> insertLines{};
        for (const IncludeDirective& directive : FindIncludeDirectives()) {
            if (directive.insert) {
                insertLines.insert(directive.line + 1);
            }
        }
        TypeHintCollector collector{ startLine + 1, endLine + 1, std::move(insertLines) };
        ast.prog->VisitChildren(collector);
        return std::move(collector.hints);
    }

    void LanguageServer::OpenFile(JDocSub ev, ErrorMsgHandler& errorHandler) {
        const char* uri{ ev.GetCString("uri") };
        const char* text{ ev.GetCString("text") };

        if (uri && text) {
            TextDocument& doc{ docs[uri] };
            doc.uri = uri;
            doc.roots = sourceRoots.Get(vm);
            doc.SetText(text, errorHandler);
        }
    }

    void LanguageServer::ChangeFile(JDocSub ev, ErrorMsgHandler& errorHandler) {
        const char* uri{ ev.GetCString("textDocument.uri") };
        JDocSub changes{ ev.GetSubVal("contentChanges") };
        if (!uri || !changes.base.IsArray()) {
            return;
        }

        for (core::config::RapidJsonGeneric& change : changes.base.GetArray()) {
            JDocSub sub{ changes.GetSub(change) };
            const char* text{ sub.GetCString("text") };
            if (text) {
                TextDocument& doc{ docs[uri] };
                doc.uri = uri;
                doc.roots = sourceRoots.Get(vm);
                doc.SetText(text, errorHandler);
            }
        }
    }

    void LanguageServer::CloseFile(JDocSub textDocument) { docs.erase(textDocument.GetString("uri")); }

    TextDocument* LanguageServer::GetTextDocument(JDocSub textDocument) {
        auto found{ docs.find(textDocument.GetString("uri")) };
        return found == docs.end() ? nullptr : &found->second;
    }

    void LanguageServer::DebugMessage(const char* type, const JDoc& message) {
        if (!df) {
            return;
        }
        rapidjson::StringBuffer buffer;
        rapidjson::PrettyWriter<rapidjson::StringBuffer> writer{ buffer };
        message.main.Accept(writer);
        df << type << " " << buffer.GetSize() << "\n" << buffer.GetString() << "\n\n";
        *df << std::flush;
    }

    void LanguageServer::WriteMessage(const JDoc& message) {
        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> writer{ buffer };
        message.main.Accept(writer);

        std::cout << "Content-Length: " << buffer.GetSize() << "\r\n\r\n";
        std::cout.write(buffer.GetString(), static_cast<std::streamsize>(buffer.GetSize()));
        std::cout.flush();
        DebugMessage("WRITE", message);
    }

    bool LanguageServer::ReadMessage(std::string& body) {
        std::string line;
        size_t contentLength{};

        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            if (line.empty()) {
                break;
            }

            constexpr std::string_view contentLengthHeader{ "Content-Length:" };
            if (line.size() >= contentLengthHeader.size() &&
                line.compare(0, contentLengthHeader.size(), contentLengthHeader) == 0) {
                contentLength = std::stoull(line.substr(contentLengthHeader.size()));
            }
        }

        if (!std::cin || !contentLength) {
            return false;
        }

        body.resize(contentLength);
        std::cin.read(body.data(), static_cast<std::streamsize>(contentLength));
        return std::cin.gcount() == static_cast<std::streamsize>(contentLength);
    }

    void LanguageServer::SendResponse(const JDocSub& id, core::config::RapidJsonGeneric&& result) {
        JDoc response{};
        response.SetString("jsonrpc", JSON_RPC_VERSION);
        JDocAllocatorType& allocator{ response.GetAllocator() };
        core::config::RapidJsonGeneric copiedId;
        copiedId.CopyFrom(id.base, allocator);
        response.main.AddMember("id", std::move(copiedId), allocator);
        response.main.AddMember("result", std::move(result), allocator);
        WriteMessage(response);
    }

    void LanguageServer::SendError(const JDocSub* id, lsp::JsonRPCError code, const std::string& message) {
        JDoc response{};
        response.SetString("jsonrpc", JSON_RPC_VERSION);
        response.SetInteger("error.code", code);
        response.SetString("error.message", message);
        if (id) {
            core::config::RapidJsonGeneric copiedId;
            copiedId.CopyFrom(id->base, response.GetAllocator());
            response.Set("id", std::move(copiedId));
        } else {
            response.SetNull("id");
        }
        WriteMessage(response);
    }

    void LanguageServer::PublishEmptyDiagnostics(JDocSub textDocument) {
        JDoc notification{};
        notification.SetString("jsonrpc", JSON_RPC_VERSION);
        notification.SetString("method", "textDocument/publishDiagnostics");

        JDocSub params{ notification.CreateSubVal("params") };
        params.SetString("uri", textDocument.GetString("uri"));
        params.Set("diagnostics", core::config::RapidJsonGeneric{}.SetArray());
        WriteMessage(notification);
    }

    void LanguageServer::RunLanguageServer() {
#ifdef _WIN32
        (void)_setmode(_fileno(stdin), _O_BINARY);
        (void)_setmode(_fileno(stdout), _O_BINARY);
#endif

        if (debugFile) {
            df.Open(debugFile);
        }

        bool running{ true };
        std::string body;
        while (running && ReadMessage(body)) {
            JDoc request;
            if (!request.ParseDocument(body) || !request.main.IsObject()) {
                SendError(nullptr, lsp::RPC_ParseError, "Invalid JSON");
                continue;
            }
            DebugMessage("READ", request);

            JDocSub id{ request.GetSubVal("id") };
            JDocSub params{ request.GetSubVal("params") };
            const char* method{ request.GetCString("method") };

            if (!method || !*method) {
                if (!id) {
                    SendError(&id, lsp::RPC_InvalidRequest, "Invalid request");
                }
                continue;
            }

            switch (hash::HashX64(method)) {
            case "initialize"_x: {
                // the folders of the editor are the roots of the scripts
                JDocSub folders{ params.GetSubVal("workspaceFolders") };
                if (folders.base.IsArray()) {
                    for (core::config::RapidJsonGeneric& folder : folders.base.GetArray()) {
                        std::filesystem::path root{ UriToPath(folders.GetSub(folder).GetString("uri")) };
                        if (!root.empty()) {
                            sourceRoots.common.push_back(root);
                        }
                    }
                } else {
                    std::filesystem::path root{ UriToPath(params.GetString("rootUri")) };
                    if (!root.empty()) {
                        sourceRoots.common.push_back(root);
                    }
                }
                definitionLinkSupport = params.GetBool("capabilities.textDocument.definition.linkSupport");

                JDoc result{};
                result.SetString("serverInfo.name", std::format("acts-langs-{}", core::actsinfo::VERSION));

                JDocSub capabilities{ result.CreateSubVal("capabilities") };
                capabilities.SetInteger("textDocumentSync", lsp::TextDocumentSyncKind::TDSCK_Full);
                capabilities.SetBool("resolveProvider", false);
                capabilities.SetBool("hoverProvider", true);
                capabilities.SetBool("inlayHintProvider", true);
                capabilities.SetBool("definitionProvider", true);
                JDocSub completion{ capabilities.CreateSubVal("completionProvider") };

                core::config::RapidJsonGeneric triggerCharacters{ rapidjson::kArrayType };
                triggerCharacters.PushBack(".", result.GetAllocator());
                completion.Set("triggerCharacters", std::move(triggerCharacters));

                SendResponse(id, std::move(result.main));
                break;
            }
            case "exit"_x: {
                running = false;
                break;
            }
            case "textDocument/didOpen"_x:
            case "textDocument/didChange"_x: {
                JDoc notification{};
                core::config::RapidJsonGeneric diagnostics{};
                diagnostics.SetArray();
                core::config::RapidJsonGenericArray arr{ diagnostics.GetArray() };

                ErrorMsgHandler err = [&arr, &notification](
                                          core::logs::loglevel lvl,
                                          size_t startLine,
                                          size_t startCharPositionInLine,
                                          size_t endLine,
                                          size_t endCharPositionInLine,
                                          const std::string& message
                                      ) -> void {
                    lsp::DiagnosticSeverity severity;
                    switch (lvl) {
                    case core::logs::loglevel::LVL_DEBUG:
                    case core::logs::loglevel::LVL_TRACE:
                    case core::logs::loglevel::LVL_TRACE_PATH:
                        return; // ignored
                    case core::logs::loglevel::LVL_ERROR:
                        severity = lsp::DiagnosticSeverity::DS_Error;
                        break;
                    case core::logs::loglevel::LVL_WARNING:
                        severity = lsp::DiagnosticSeverity::DS_Warning;
                        break;
                    case core::logs::loglevel::LVL_INFO:
                    default:
                        severity = lsp::DiagnosticSeverity::DS_Information;
                        break;
                    }
                    core::config::RapidJsonGeneric d{};
                    d.SetObject();
                    JDocSub diag{ notification.GetSub(d) };

                    diag.SetInteger("range.start.line", startLine - 1);
                    diag.SetInteger("range.start.character", startCharPositionInLine);
                    diag.SetInteger("range.end.line", endLine - 1);
                    diag.SetInteger("range.end.character", endCharPositionInLine);
                    diag.SetString("message", message);
                    diag.SetInteger("severity", severity);

                    arr.PushBack(std::move(d), notification.GetAllocator());
                };

                OpenFile(params.GetSubVal("textDocument"), err);
                ChangeFile(params, err);
                notification.SetString("jsonrpc", JSON_RPC_VERSION);
                notification.SetString("method", "textDocument/publishDiagnostics");

                JDocSub dparams{ notification.CreateSubVal("params") };
                dparams.SetString("uri", params.GetString("textDocument.uri"));
                dparams.Set("diagnostics", std::move(diagnostics));
                WriteMessage(notification);
                break;
            }
            case "textDocument/didClose"_x: {
                JDocSub textDocument{ params.GetSubVal("textDocument") };
                PublishEmptyDiagnostics(textDocument);
                CloseFile(textDocument);
                break;
            }
            case "textDocument/completion"_x: {
                TextDocument* doc{ GetTextDocument(params.GetSubVal("textDocument")) };

                JDoc result{};
                result.SetBool("isIncomplete", false);

                core::config::RapidJsonGeneric items{ rapidjson::kArrayType };
                JDocAllocatorType& allocator{ result.GetAllocator() };

                auto addCompletion = [&items, &allocator](
                                         const char* label,
                                         lsp::SymbolKind kind,
                                         const char* detail,
                                         const char* documentation,
                                         const char* insertText
                                     ) {
                    core::config::RapidJsonGeneric item{ rapidjson::kObjectType };
                    item.AddMember("label", core::config::RapidJsonGeneric{ label, allocator }, allocator);
                    item.AddMember("kind", kind, allocator);
                    item.AddMember("detail", core::config::RapidJsonGeneric{ detail, allocator }, allocator);
                    item.AddMember(
                        "documentation",
                        core::config::RapidJsonGeneric{ documentation, allocator },
                        allocator
                    );
                    item.AddMember("insertText", core::config::RapidJsonGeneric{ insertText, allocator }, allocator);
                    items.PushBack(std::move(item), allocator);
                };

                addCompletion(
                    "self",
                    lsp::SK_Constant,
                    doc ? "GSC keyword (open document)" : "GSC keyword",
                    "The current script object.",
                    "self"
                );
                addCompletion("function", lsp::SK_Namespace, "GSC function", "Mock function declaration.", "function");
                addCompletion(
                    "wait",
                    lsp::SK_Namespace,
                    "GSC builtin",
                    "Wait for the specified amount of time.",
                    "wait"
                );
                addCompletion(
                    "waittill",
                    lsp::SK_Namespace,
                    "GSC builtin",
                    "Wait until an event is received.",
                    "waittill"
                );
                addCompletion(
                    "endon",
                    lsp::SK_Namespace,
                    "GSC builtin",
                    "End the current notification handler.",
                    "endon"
                );

                result.Set("items", std::move(items));
                SendResponse(id, std::move(result.main));
                break;
            }
            case "textDocument/hover"_x: {
                TextDocument* doc{ GetTextDocument(params.GetSubVal("textDocument")) };
                AstNode* node{};
                if (doc) {
                    node = doc->FindNodeAt(
                        (size_t)params.GetInteger("position.line"),
                        (size_t)params.GetInteger("position.character")
                    );
                }

                if (!node) {
                    // nothing to show
                    SendResponse(id, core::config::RapidJsonGeneric{ rapidjson::kNullType });
                    break;
                }

                JDoc result{};
                result.SetString("contents.value", doc->GetHoverText(*node));
                result.SetString("contents.kind", "markdown");
                result.SetInteger("range.start.line", node->loc.line - 1);
                result.SetInteger("range.start.character", node->loc.column);
                result.SetInteger("range.end.line", node->loc.endLine - 1);
                result.SetInteger("range.end.character", node->loc.endColumn);
                SendResponse(id, std::move(result.main));
                break;
            }
            case "textDocument/inlayHint"_x: {
                TextDocument* doc{ GetTextDocument(params.GetSubVal("textDocument")) };

                JDoc holder{}; // owns the memory of the response
                JDocAllocatorType& allocator{ holder.GetAllocator() };
                core::config::RapidJsonGeneric hints{ rapidjson::kArrayType };

                if (doc) {
                    std::vector<TypeHint> typeHints{ doc->GetTypeHints(
                        (size_t)params.GetInteger("range.start.line"),
                        (size_t)params.GetInteger("range.end.line")
                    ) };
                    for (const TypeHint& typeHint : typeHints) {
                        core::config::RapidJsonGeneric position{ rapidjson::kObjectType };
                        position.AddMember("line", (int)typeHint.line, allocator);
                        position.AddMember("character", (int)typeHint.character, allocator);

                        core::config::RapidJsonGeneric hint{ rapidjson::kObjectType };
                        hint.AddMember("position", std::move(position), allocator);
                        hint.AddMember(
                            "label",
                            core::config::RapidJsonGeneric{ typeHint.label.c_str(), allocator },
                            allocator
                        );
                        hint.AddMember("kind", (int)lsp::IHK_Type, allocator);
                        hints.PushBack(std::move(hint), allocator);
                    }
                }

                SendResponse(id, std::move(hints));
                break;
            }
            case "textDocument/definition"_x: {
                TextDocument* doc{ GetTextDocument(params.GetSubVal("textDocument")) };

                JDoc holder{}; // owns the memory of the response
                JDocAllocatorType& allocator{ holder.GetAllocator() };
                core::config::RapidJsonGeneric links{ rapidjson::kArrayType };

                if (doc) {
                    std::vector<DefinitionLink> definitions{ doc->GetDefinitions(
                        (size_t)params.GetInteger("position.line"),
                        (size_t)params.GetInteger("position.character")
                    ) };
                    for (const DefinitionLink& definition : definitions) {
                        // the definition is in the document if there is no file
                        std::string targetUri{ definition.target.empty() ? doc->uri : PathToUri(definition.target) };
                        core::config::RapidJsonGeneric link{ rapidjson::kObjectType };
                        if (definitionLinkSupport) {
                            // link with the range of the origin, to underline all the path/name
                            link.AddMember(
                                "originSelectionRange",
                                MakeRange(
                                    allocator,
                                    definition.line,
                                    definition.startCharacter,
                                    definition.line,
                                    definition.endCharacter
                                ),
                                allocator
                            );
                            link.AddMember(
                                "targetUri",
                                core::config::RapidJsonGeneric{ targetUri.c_str(), allocator },
                                allocator
                            );
                            link.AddMember(
                                "targetRange",
                                MakeRange(
                                    allocator,
                                    definition.targetLine,
                                    definition.targetStartCharacter,
                                    definition.targetLine,
                                    definition.targetEndCharacter
                                ),
                                allocator
                            );
                            link.AddMember(
                                "targetSelectionRange",
                                MakeRange(
                                    allocator,
                                    definition.targetLine,
                                    definition.targetStartCharacter,
                                    definition.targetLine,
                                    definition.targetEndCharacter
                                ),
                                allocator
                            );
                        } else {
                            link.AddMember(
                                "uri",
                                core::config::RapidJsonGeneric{ targetUri.c_str(), allocator },
                                allocator
                            );
                            link.AddMember(
                                "range",
                                MakeRange(
                                    allocator,
                                    definition.targetLine,
                                    definition.targetStartCharacter,
                                    definition.targetLine,
                                    definition.targetEndCharacter
                                ),
                                allocator
                            );
                        }
                        links.PushBack(std::move(link), allocator);
                    }
                }

                if (links.Empty()) {
                    SendResponse(id, core::config::RapidJsonGeneric{ rapidjson::kNullType });
                } else {
                    SendResponse(id, std::move(links));
                }
                break;
            }
            case "textDocument/didSave"_x:
            case "$/setTrace"_x:
            case "initialized"_x:
            case "shutdown"_x: {
                break;
            }
            default: {
                SendError(&id, lsp::RPC_MethodNotFound, std::format("Method not found '{}'", method));
                break;
            }
            }
        }
    }
    namespace {
        int language_server(int argc, const char* argv[]) {
            LanguageServer lgs{};
            cli::options::CliOptions opts{};
            opts.addOption(&lgs.help, "show help", "--help", "", "-h");
            opts.addOption(&lgs.debugFile, "debug file", "--debug-file", " [dbg]");

            if (!opts.ComputeOptions(2, argc, argv) || lgs.help) {
                opts.PrintOptions();
                return lgs.help ? tool::OK : tool::BAD_USAGE;
            }

            lgs.RunLanguageServer();
            return tool::OK;
        }
#ifndef CI_BUILD
        int language_server_test(int argc, const char* argv[]) {

            JDoc notification{};
            notification.SetString("jsonrpc", JSON_RPC_VERSION);
            notification.SetString("method", "textDocument/publishDiagnostics");

            JDocSub params{ notification.CreateSubVal("params") };
            params.SetString("uri", "test uri");
            params.Set("diagnostics", core::config::RapidJsonGeneric{ rapidjson::kArrayType });

            rapidjson::StringBuffer buffer;
            rapidjson::PrettyWriter<rapidjson::StringBuffer> writer{ buffer };
            notification.main.Accept(writer);
            LOG_INFO("{}", buffer.GetString());
            return tool::OK;
        }
        ADD_TOOL(language_server_test, "common", "", "", language_server_test);
#endif // CI_BUILD

        ADD_TOOL(language_server, "common", "", "acts language server", language_server);
    } // namespace
} // namespace tool::vscode