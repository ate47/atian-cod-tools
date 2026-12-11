#pragma once
#include <tools/gsc/compiler/grammar/gscBaseVisitor.h>
#include <tools/gsc/compiler/grammar/gscLexer.h>
#include <tools/gsc/compiler/grammar/gscParser.h>
#include <tools/gsc/compiler/grammar/gscVisitor.h>
#include <core/preprocessor.hpp>

namespace tool::gsc::compiler {
    using namespace antlr4;
    using namespace antlr4::tree;

    constexpr ParseTreeType TREE_ERROR = ParseTreeType::ERROR;
    constexpr ParseTreeType TREE_RULE = ParseTreeType::RULE;
    constexpr ParseTreeType TREE_TERMINAL = ParseTreeType::TERMINAL;

    /*
     * Parse a script with the two stages strategy of ANTLR: the SLL prediction mode is used first, it is orders of
     * magnitude faster than the default one (LL) for this grammar (~0.7ms vs ~135ms for a 300 tokens script). It
     * stops at the first error, if the script has a syntax error (or an ambiguity SLL can't solve) it is parsed again
     * with the LL mode and the default error strategy, which reports the errors to the listener.
     * @param parser parser (gscParser or gscLegacyParser), it must use the token stream
     * @param tokens token stream
     * @param listener listener used to report the syntax errors
     * @return parse tree owned by the parser
     */
    template<typename ParserType>
    typename ParserType::ProgContext*
    ParseGscProg(ParserType& parser, CommonTokenStream& tokens, ANTLRErrorListener& listener) {
        parser.removeErrorListeners();
        parser.template getInterpreter<atn::ParserATNSimulator>()->setPredictionMode(atn::PredictionMode::SLL);
        parser.setErrorHandler(std::make_shared<BailErrorStrategy>());
        try {
            typename ParserType::ProgContext* prog{ parser.prog() };
            parser.addErrorListener(&listener);
            parser.setErrorHandler(std::make_shared<DefaultErrorStrategy>());
            return prog;
        } catch (const ParseCancellationException&) {
            // second stage
        }

        tokens.seek(0);
        parser.reset();
        parser.template getInterpreter<atn::ParserATNSimulator>()->setPredictionMode(atn::PredictionMode::LL);
        parser.setErrorHandler(std::make_shared<DefaultErrorStrategy>());
        parser.addErrorListener(&listener);
        return parser.prog();
    }

    struct InputInfo {
        core::preprocessor::StringContainer container{};

        Token* GetToken(ParseTree* tree) const {
            while (tree && tree->getTreeType() != TREE_TERMINAL && tree->children.size()) {
                tree = tree->children[0];
            }

            if (tree && tree->getTreeType() == TREE_TERMINAL) {
                return dynamic_cast<TerminalNode*>(tree)->getSymbol();
            }
            return nullptr;
        }
        void PrintLineMessage(core::logs::loglevel lvl, ParseTree* tree, const std::string& msg) const {
            Token* token = GetToken(tree);
            if (token) {
                container.PrintLineMessage(lvl, token->getLine(), token->getCharPositionInLine(), msg);
                return;
            }

            LOG_LVL(lvl, msg);
        }
    };
} // namespace tool::gsc::compiler

#define IS_RULE_TYPE(rule, index)                                                                                      \
    (rule && rule->getTreeType() == TREE_RULE && dynamic_cast<RuleContext*>(rule)->getRuleIndex() == index)
#define IS_TERMINAL_TYPE(term, index)                                                                                  \
    (term && term->getTreeType() == TREE_TERMINAL && dynamic_cast<TerminalNode*>(term)->getSymbol()->getType() == index)
#define IS_IDF(rule) (IS_RULE_TYPE((rule), gscParser::RuleIdf) || IS_TERMINAL_TYPE((rule), gscParser::IDENTIFIER))