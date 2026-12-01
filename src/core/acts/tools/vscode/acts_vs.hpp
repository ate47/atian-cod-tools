#pragma once

#include <core/config.hpp>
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
    };

    class LanguageServer {
      public:
        bool help{};
        const char* debugFile{};
        std::unordered_map<std::string, TextDocument> docs{};
        utils::OutFileCE df{};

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