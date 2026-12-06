#pragma once

#include <core/config.hpp>
#include <filesystem>
#include <optional>
#include <tools/vscode/lsp.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

namespace tool::vscode {
    using JDocAllocatorType = core::config::RapidJsonAllocatorType;
    using JDoc = core::config::JDoc;
    using JDocSub = JDoc::ConfigGenericType;

    using ErrorMsgHandler = std::function<void(
        core::logs::loglevel lvl, size_t startLine, size_t startCharPositionInLine, size_t endLine,
        size_t endCharPositionInLine, const std::string& message
    )>;

    /*
     * Convert a file URI (file:///c%3A/dir/file.gsc) to a path
     * @param uri URI
     * @return path, empty if the URI isn't a file URI
     */
    std::filesystem::path UriToPath(const std::string& uri);

    /*
     * Convert a path to a file URI
     * @param path path
     * @return URI
     */
    std::string PathToUri(const std::filesystem::path& path);

    /*
     * Directories where the scripts are searched, the paths of the #insert/#using/#include are relative to them.
     */
    struct SourceRoots {
        // roots for all the VMs: the folders of the editor
        std::vector<std::filesystem::path> common{};
        // roots of a VM (bo4 -> c:/.../bo4-source), they are used after the common ones
        // TODO: the user should be able to define them
        std::unordered_map<std::string, std::vector<std::filesystem::path>> perVm{};

        /*
         * Get the roots to use for a VM
         * @param vm name of the VM, empty if unknown
         * @return common roots, followed by the roots of the VM
         */
        std::vector<std::filesystem::path> Get(const std::string& vm) const;
    };

    // #insert path;, #using path; or #include path; in a document
    struct IncludeDirective {
        // true for #insert (exact path), false for #using/#include (the extension can be omitted)
        bool insert;
        std::string path;
        // position of the path (LSP, 0-based)
        size_t line;
        size_t startCharacter;
        size_t endCharacter;
    };

    // link from a range of the document (path of a directive, variable, ...) to its definition
    struct DefinitionLink {
        // range of the document used to find the definition (LSP, 0-based, in one line)
        size_t line;
        size_t startCharacter;
        size_t endCharacter;
        // file of the definition, empty for the document itself
        std::filesystem::path target;
        // range of the definition (LSP, 0-based, in one line)
        size_t targetLine;
        size_t targetStartCharacter;
        size_t targetEndCharacter;
    };

    // inlay hint showing the type of a variable after its name
    struct TypeHint {
        // position of the hint (LSP, 0-based)
        size_t line;
        size_t character;
        // text of the hint (": integer")
        std::string label;
    };

    struct TextDocument {
        std::string uri;
        std::string text;
        // AST of the last text, with the types of the nodes
        tool::gsc::ast::AstParseResult ast{};
        // directories where the scripts are searched for the #insert/#using/#include, before the directory of the
        // document
        std::vector<std::filesystem::path> roots{};
        // value of the constexpr (lowercase name -> text), computed on another AST to keep the nodes of the first one
        std::unordered_map<std::string, std::string> constexprValues{};
        // value of the constexpr(value) operators (line << 32 | column of the operator in the AST -> text)
        std::unordered_map<uint64_t, std::string> constEvalValues{};

        /*
         * Set the text of the document, parse it and report the diagnostics (preprocessor, syntax errors and type
         * warnings).
         */
        void SetText(std::string_view view, ErrorMsgHandler& errorHandler);

        /*
         * Find the smallest AST node at a position
         * @param line line, 0-based (LSP)
         * @param character column, 0-based (LSP)
         * @return node, null if there is no node at this position
         */
        tool::gsc::ast::AstNode* FindNodeAt(size_t line, size_t character);

        /*
         * Get the hints showing the type of the variables assigned in a range of lines. The hint is added to the first
         * assignment of a variable and to the assignments changing its type, nothing is shown for the unknown types.
         * @param startLine first line, 0-based (LSP)
         * @param endLine last line, 0-based (LSP)
         * @return hints, in the order of the source
         */
        std::vector<TypeHint> GetTypeHints(size_t startLine, size_t endLine);

        /*
         * Get the text (markdown) describing a node of the AST: its description, its types and, for a constexpr
         * (definition or use), its constant value.
         * @param node node of the AST of this document
         * @return text
         */
        std::string GetHoverText(const tool::gsc::ast::AstNode& node) const;

        /*
         * Get the directories used to find the files of the directives: the roots, then the directory of the document
         */
        std::vector<std::filesystem::path> GetSearchDirectories() const;

        /*
         * Find the #insert, #using and #include of the text of the document
         */
        std::vector<IncludeDirective> FindIncludeDirectives() const;

        /*
         * Find the file of a directive. The #insert use the exact path, the #using/#include can omit the extension: it
         * is the one of the document (a .csc document uses .csc files and a .gsc document uses .gsc files).
         * @param directive directive of this document
         * @return path of the file, nothing if it isn't found
         */
        std::optional<std::filesystem::path> ResolveInclude(const IncludeDirective& directive) const;

        /*
         * Get the definitions linked to a position of the document:
         * - the file of a path of a #insert/#using/#include
         * - the declaration of a variable or of a parameter (first assignment)
         * - the definition of a constexpr, in the document or in the file inserted with #insert
         * @param line line, 0-based (LSP)
         * @param character column, 0-based (LSP)
         * @return links, empty if there is no definition for this position
         */
        std::vector<DefinitionLink> GetDefinitions(size_t line, size_t character);
    };

    class LanguageServer {
      public:
        bool help{};
        const char* debugFile{};
        std::unordered_map<std::string, TextDocument> docs{};
        utils::OutFileCE df{};
        // directories of the scripts
        SourceRoots sourceRoots{};
        // name of the VM of the documents, empty if unknown
        std::string vm{};
        // the editor supports the definition links (with the range of the origin)
        bool definitionLinkSupport{};

        LanguageServer() = default;
        LanguageServer(const LanguageServer&) = delete;
        LanguageServer(LanguageServer&&) = delete;

        void OpenFile(JDocSub ev, ErrorMsgHandler& errorHandler);
        void ChangeFile(JDocSub ev, ErrorMsgHandler& errorHandler);
        void CloseFile(JDocSub textDocument);
        TextDocument* GetTextDocument(JDocSub textDocument);
        void WriteMessage(const JDoc& message);
        bool ReadMessage(std::string& body);
        void SendResponse(const JDocSub& id, core::config::RapidJsonGeneric&& result);
        void SendError(const JDocSub* id, lsp::JsonRPCError code, const std::string& message);
        void PublishEmptyDiagnostics(JDocSub textDocument);
        void RunLanguageServer();
        void DebugMessage(const char* type, const JDoc& message);
    };
} // namespace tool::vscode