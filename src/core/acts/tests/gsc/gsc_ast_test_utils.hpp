#pragma once
#include <catch2/catch_test_macros.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

namespace gsc_ast_test {
    using namespace tool::gsc::ast;

    // check that the node isn't null and has the type T
    template<typename T>
    const T& As(const AstNode* node) {
        REQUIRE(node != nullptr);
        const T* res{ node->As<T>() };
        REQUIRE(res != nullptr);
        return *res;
    }

    template<typename T>
    const T& As(const AstNode& node) {
        return As<T>(&node);
    }

    template<typename T>
    const T& As(const NodePtr& node) {
        return As<T>(node.get());
    }
    template<typename T>
    const T& As(const ExprPtr& node) {
        return As<T>(node.get());
    }
    template<typename T>
    const T& As(const StmtPtr& node) {
        return As<T>(node.get());
    }

    // parse a source and check that there is no error
    inline AstParseResult ParseOk(const std::string& source) {
        AstParseResult result{ ParseGscAst(source) };
        std::string messages{};
        for (const AstDiagnostic& diag : result.diagnostics) {
            messages += std::format("\n{}:{} {}", diag.loc.line, diag.loc.column, diag.message);
        }
        INFO("syntax errors: " << result.syntaxErrors << messages);
        REQUIRE(result.syntaxErrors == 0);
        REQUIRE_FALSE(result.HasErrors());
        REQUIRE(result.prog != nullptr);
        return result;
    }

    /*
     * Parse the statements inside a function:
     *
     * function test() {
     * <stmts>
     * }
     *
     * The statements start at the line 2.
     * @param result result holder, the returned block is owned by it
     * @param stmts statements
     * @return function block
     */
    inline const AstBlock& ParseStatements(AstParseResult& result, const std::string& stmts) {
        result = ParseOk("function test() {\n" + stmts + "\n}\n");
        REQUIRE(result.prog->items.size() == 1);
        const AstFunction& func{ As<AstFunction>(result.prog->items[0]) };
        REQUIRE(func.body != nullptr);
        return *func.body;
    }

    /*
     * Parse an expression inside a function:
     *
     * function test() {
     *     value = <expr>;
     * }
     *
     * The expression starts at the line 2, column 12.
     * @param result result holder, the returned expression is owned by it
     * @param expr expression
     * @return expression node
     */
    inline const AstExpr& ParseExpression(AstParseResult& result, const std::string& expr) {
        const AstBlock& body{ ParseStatements(result, "    value = " + expr + ";") };
        REQUIRE(body.stmts.size() == 1);
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(body.stmts[0]).expr) };
        REQUIRE(set.value != nullptr);
        return *set.value;
    }

    // visitor walking in all the children, the OnNode is called for each node before its children (pre-order)
    // all the Visit(AstX&) functions of the AbstractAstNodeVisitor call the Visit(AstNode&) one
    class RecursiveVisitor : public AbstractAstNodeVisitor {
      public:
        using AbstractAstNodeVisitor::Visit;

        virtual void OnNode(AstNode& node) {}

        void Visit(AstNode& node) override {
            OnNode(node);
            node.VisitChildren(*this);
        }
    };

    // collect the description of the nodes
    class CollectVisitor : public RecursiveVisitor {
      public:
        std::vector<std::string> nodes{};
        std::vector<AstType> types{};

        void OnNode(AstNode& node) override {
            nodes.push_back(node.ToString());
            types.push_back(node.GetType());
        }

        size_t Count(AstType type) const {
            size_t count{};
            for (AstType t : types) {
                if (t == type) {
                    count++;
                }
            }
            return count;
        }
    };

    // walk the node and its children
    inline CollectVisitor Collect(const AstNode& node) {
        CollectVisitor visitor{};
        const_cast<AstNode&>(node).Visit(visitor);
        return visitor;
    }
} // namespace gsc_ast_test
