#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>
#include <tools/gsc/gsc_opcodes.hpp>
#include <tools/gsc/compiler/gsc_compiler_grammar.hpp>
#include <algorithm>

namespace tool::gsc::ast {
    bool AstParseResult::HasErrors() const {
        for (const AstDiagnostic& diag : diagnostics) {
            if (diag.level == AST_DIAG_ERROR) {
                return true;
            }
        }
        return false;
    }

    namespace {
        using PT = antlr4::tree::ParseTree;
        using antlr4::tree::ParseTreeType;
        using antlr4::tree::TerminalNode;

        class AstErrorListener : public antlr4::BaseErrorListener {
            std::vector<AstDiagnostic>& m_diags;
            size_t m_count{};

          public:
            AstErrorListener(std::vector<AstDiagnostic>& diags) : m_diags(diags) {}

            size_t GetCount() const { return m_count; }

            void syntaxError(
                antlr4::Recognizer* recognizer, antlr4::Token* offendingSymbol, size_t line, size_t charPositionInLine,
                const std::string& msg, std::exception_ptr e
            ) override {
                m_count++;
                AstDiagnostic diag{};
                diag.level = AST_DIAG_ERROR;
                diag.loc.line = (uint32_t)line;
                diag.loc.column = (uint32_t)charPositionInLine;
                diag.loc.endLine = (uint32_t)line;
                diag.loc.endColumn = (uint32_t)charPositionInLine;
                if (offendingSymbol) {
                    diag.loc.endColumn += (uint32_t)(offendingSymbol->getText().size());
                }
                diag.message = msg;
                m_diags.emplace_back(std::move(diag));
            }
        };

        Location TokenLocation(const antlr4::Token* start, const antlr4::Token* stop) {
            Location loc{};
            if (!start) {
                return loc;
            }
            loc.line = (uint32_t)start->getLine();
            loc.column = (uint32_t)start->getCharPositionInLine();
            const antlr4::Token* end{ stop ? stop : start };
            loc.endLine = (uint32_t)end->getLine();
            size_t len{ end->getStopIndex() >= end->getStartIndex() ? end->getStopIndex() - end->getStartIndex() + 1
                                                                    : 0 };
            loc.endColumn = (uint32_t)(end->getCharPositionInLine() + len);
            return loc;
        }

        Location LocOf(PT* tree) {
            if (!tree) {
                return {};
            }
            Location loc{};
            // the error nodes (token of a syntax error) are terminals with the type ERROR
            TerminalNode* terminal{ tree->getTreeType() == ParseTreeType::TERMINAL ||
                                            tree->getTreeType() == ParseTreeType::ERROR
                                        ? dynamic_cast<TerminalNode*>(tree)
                                        : nullptr };
            if (terminal) {
                const antlr4::Token* sym{ terminal->getSymbol() };
                loc = TokenLocation(sym, sym);
            } else {
                antlr4::ParserRuleContext* ctx{ dynamic_cast<antlr4::ParserRuleContext*>(tree) };
                if (ctx) {
                    loc = TokenLocation(ctx->getStart(), ctx->getStop());
                }
            }

            if (!loc.line) {
                // no token (rule with a syntax error), use the children
                Location first{};
                Location last{};
                for (PT* child : tree->children) {
                    Location childLoc{ LocOf(child) };
                    if (!childLoc.line) {
                        continue;
                    }
                    if (!first.line) {
                        first = childLoc;
                    }
                    last = childLoc;
                }
                if (first.line) {
                    loc = first;
                    loc.endLine = last.endLine;
                    loc.endColumn = last.endColumn;
                }
            }

            // the end can't be before the start (empty rule after a syntax error)
            if (loc.line && std::tie(loc.endLine, loc.endColumn) < std::tie(loc.line, loc.column)) {
                loc.endLine = loc.line;
                loc.endColumn = loc.column;
            }
            return loc;
        }

        bool IsRule(PT* tree, size_t ruleIndex) {
            if (!tree || tree->getTreeType() != ParseTreeType::RULE) {
                return false;
            }
            antlr4::RuleContext* ctx{ dynamic_cast<antlr4::RuleContext*>(tree) };
            return ctx && ctx->getRuleIndex() == ruleIndex;
        }

        bool IsTerminal(PT* tree) { return tree && tree->getTreeType() == ParseTreeType::TERMINAL; }

        bool IsToken(PT* tree, size_t tokenType) {
            return IsTerminal(tree) && static_cast<TerminalNode*>(tree)->getSymbol()->getType() == tokenType;
        }

        bool IsIdf(PT* tree) { return IsRule(tree, gscParser::RuleIdf) || IsToken(tree, gscParser::IDENTIFIER); }

        // terminal with this exact text
        bool IsText(PT* tree, const char* text) { return IsTerminal(tree) && tree->getText() == text; }

        PT* Child(PT* tree, size_t idx);

        // true if the tree is missing or contains a syntax error (reported by the ANTLR listener)
        bool HasSyntaxError(PT* tree) {
            if (!tree || tree->getTreeType() == ParseTreeType::ERROR) {
                return true;
            }
            if (tree->getTreeType() != ParseTreeType::RULE) {
                return false;
            }
            antlr4::ParserRuleContext* ctx{ dynamic_cast<antlr4::ParserRuleContext*>(tree) };
            if (ctx && ctx->exception) {
                return true;
            }
            for (PT* child : tree->children) {
                if (child->getTreeType() == ParseTreeType::ERROR) {
                    return true;
                }
            }
            return false;
        }

        // find the range of the children between the open and close tokens, the close token can be missing
        void BodyRange(PT* tree, const char* open, const char* close, size_t& start, size_t& end) {
            start = IsText(Child(tree, 0), open) ? 1 : 0;
            end = tree->children.size();
            if (end > start && IsText(tree->children[end - 1], close)) {
                end--;
            }
        }

        PT* Child(PT* tree, size_t idx) {
            if (!tree || idx >= tree->children.size()) {
                return nullptr;
            }
            return tree->children[idx];
        }

        std::string UnescapeString(std::string_view node, size_t start) {
            if (node.length() <= start) {
                return {};
            }

            size_t end{ node.length() };

            // string val, remove delimiter
            if ((node[start] == '"' || node[start] == '\'') && node[node.length() - 1] == node[start]) {
                end--;
                start++;
            }

            std::string res{};
            res.reserve(end - start);

            for (size_t i = start; i < end; i++) {
                if (node[i] != '\\') {
                    res.push_back(node[i]);
                    continue;
                }

                i++;

                if (i >= end) {
                    break; // bad format, \ before the end
                }

                switch (node[i]) {
                case 'n':
                    res.push_back('\n');
                    break;
                case 't':
                    res.push_back('\t');
                    break;
                case 'r':
                    res.push_back('\r');
                    break;
                case 'b':
                    res.push_back('\b');
                    break;
                default:
                    res.push_back(node[i]);
                    break;
                }
            }
            return res;
        }

        class AstBuilder {
            std::vector<AstDiagnostic>& m_diags;

          public:
            AstBuilder(std::vector<AstDiagnostic>& diags) : m_diags(diags) {}

            void Error(PT* tree, const std::string& msg) { Report(AST_DIAG_ERROR, LocOf(tree), msg); }
            void Warning(PT* tree, const std::string& msg) { Report(AST_DIAG_WARNING, LocOf(tree), msg); }

            void Report(AstDiagnosticLevel level, const Location& loc, const std::string& msg) {
                AstDiagnostic diag{};
                diag.level = level;
                diag.loc = loc;
                diag.message = msg;
                m_diags.emplace_back(std::move(diag));
            }

            template<typename T>
            std::unique_ptr<T> Make(PT* tree) {
                std::unique_ptr<T> node{ std::make_unique<T>() };
                node->loc = LocOf(tree);
                return node;
            }

            ExprPtr MakeErrorExpr(PT* tree, const std::string& msg) {
                std::unique_ptr<AstErrorExpr> node{ Make<AstErrorExpr>(tree) };
                node->message = msg;
                return node;
            }

            std::unique_ptr<AstErrorStatement> MakeErrorStmt(PT* tree, const std::string& msg) {
                std::unique_ptr<AstErrorStatement> node{ Make<AstErrorStatement>(tree) };
                node->message = msg;
                return node;
            }

            /*
             * Expressions
             */

            ExprPtr BuildTerminal(TerminalNode* term) {
                const std::string text{ term->getText() };
                switch (term->getSymbol()->getType()) {
                case gscParser::IDENTIFIER: {
                    std::unique_ptr<AstIdentifier> node{ Make<AstIdentifier>(term) };
                    node->name = text;
                    return node;
                }
                case gscParser::UNDEFINED_VALUE:
                    return Make<AstUndefined>(term);
                case gscParser::BOOL_VALUE: {
                    std::unique_ptr<AstBool> node{ Make<AstBool>(term) };
                    node->value = text == "true";
                    return node;
                }
                case gscParser::FLOATVAL: {
                    std::unique_ptr<AstFloat> node{ Make<AstFloat>(term) };
                    node->value = std::strtof(text.c_str(), nullptr);
                    return node;
                }
                case gscParser::INTEGER10:
                case gscParser::INTEGER16:
                case gscParser::INTEGER8:
                case gscParser::INTEGER2: {
                    std::unique_ptr<AstInteger> node{ Make<AstInteger>(term) };
                    if (!ParseInteger(term->getSymbol()->getType(), text, node->value)) {
                        Error(term, std::format("Integer too large: {}", text));
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::STRING: {
                    std::unique_ptr<AstString> node{ Make<AstString>(term) };
                    node->value = UnescapeString(text, 0);
                    return node;
                }
                case gscParser::ISTRING: {
                    std::unique_ptr<AstIString> node{ Make<AstIString>(term) };
                    node->value = UnescapeString(text, 1);
                    return node;
                }
                case gscParser::HASHSTRING: {
                    std::unique_ptr<AstHashString> node{ Make<AstHashString>(term) };
                    if (text.empty()) {
                        Error(term, "Empty hash string");
                        return nullptr;
                    }
                    std::string typeName;
                    if (text[0] != '#' || (text.size() > 1 && text[1] == '"')) {
                        // basic hash
                        typeName = text.substr(0, 1);
                        node->value = UnescapeString(text, 1);
                    } else {
                        size_t start{ 2 };
                        while (start < text.size() && text[start] != '"') {
                            start++;
                        }
                        typeName = text.substr(1, start - 1);
                        node->value = UnescapeString(text, start);
                    }
                    node->typeChar = tool::gsc::opcode::MapVMHashTypeToChar(typeName.c_str());
                    if (!node->typeChar) {
                        Error(term, std::format("Unknown hash type: {}", typeName));
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::SCR_HASH: {
                    // #name is the same as s"name"
                    std::unique_ptr<AstHashString> node{ Make<AstHashString>(term) };
                    node->typeChar = tool::gsc::opcode::MapVMHashTypeToChar("s");
                    node->value = text.substr(1);
                    return node;
                }
                case gscParser::ANIMTREE_IDENTIFIER: {
                    std::unique_ptr<AstAnimTree> node{ Make<AstAnimTree>(term) };
                    node->name = text.substr(1);
                    return node;
                }
                }

                Error(term, std::format("Unhandled terminal: {}", text));
                return nullptr;
            }

            /*
             * Parse an integer token (the negative numbers are tokens).
             * The decimal numbers should fit in a signed 64 bits integer, the numbers in the other bases are bit
             * patterns and can use all the 64 bits (0xFFFFFFFFFFFFFFFF = -1).
             * @return false if the number is too large
             */
            static bool ParseInteger(size_t tokenType, const std::string& text, int64_t& out) {
                bool neg{ !text.empty() && text[0] == '-' };
                const char* digits{ text.c_str() + (neg ? 1 : 0) };
                const char* start{ digits };
                int base{ 10 };
                switch (tokenType) {
                case gscParser::INTEGER16:
                    start = digits + 2;
                    base = 16;
                    break;
                case gscParser::INTEGER8:
                    start = digits + 1;
                    base = 8;
                    break;
                case gscParser::INTEGER2:
                    start = digits + 2;
                    base = 2;
                    break;
                default:
                    break;
                }

                errno = 0;
                uint64_t val{ std::strtoull(start, nullptr, base) };
                if (errno == ERANGE) {
                    return false;
                }
                // the smallest integer can only be written with its sign
                if (base == 10 && val > (uint64_t)INT64_MAX + (neg ? 1 : 0)) {
                    return false;
                }
                out = (int64_t)(neg ? (0 - val) : val);
                return true;
            }

            bool BuildExprList(PT* list, std::vector<ExprPtr>& out) {
                bool ok{ true };
                if (!list) {
                    return false;
                }
                for (PT* child : list->children) {
                    if (child->getTreeType() == ParseTreeType::TERMINAL) {
                        continue; // ','
                    }
                    ExprPtr e{ BuildExpr(child) };
                    if (!e) {
                        ok = false;
                        continue;
                    }
                    out.emplace_back(std::move(e));
                }
                return ok;
            }

            ExprPtr BuildBinary(PT* rule) {
                std::unique_ptr<AstBinary> node{ Make<AstBinary>(rule) };
                const std::string opText{ Child(rule, 1)->getText() };
                std::optional<AstBinaryOp> op{ magic_enum::enum_cast<AstBinaryOp>(opText) };
                if (!op) {
                    Error(Child(rule, 1), std::format("Unhandled operator: {}", opText));
                    return nullptr;
                }
                node->op = *op;
                node->opLoc = LocOf(Child(rule, 1));
                node->left = BuildExpr(Child(rule, 0));
                node->right = BuildExpr(Child(rule, 2));
                if (!node->left || !node->right) {
                    return nullptr;
                }
                return node;
            }

            ExprPtr BuildCall(PT* rule) {
                if (rule->children.size() == 1) {
                    return BuildExpr(rule->children[0]);
                }
                std::unique_ptr<AstCall> node{ Make<AstCall>(rule) };

                size_t idx{};
                PT* first{ Child(rule, idx) };
                if (first && first->getTreeType() == ParseTreeType::RULE &&
                    !IsRule(first, gscParser::RuleFunction_component)) {
                    node->self = BuildExpr(first);
                    if (!node->self) {
                        return nullptr;
                    }
                    idx++;
                }
                PT* mod{ Child(rule, idx) };
                if (IsTerminal(mod)) {
                    const std::string text{ mod->getText() };
                    node->modifierLoc = LocOf(mod);
                    if (text == "thread") {
                        node->modifier = CALLMOD_THREAD;
                    } else if (text == "childthread" || text == "threadendon") { // old compatibility
                        node->modifier = CALLMOD_CHILDTHREAD;
                    } else if (text == "builtin") {
                        node->modifier = CALLMOD_BUILTIN;
                    } else {
                        Error(mod, std::format("Unknown call modifier {}", text));
                        return nullptr;
                    }
                    idx++;
                }

                PT* comp{ Child(rule, idx) };
                if (!IsRule(comp, gscParser::RuleFunction_component)) {
                    Error(comp ? comp : rule, "Not a function component");
                    return nullptr;
                }
                node->targetLoc = LocOf(comp);

                PT* params{ Child(rule, rule->children.size() - 2) };
                if (!IsRule(params, gscParser::RuleExpression_list)) {
                    Error(params ? params : rule, "Not a params list");
                    return nullptr;
                }
                node->argsLoc = LocOf(params);

                switch (comp->children.size()) {
                case 1:
                    node->targetKind = CALLTARGET_NAME;
                    node->name = comp->children[0]->getText();
                    break;
                case 3:
                    node->targetKind = CALLTARGET_NAME;
                    node->nsp = comp->children[0]->getText();
                    node->nspIsPath = IsToken(comp->children[0], gscParser::PATH);
                    node->name = comp->children[2]->getText();
                    break;
                case 5:
                    node->targetKind = CALLTARGET_POINTER;
                    node->pointer = BuildExpr(comp->children[2]);
                    if (!node->pointer) {
                        return nullptr;
                    }
                    break;
                case 7:
                    node->targetKind = CALLTARGET_CLASS_POINTER;
                    node->pointer = BuildExpr(comp->children[2]);
                    node->name = comp->children[6]->getText();
                    if (!node->pointer) {
                        return nullptr;
                    }
                    break;
                default:
                    Error(comp, std::format("Function call not implemented {}", comp->getText()));
                    return nullptr;
                }

                if (!BuildExprList(params, node->args)) {
                    return nullptr;
                }
                return node;
            }

            /*
             * Check that the tree of an expression can be assigned (identifier, member or index). The grammar parses
             * any expression to avoid looking at the whole left side to find the operator, so it is checked here.
             * @return true if the tree can be assigned, otherwise an error is reported
             */
            bool CheckAssignable(PT* tree) {
                PT* cur{ tree };
                while (cur) {
                    if (cur->getTreeType() == ParseTreeType::TERMINAL) {
                        // identifier
                        if (static_cast<TerminalNode*>(cur)->getSymbol()->getType() == gscParser::IDENTIFIER) {
                            return true;
                        }
                        break;
                    }
                    antlr4::RuleContext* rule{ dynamic_cast<antlr4::RuleContext*>(cur) };
                    if (!rule) {
                        break;
                    }
                    size_t index{ rule->getRuleIndex() };
                    if (index == gscParser::RuleExpression13 && cur->children.size() > 1) {
                        // member/index (not a call)
                        for (PT* child : cur->children) {
                            if (IsRule(child, gscParser::RuleFunction_component)) {
                                Error(tree, "A function call can't be assigned");
                                return false;
                            }
                        }
                        return true;
                    }
                    if (index == gscParser::RuleExpression15 || cur->children.size() != 1) {
                        break;
                    }
                    cur = cur->children[0];
                }
                Error(tree, std::format("Invalid assignment target: {}", tree->getText()));
                return false;
            }

            ExprPtr BuildLeftValue(PT* rule) {
                if (rule->children.size() == 1) {
                    return BuildExpr(rule->children[0]);
                }
                PT* objectTree{ Child(rule, 0) };
                PT* opTree{ Child(rule, 1) };

                if (!objectTree || objectTree->getTreeType() != ParseTreeType::RULE || !IsTerminal(opTree)) {
                    Error(rule, std::format("Unknown lvalue tree type: {}", rule->getText()));
                    return nullptr;
                }
                const std::string op{ opTree->getText() };

                if (op == "." || op == "?.") {
                    std::unique_ptr<AstMember> node{ Make<AstMember>(rule) };
                    node->safe = op == "?.";
                    node->object = BuildExpr(objectTree);
                    if (!node->object) {
                        return nullptr;
                    }
                    PT* field{ Child(rule, 2) };
                    if (IsIdf(field)) {
                        node->field = field->getText();
                        node->fieldLoc = LocOf(field);
                    } else {
                        node->fieldExpr = BuildExpr(Child(rule, 3));
                        if (!node->fieldExpr) {
                            return nullptr;
                        }
                        node->fieldLoc = LocOf(Child(rule, 3));
                    }
                    return node;
                }
                if (op == "[") {
                    std::unique_ptr<AstIndex> node{ Make<AstIndex>(rule) };
                    node->object = BuildExpr(objectTree);
                    node->index = BuildExpr(Child(rule, 2));
                    if (!node->object || !node->index) {
                        return nullptr;
                    }
                    return node;
                }
                Error(rule, std::format("Unknown left value type: {}", op));
                return nullptr;
            }

            ExprPtr BuildFunctionRef(PT* rule) {
                std::unique_ptr<AstFunctionRef> node{ Make<AstFunctionRef>(rule) };
                size_t size{ rule->children.size() };

                if (size == 7) {
                    // @nsp<path>::func
                    node->kind = FUNCREF_LAZY;
                    node->nsp = rule->children[1]->getText();
                    node->path = rule->children[3]->getText();
                    node->name = rule->children[6]->getText();
                    return node;
                }
                if (size == 4) {
                    // &nsp::func
                    node->kind = FUNCREF_NAMESPACE;
                    node->nsp = rule->children[1]->getText();
                    node->name = rule->children[3]->getText();
                    return node;
                }
                if (size == 2) {
                    PT* target{ rule->children[1] };
                    if (IsIdf(target) || (IsRule(target, gscParser::RuleRef_target) && IsIdf(Child(target, 0)) &&
                                          target->children.size() == 1)) {
                        node->kind = FUNCREF_LOCAL;
                        node->name = target->getText();
                        return node;
                    }
                    node->kind = FUNCREF_LVALUE;
                    node->target = BuildExpr(target);
                    if (!node->target) {
                        return nullptr;
                    }
                    return node;
                }
                Error(rule, std::format("Unknown function ref: {}", rule->getText()));
                return nullptr;
            }

            // build an expression, an error node is returned if the expression can't be built
            ExprPtr BuildExpr(PT* tree) {
                if (HasSyntaxError(tree)) {
                    return MakeErrorExpr(tree, "Syntax error");
                }
                ExprPtr res{ BuildExprImpl(tree) };
                if (!res) {
                    return MakeErrorExpr(tree, "Invalid expression");
                }
                return res;
            }

            ExprPtr BuildExprImpl(PT* tree) {
                if (tree->getTreeType() == ParseTreeType::TERMINAL) {
                    return BuildTerminal(static_cast<TerminalNode*>(tree));
                }

                antlr4::RuleContext* rule{ dynamic_cast<antlr4::RuleContext*>(tree) };
                if (!rule) {
                    Error(tree, "Unknown tree type");
                    return nullptr;
                }

                switch (rule->getRuleIndex()) {
                case gscParser::RuleExpression: {
                    if (tree->children.size() == 1) {
                        return BuildExpr(tree->children[0]);
                    }
                    if (tree->children.size() == 3) {
                        // target op value
                        std::unique_ptr<AstAssign> node{ Make<AstAssign>(tree) };
                        node->op = tree->children[1]->getText();
                        node->opLoc = LocOf(tree->children[1]);
                        if (!CheckAssignable(tree->children[0])) {
                            return nullptr;
                        }
                        node->target = BuildExpr(tree->children[0]);
                        node->value = BuildExpr(tree->children[2]);
                        if (!node->target || !node->value) {
                            return nullptr;
                        }
                        return node;
                    }
                    if (tree->children.size() == 5) {
                        std::unique_ptr<AstTernary> node{ Make<AstTernary>(tree) };
                        node->cond = BuildExpr(tree->children[0]);
                        node->onTrue = BuildExpr(tree->children[2]);
                        node->onFalse = BuildExpr(tree->children[4]);
                        if (!node->cond || !node->onTrue || !node->onFalse) {
                            return nullptr;
                        }
                        return node;
                    }
                    Error(tree, std::format("Unknown expression: {}", tree->getText()));
                    return nullptr;
                }
                case gscParser::RuleExpression0:
                case gscParser::RuleExpression1:
                case gscParser::RuleExpression2:
                case gscParser::RuleExpression3:
                case gscParser::RuleExpression4:
                case gscParser::RuleExpression5:
                case gscParser::RuleExpression6:
                case gscParser::RuleExpression7:
                case gscParser::RuleExpression8:
                case gscParser::RuleExpression9:
                case gscParser::RuleExpression10:
                case gscParser::RuleExpression11: {
                    if (tree->children.size() == 1) {
                        return BuildExpr(tree->children[0]);
                    }
                    if (tree->children.size() == 3) {
                        return BuildBinary(tree);
                    }
                    Error(tree, std::format("Unknown expression, excepted 3 children: {}", tree->getText()));
                    return nullptr;
                }
                case gscParser::RuleExpression12: {
                    if (tree->children.size() == 1) {
                        return BuildExpr(tree->children[0]);
                    }
                    if (tree->children.size() >= 3) {
                        // exp is [not] type
                        if (!IsText(tree->children[1], "is")) {
                            Error(tree, std::format("Unknown unary expression: {}", tree->getText()));
                            return nullptr;
                        }
                        std::unique_ptr<AstIs> node{ Make<AstIs>(tree) };
                        node->value = BuildExpr(Child(tree, 0));
                        if (!node->value) {
                            return nullptr;
                        }
                        node->negate = tree->children.size() >= 4 && tree->children[2]->getText() == "not";
                        PT* type{ tree->children.back() };
                        node->typeName = type->getText();
                        node->typeLoc = LocOf(type);
                        return node;
                    }
                    if (IsTerminal(tree->children[0])) {
                        // ++/--/~/! exp
                        const std::string op{ tree->children[0]->getText() };
                        if (op == "++" || op == "--") {
                            std::unique_ptr<AstIncDec> node{ Make<AstIncDec>(tree) };
                            node->increment = op == "++";
                            node->prefix = true;
                            if (!CheckAssignable(tree->children[1])) {
                                return nullptr;
                            }
                            node->target = BuildExpr(tree->children[1]);
                            if (!node->target) {
                                return nullptr;
                            }
                            return node;
                        }
                        if (op == "!" || op == "~") {
                            std::unique_ptr<AstUnary> node{ Make<AstUnary>(tree) };
                            node->op = op;
                            node->operand = BuildExpr(tree->children[1]);
                            if (!node->operand) {
                                return nullptr;
                            }
                            return node;
                        }
                        Error(tree->children[0], std::format("Unhandled operator: {}", op));
                        return nullptr;
                    }
                    // exp ++/--
                    const std::string op{ tree->children[1]->getText() };
                    if (op != "++" && op != "--") {
                        Error(tree->children[1], std::format("Unhandled operator: {}", op));
                        return nullptr;
                    }
                    std::unique_ptr<AstIncDec> node{ Make<AstIncDec>(tree) };
                    node->increment = op == "++";
                    node->prefix = false;
                    if (!CheckAssignable(tree->children[0])) {
                        return nullptr;
                    }
                    node->target = BuildExpr(tree->children[0]);
                    if (!node->target) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleExpression13: {
                    if (tree->children.size() == 1) {
                        return BuildExpr(tree->children[0]);
                    }
                    for (PT* child : tree->children) {
                        if (IsRule(child, gscParser::RuleFunction_component)) {
                            return BuildCall(tree);
                        }
                    }
                    return BuildLeftValue(tree);
                }
                case gscParser::RuleConst_expr:
                case gscParser::RuleConst_expr_static:
                case gscParser::RuleNumber:
                case gscParser::RuleIdf:
                    if (tree->children.size() == 1) {
                        return BuildExpr(tree->children[0]);
                    }
                    Error(tree, std::format("Unknown expression: {}", tree->getText()));
                    return nullptr;
                case gscParser::RuleExpression15:
                    // '(' expression ')'
                    return BuildExpr(Child(tree, 1));
                case gscParser::RuleConstexpr_expr: {
                    // 'constexpr' '(' expression ')'
                    std::unique_ptr<AstConstEval> node{ Make<AstConstEval>(tree) };
                    node->value = BuildExpr(Child(tree, 2));
                    if (!node->value) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleRef_target:
                    return BuildLeftValue(tree);
                case gscParser::RuleVector_value: {
                    std::unique_ptr<AstVector> node{ Make<AstVector>(tree) };
                    node->x = BuildExpr(Child(tree, 1));
                    node->y = BuildExpr(Child(tree, 3));
                    node->z = BuildExpr(Child(tree, 5));
                    if (!node->x || !node->y || !node->z) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleArray_def: {
                    std::unique_ptr<AstArray> node{ Make<AstArray>(tree) };
                    bool ok{ true };
                    // '[' ((expression ':')? expression ( ',' (expression ':')? expression)* (',')?)? ']'
                    for (size_t i = 1; i + 1 < tree->children.size();) {
                        AstKeyValue kv{};
                        bool hasKey{ IsText(Child(tree, i + 1), ":") };
                        if (hasKey) {
                            kv.key = BuildExpr(tree->children[i]);
                            kv.value = BuildExpr(Child(tree, i + 2));
                            i += 3;
                        } else {
                            kv.value = BuildExpr(tree->children[i]);
                            i++;
                        }
                        if (!kv.value || (hasKey && !kv.key)) {
                            ok = false;
                        }
                        node->items.emplace_back(std::move(kv));
                        i++; // ',' or ']'
                    }
                    if (!ok) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleStruct_def: {
                    std::unique_ptr<AstStruct> node{ Make<AstStruct>(tree) };
                    bool ok{ true };
                    // '{' (expression ':' expression (',' expression ':' expression)* (',')?)? '}'
                    for (size_t i = 1; i + 1 < tree->children.size();) {
                        AstKeyValue kv{};
                        kv.key = BuildExpr(tree->children[i]);
                        kv.value = BuildExpr(Child(tree, i + 2));
                        if (!kv.key || !kv.value) {
                            ok = false;
                        }
                        node->items.emplace_back(std::move(kv));
                        i += 3; // key ':' value
                        i++;    // ',' or '}'
                    }
                    if (!ok) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleClass_init: {
                    std::unique_ptr<AstClassInit> node{ Make<AstClassInit>(tree) };
                    node->name = Child(tree, 1)->getText();
                    for (size_t i = 3; i + 1 < tree->children.size(); i += 2) {
                        ExprPtr arg{ BuildExpr(tree->children[i]) };
                        if (!arg) {
                            return nullptr;
                        }
                        node->args.emplace_back(std::move(arg));
                    }
                    return node;
                }
                case gscParser::RuleFunction_ref:
                    return BuildFunctionRef(tree);
                case gscParser::RuleAnim_ref: {
                    std::unique_ptr<AstAnimRef> node{ Make<AstAnimRef>(tree) };
                    if (tree->children.size() > 2) {
                        node->tree = Child(tree, 1)->getText();
                        node->anim = Child(tree, 3)->getText();
                    } else {
                        node->anim = Child(tree, 1)->getText();
                    }
                    return node;
                }
                case gscParser::RuleData_ref:
                    Error(tree, "Data refs are not supported");
                    return nullptr;
                case gscParser::RuleFunction:
                    return BuildFunction(tree);
                }

                Error(tree, std::format("Unhandled expression rule: {} ({})", tree->getText(), rule->getRuleIndex()));
                return nullptr;
            }

            /*
             * Statements
             */

            bool BuildStatements(PT* tree, size_t start, size_t end, std::vector<StmtPtr>& out) {
                for (size_t i = start; i < end; i++) {
                    PT* child{ tree->children[i] };
                    if (IsRule(child, gscParser::RuleStatement)) {
                        out.emplace_back(BuildStatement(child));
                    } else if (!IsTerminal(child)) {
                        // syntax error already reported by the parser
                        out.emplace_back(MakeErrorStmt(child, "Syntax error"));
                    }
                }
                return true;
            }

            std::unique_ptr<AstBlock> BuildBlock(PT* tree) {
                if (!IsRule(tree, gscParser::RuleStatement_block)) {
                    Error(tree, "Bad block");
                    return nullptr;
                }
                std::unique_ptr<AstBlock> block{ Make<AstBlock>(tree) };
                size_t start;
                size_t end;
                BodyRange(tree, "{", "}", start, end);
                BuildStatements(tree, start, end, block->stmts);
                return block;
            }

            // build a statement, an error node is returned if the statement can't be built
            StmtPtr BuildStatement(PT* tree) {
                // blocks are built with their errors
                bool block{ IsRule(tree, gscParser::RuleStatement_block) ||
                            IsRule(tree, gscParser::RuleStatement_dev_block) };
                if (!block && HasSyntaxError(tree)) {
                    return MakeErrorStmt(tree, "Syntax error");
                }
                StmtPtr res{ BuildStatementImpl(tree) };
                if (!res) {
                    return MakeErrorStmt(tree, "Invalid statement");
                }
                return res;
            }

            StmtPtr BuildStatementImpl(PT* tree) {
                if (!tree) {
                    return nullptr;
                }
                if (IsRule(tree, gscParser::RuleStatement)) {
                    // [label ':'] statement
                    PT* inner{ tree->children.back() };
                    StmtPtr stmt{ BuildStatement(inner) };
                    if (!stmt) {
                        return nullptr;
                    }
                    if (tree->children.size() > 1) {
                        stmt->label = tree->children[0]->getText();
                        stmt->labelLoc = LocOf(tree->children[0]);
                    }
                    stmt->loc = LocOf(tree);
                    return stmt;
                }

                antlr4::RuleContext* rule{ dynamic_cast<antlr4::RuleContext*>(tree) };

                if (!rule) {
                    Error(tree, "Not a statement");
                    return nullptr;
                }

                switch (rule->getRuleIndex()) {
                case gscParser::RuleStatement_block:
                    return BuildBlock(tree);
                case gscParser::RuleStatement_dev_block: {
                    std::unique_ptr<AstDevBlock> node{ Make<AstDevBlock>(tree) };
                    size_t start;
                    size_t end;
                    BodyRange(tree, "/#", "#/", start, end);
                    BuildStatements(tree, start, end, node->stmts);
                    return node;
                }
                case gscParser::RuleStatement_if: {
                    std::unique_ptr<AstIf> node{ Make<AstIf>(tree) };
                    node->cond = BuildExpr(Child(tree, 2));
                    node->onTrue = BuildStatement(Child(tree, 4));
                    if (tree->children.size() > 5) {
                        node->onFalse = BuildStatement(Child(tree, 6));
                        if (!node->onFalse) {
                            return nullptr;
                        }
                    }
                    if (!node->cond || !node->onTrue) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleStatement_while: {
                    std::unique_ptr<AstWhile> node{ Make<AstWhile>(tree) };
                    node->cond = BuildExpr(Child(tree, 2));
                    node->body = BuildStatement(Child(tree, 4));
                    if (!node->cond || !node->body) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleStatement_dowhile: {
                    std::unique_ptr<AstDoWhile> node{ Make<AstDoWhile>(tree) };
                    node->body = BuildStatement(Child(tree, 1));
                    node->cond = BuildExpr(Child(tree, 4));
                    if (!node->cond || !node->body) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleStatement_for: {
                    std::unique_ptr<AstFor> node{ Make<AstFor>(tree) };
                    ExprPtr* parts[3]{ &node->init, &node->cond, &node->step };
                    size_t part{};
                    bool ok{ true };
                    // 'for' '(' expression? ';' expression? ';' expression? ')' statement
                    for (size_t i = 2; i + 1 < tree->children.size(); i++) {
                        PT* child{ tree->children[i] };
                        if (IsTerminal(child)) {
                            if (child->getText() == ";") {
                                part++;
                                continue;
                            }
                            break; // ')'
                        }
                        if (part >= 3) {
                            Error(child, "Bad for statement");
                            return nullptr;
                        }
                        *parts[part] = BuildExpr(child);
                        if (!*parts[part]) {
                            ok = false;
                        }
                    }
                    node->body = BuildStatement(tree->children.back());
                    if (!node->body || !ok) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleStatement_foreach: {
                    std::unique_ptr<AstForeach> node{ Make<AstForeach>(tree) };
                    if (IsText(Child(tree, 3), ",")) {
                        node->key = tree->children[2]->getText();
                        node->keyLoc = LocOf(tree->children[2]);
                        node->value = tree->children[4]->getText();
                        node->valueLoc = LocOf(tree->children[4]);
                    } else {
                        node->value = tree->children[2]->getText();
                        node->valueLoc = LocOf(tree->children[2]);
                    }
                    node->iterable = BuildExpr(tree->children[tree->children.size() - 3]);
                    node->body = BuildStatement(tree->children.back());
                    if (!node->iterable || !node->body) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleStatement_switch:
                    return BuildSwitch(tree);
                case gscParser::RuleStatement_inst:
                    return BuildStatementInst(tree);
                case gscParser::RuleNop_def: {
                    std::unique_ptr<AstNop> node{ Make<AstNop>(tree) };
                    if (tree->children.size() > 1) {
                        node->count = BuildExpr(Child(tree, 2));
                        if (!node->count) {
                            return nullptr;
                        }
                    }
                    return node;
                }
                case gscParser::RuleDevop_def: {
                    std::unique_ptr<AstDevOp> node{ Make<AstDevOp>(tree) };
                    node->value = BuildExpr(Child(tree, 2));
                    if (!node->value) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleArray_unpack: {
                    std::unique_ptr<AstArrayUnpack> node{ Make<AstArrayUnpack>(tree) };
                    for (size_t i = 1; i < tree->children.size(); i++) {
                        PT* child{ tree->children[i] };
                        if (IsText(child, "]")) {
                            break;
                        }
                        if (IsToken(child, gscParser::IDENTIFIER)) {
                            AstNamedLoc named{};
                            named.name = child->getText();
                            named.loc = LocOf(child);
                            node->names.emplace_back(std::move(named));
                        }
                    }
                    node->value = BuildExpr(tree->children.back());
                    if (!node->value) {
                        return nullptr;
                    }
                    return node;
                }
                case gscParser::RuleOperator_inst:
                    return BuildOperator(tree);
                }

                Error(tree, std::format("Unhandled statement rule: {} ({})", tree->getText(), rule->getRuleIndex()));
                return nullptr;
            }

            StmtPtr BuildSwitch(PT* tree) {
                std::unique_ptr<AstSwitch> node{ Make<AstSwitch>(tree) };
                node->value = BuildExpr(Child(tree, 2));
                bool ok{ node->value != nullptr };

                // 'switch' '(' expression ')' '{' (('case' const_expr | 'default') ':' (statement)*)+ '}'
                size_t end{ tree->children.size() - 1 };
                for (size_t i = 5; i < end;) {
                    PT* head{ tree->children[i] };
                    const std::string caseType{ head->getText() };
                    AstSwitchCase c{};
                    c.loc = LocOf(head);

                    if (caseType == "case") {
                        c.value = BuildExpr(Child(tree, i + 1));
                        if (!c.value) {
                            ok = false;
                        }
                        i += 3; // 'case' const_expr ':'
                    } else if (caseType == "default") {
                        c.isDefault = true;
                        i += 2; // 'default' ':'
                    } else {
                        Error(head, std::format("Unknown case type: {}", caseType));
                        return nullptr;
                    }

                    size_t start{ i };
                    while (i < end && IsRule(tree->children[i], gscParser::RuleStatement)) {
                        i++;
                    }
                    if (!BuildStatements(tree, start, i, c.stmts)) {
                        ok = false;
                    }
                    node->cases.emplace_back(std::move(c));
                }

                if (!ok) {
                    return nullptr;
                }
                return node;
            }

            StmtPtr BuildOperator(PT* tree) {
                std::unique_ptr<AstOperator> node{ Make<AstOperator>(tree) };
                node->opName = tree->children[0]->getText();

                if (node->opName == "break") {
                    node->op = OPERATOR_BREAK;
                } else if (node->opName == "continue") {
                    node->op = OPERATOR_CONTINUE;
                } else if (node->opName == "goto") {
                    node->op = OPERATOR_GOTO;
                } else if (node->opName == "return") {
                    node->op = OPERATOR_RETURN;
                } else if (node->opName == "wait") {
                    node->op = OPERATOR_WAIT;
                } else if (node->opName == "jumpdev") {
                    node->op = OPERATOR_JUMPDEV;
                } else {
                    Error(tree, std::format("Unknown operator type {}", node->opName));
                    return nullptr;
                }

                if (tree->children.size() > 1) {
                    PT* arg{ tree->children[1] };
                    if (IsToken(arg, gscParser::IDENTIFIER)) {
                        // the grammar matches 'IDENTIFIER' before 'expression'
                        node->hasTarget = true;
                        node->target = arg->getText();
                        node->targetLoc = LocOf(arg);
                    }
                    if (node->op == OPERATOR_RETURN || node->op == OPERATOR_WAIT || !node->hasTarget) {
                        node->value = BuildExpr(arg);
                        if (!node->value) {
                            return nullptr;
                        }
                    }
                }
                return node;
            }

            StmtPtr BuildStatementInst(PT* tree) {
                if (tree->children.size() == 1) {
                    // empty instruction
                    return Make<AstBlock>(tree);
                }
                PT* inst{ tree->children[0] };

                if (IsRule(inst, gscParser::RuleOperator_inst) || IsRule(inst, gscParser::RuleStatement_dowhile) ||
                    IsRule(inst, gscParser::RuleNop_def) || IsRule(inst, gscParser::RuleDevop_def) ||
                    IsRule(inst, gscParser::RuleArray_unpack)) {
                    return BuildStatement(inst);
                }

                std::unique_ptr<AstExprStmt> node{ Make<AstExprStmt>(tree) };
                node->expr = BuildExpr(inst);
                if (!node->expr) {
                    return nullptr;
                }
                return node;
            }

            /*
             * Top level
             */

            std::unique_ptr<AstFunction> BuildFunction(PT* tree) {
                if (HasSyntaxError(tree)) {
                    return nullptr;
                }
                std::unique_ptr<AstFunction> node{ Make<AstFunction>(tree) };

                size_t paramIdx{ tree->children.size() };
                for (size_t i = 0; i < tree->children.size(); i++) {
                    if (IsRule(tree->children[i], gscParser::RuleParam_list)) {
                        paramIdx = i;
                        break;
                    }
                }
                if (paramIdx >= tree->children.size() || paramIdx < 1) {
                    Error(tree, std::format("Bad function params declaration {}", tree->getText()));
                    return nullptr;
                }

                PT* blockTree{ tree->children.back() };
                if (!IsRule(blockTree, gscParser::RuleStatement_block)) {
                    Error(tree, std::format("Bad function block declaration {}", tree->getText()));
                    return nullptr;
                }
                node->arrow = tree->children.size() >= 2 && IsText(tree->children[tree->children.size() - 2], "=>");

                // modifiers + name, the '(' is before the params
                for (size_t i = 0; i + 1 < paramIdx; i++) {
                    PT* mod{ tree->children[i] };

                    if (IsRule(mod, gscParser::RuleDetour_info)) {
                        node->isDetour = true;
                        node->detourLoc = LocOf(mod);
                        if (mod->children.size() != 2) {
                            // function detour: detour nsp<path>::func
                            node->detourNsp = Child(mod, 1)->getText();
                            node->detourScript = Child(mod, 3)->getText();
                            node->detourFunc = Child(mod, 6)->getText();
                        } else {
                            // builtin detour: detour func
                            node->detourFunc = Child(mod, 1)->getText();
                        }
                        continue;
                    }

                    if (!IsTerminal(mod)) {
                        Error(mod, "Bad function modifier");
                        return nullptr;
                    }

                    const std::string txt{ mod->getText() };

                    if (IsToken(mod, gscParser::IDENTIFIER) && i + 2 == paramIdx) {
                        node->name = txt;
                        node->nameLoc = LocOf(mod);
                    } else if (txt == "private") {
                        node->isPrivate = true;
                    } else if (txt == "autoexec") {
                        node->isAutoexec = true;
                        if (IsText(Child(tree, i + 1), "(")) {
                            node->autoexecOrder = BuildExpr(Child(tree, i + 2));
                            if (!node->autoexecOrder) {
                                return nullptr;
                            }
                            i += 3; // '(' number ')'
                        }
                    } else if (txt == "event_handler") {
                        node->isEventHandler = true;
                        PT* ev{ Child(tree, i + 2) };
                        if (!IsTerminal(ev)) {
                            Error(ev ? ev : mod, "Bad event handler name");
                            return nullptr;
                        }
                        node->eventName = ev->getText();
                        node->eventLoc = LocOf(ev);
                        i += 3; // '[' IDENTIFIER ']'
                    }
                    // 'function' keyword is ignored
                }

                // params
                bool ok{ true };
                for (PT* child : tree->children[paramIdx]->children) {
                    if (!IsRule(child, gscParser::RuleParam_val)) {
                        continue; // ','
                    }
                    if (HasSyntaxError(child)) {
                        ok = false;
                        continue;
                    }
                    AstParam param{};
                    param.loc = LocOf(child);

                    if (IsText(Child(child, 0), "...")) {
                        param.vararg = true;
                    } else {
                        size_t idx{};
                        if (!IsToken(child->children[0], gscParser::IDENTIFIER) &&
                            !IsRule(child->children[0], gscParser::RuleIdf)) {
                            param.modifier = child->children[0]->getText()[0];
                            idx++;
                        }
                        PT* nameTree{ Child(child, idx) };
                        if (!nameTree) {
                            Error(child, "Bad param declaration");
                            ok = false;
                            continue;
                        }
                        param.name = nameTree->getText();
                        param.nameLoc = LocOf(nameTree);
                        if (IsText(Child(child, idx + 1), "=")) {
                            param.defaultValue = BuildExpr(Child(child, idx + 2));
                            if (!param.defaultValue) {
                                ok = false;
                            }
                        }
                    }
                    node->params.emplace_back(std::move(param));
                }

                node->body = BuildBlock(blockTree);
                if (!node->body || !ok) {
                    return nullptr;
                }
                return node;
            }

            std::unique_ptr<AstClassDef> BuildClassDef(PT* tree) {
                if (HasSyntaxError(tree)) {
                    return nullptr;
                }
                std::unique_ptr<AstClassDef> node{ Make<AstClassDef>(tree) };
                node->name = Child(tree, 1)->getText();
                node->nameLoc = LocOf(Child(tree, 1));

                size_t idx{ 2 };
                if (IsText(Child(tree, idx), ":")) {
                    while (idx < tree->children.size() && !IsText(tree->children[idx], "{")) {
                        if (IsToken(tree->children[idx], gscParser::IDENTIFIER)) {
                            node->parents.emplace_back(tree->children[idx]->getText());
                        }
                        idx++;
                    }
                }

                if (!IsText(Child(tree, idx), "{")) {
                    Error(Child(tree, idx) ? Child(tree, idx) : tree, "Invalid class definition");
                    return nullptr;
                }
                idx++;

                bool ok{ true };
                for (; idx + 1 < tree->children.size(); idx++) {
                    PT* member{ tree->children[idx] };
                    if (HasSyntaxError(member)) {
                        ok = false;
                    } else if (IsRule(member, gscParser::RuleClass_var)) {
                        // 'var' IDENTIFIER ('=' expression)? ';'
                        AstClassVar var{};
                        var.loc = LocOf(member);
                        var.name = Child(member, 1)->getText();
                        if (IsText(Child(member, 2), "=")) {
                            var.defaultValue = BuildExpr(Child(member, 3));
                            if (!var.defaultValue) {
                                ok = false;
                            }
                        }
                        node->vars.emplace_back(std::move(var));
                    } else if (IsRule(member, gscParser::RuleFunction)) {
                        std::unique_ptr<AstFunction> func{ BuildFunction(member) };
                        if (!func) {
                            ok = false;
                            continue;
                        }
                        node->functions.emplace_back(std::move(func));
                    } else {
                        Error(member, "Bad class member");
                        ok = false;
                    }
                }

                if (!ok) {
                    return nullptr;
                }
                return node;
            }

            std::unique_ptr<AstProg> BuildProg(PT* tree) {
                std::unique_ptr<AstProg> prog{ Make<AstProg>(tree) };

                for (PT* es : tree->children) {
                    if (IsTerminal(es)) {
                        const std::string txt{ es->getText() };
                        if (txt == "/#" || txt == "#/") {
                            std::unique_ptr<AstDevMarker> marker{ Make<AstDevMarker>(es) };
                            marker->begin = txt == "/#";
                            prog->items.emplace_back(std::move(marker));
                        } else if (txt != "<EOF>") {
                            Error(es, std::format("Bad export terminal {}", txt));
                            prog->items.emplace_back(MakeErrorStmt(es, "Bad export terminal"));
                        }
                        continue;
                    }

                    antlr4::RuleContext* rule{ dynamic_cast<antlr4::RuleContext*>(es) };
                    if (HasSyntaxError(es) || !rule) {
                        // syntax error already reported by the parser
                        prog->items.emplace_back(MakeErrorStmt(es, "Syntax error"));
                        continue;
                    }

                    switch (rule->getRuleIndex()) {
                    case gscParser::RuleInclude: {
                        std::unique_ptr<AstInclude> node{ Make<AstInclude>(es) };
                        node->path = Child(es, 1)->getText();
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RulePrecache: {
                        std::unique_ptr<AstPrecache> node{ Make<AstPrecache>(es) };
                        node->type = UnescapeString(Child(es, 2)->getText(), 0);
                        node->typeLoc = LocOf(Child(es, 2));
                        node->value = UnescapeString(Child(es, 4)->getText(), 0);
                        node->valueLoc = LocOf(Child(es, 4));
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleUsing_animtree: {
                        std::unique_ptr<AstUsingAnimtree> node{ Make<AstUsingAnimtree>(es) };
                        node->name = UnescapeString(Child(es, 2)->getText(), 0);
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleNamespace: {
                        std::unique_ptr<AstNamespace> node{ Make<AstNamespace>(es) };
                        node->name = Child(es, 1)->getText();
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleFilenamespace: {
                        std::unique_ptr<AstFileNamespace> node{ Make<AstFileNamespace>(es) };
                        node->name = Child(es, 1)->getText();
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleConstexpr: {
                        std::unique_ptr<AstConstExpr> node{ Make<AstConstExpr>(es) };
                        node->name = Child(es, 1)->getText();
                        node->nameLoc = LocOf(Child(es, 1));
                        node->value = BuildExpr(Child(es, 3));
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleStatic_assert: {
                        // '#static_assert' '(' expression (',' STRING)? ')' ';'
                        std::unique_ptr<AstStaticAssert> node{ Make<AstStaticAssert>(es) };
                        node->condition = BuildExpr(Child(es, 2));
                        if (!node->condition) {
                            prog->items.emplace_back(MakeErrorStmt(es, "Invalid static assert"));
                            break;
                        }
                        if (es->children.size() > 5) {
                            node->message = UnescapeString(Child(es, 4)->getText(), 0);
                            node->messageLoc = LocOf(Child(es, 4));
                        }
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleClass_def: {
                        std::unique_ptr<AstClassDef> node{ BuildClassDef(es) };
                        if (!node) {
                            prog->items.emplace_back(MakeErrorStmt(es, "Invalid class"));
                            break;
                        }
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    case gscParser::RuleFunction: {
                        std::unique_ptr<AstFunction> node{ BuildFunction(es) };
                        if (!node) {
                            prog->items.emplace_back(MakeErrorStmt(es, "Invalid function"));
                            break;
                        }
                        prog->items.emplace_back(std::move(node));
                        break;
                    }
                    default:
                        Error(es, "Bad export rule");
                        prog->items.emplace_back(MakeErrorStmt(es, "Bad export rule"));
                        break;
                    }
                }

                return prog;
            }
        };
    } // namespace

    AstParseResult ParseGscAst(const std::string& source, const AstResolveContext* context) {
        AstParseResult result{};

        antlr4::ANTLRInputStream is{ source };
        AstErrorListener errList{ result.diagnostics };

        gscLexer lexer{ &is };
        lexer.removeErrorListeners();
        lexer.addErrorListener(&errList);
        antlr4::CommonTokenStream tokens{ &lexer };

        tokens.fill();
        gscParser parser{ &tokens };

        gscParser::ProgContext* progCtx{ tool::gsc::compiler::ParseGscProg(parser, tokens, errList) };

        result.syntaxErrors = std::max(errList.GetCount(), parser.getNumberOfSyntaxErrors());

        AstBuilder builder{ result.diagnostics };
        result.prog = builder.BuildProg(progCtx);
        if (result.prog) {
            ResolveAstNames(*result.prog, context, result.diagnostics);
            ComputeAstTypes(*result.prog, result.diagnostics, context);
        }
        return result;
    }

} // namespace tool::gsc::ast
