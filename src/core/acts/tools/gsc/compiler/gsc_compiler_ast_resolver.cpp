#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

/*
 * Resolution of the names of the AST.
 *
 * The names are resolved like the compiler does (gsc_compiler_parser_ast.cpp), in the order of the source:
 * 1. constexpr (already defined)
 * 2. self
 * 3. globals of the VM
 * 4. locals and params of the function
 * A local doesn't have a declaration, it is created by its first assignment (or by a foreach, an array unpack, an
 * operator unpacking its params, ...), so a name read before that is an unresolved symbol.
 */
namespace tool::gsc::ast {
    namespace {
        std::string Lower(std::string_view name) {
            std::string res{ name };
            for (char& c : res) {
                c = (char)std::tolower((unsigned char)c);
            }
            return res;
        }

        // key of the self symbol in the scope of the script
        constexpr const char* SELF_KEY = "@self";

        // key of a global in the scope of the script, the constexpr use their lowercase name
        std::string GlobalKey(const std::string& lowerName) { return "@" + lowerName; }

        class AstResolver : public AbstractAstNodeVisitor {
            const AstResolveContext* m_context;
            std::vector<AstDiagnostic>& m_diagnostics;
            // scope of the script
            AstScope* m_progScope;
            // scope of the current function, null outside of a function
            AstScope* m_scope{};

          public:
            using AbstractAstNodeVisitor::Visit;

            AstResolver(const AstResolveContext* context, std::vector<AstDiagnostic>& diagnostics, AstScope* progScope)
                : m_context(context), m_diagnostics(diagnostics), m_progScope(progScope) {}

            void Warning(const Location& loc, const std::string& message) {
                m_diagnostics.emplace_back(AST_DIAG_WARNING, loc, message);
            }

            AstScope& CurrentScope() { return m_scope ? *m_scope : *m_progScope; }

            /*
             * Find a symbol
             */

            // find a constexpr, self or a global
            AstSymbol* FindScriptSymbol(const std::string& lowerName) {
                AstSymbol* constexprSymbol{ m_progScope->Find(lowerName) };
                if (constexprSymbol) {
                    return constexprSymbol;
                }
                if (lowerName == "self") {
                    return m_progScope->Declare(SELF_KEY, SYM_SELF, "self", {});
                }
                if (m_context && m_context->IsGlobal(lowerName)) {
                    return m_progScope->Declare(GlobalKey(lowerName), SYM_GLOBAL, lowerName, {});
                }
                return nullptr;
            }

            // declare a local (or get the existing local/param)
            AstSymbol* DeclareLocalName(const std::string& name, const Location& loc) {
                if (!m_scope) {
                    return nullptr;
                }
                return m_scope->Declare(name, SYM_LOCAL, name, loc);
            }

            // declare the local of an identifier
            void DeclareLocal(AstIdentifier& node) {
                AstSymbol* symbol{ DeclareLocalName(node.name, node.loc) };
                if (symbol) {
                    node.symbol = symbol;
                } else {
                    Read(node);
                }
            }

            // use the value of an identifier
            void Read(AstIdentifier& node) {
                AstSymbol* symbol{ FindScriptSymbol(Lower(node.name)) };
                if (!symbol && m_scope) {
                    symbol = m_scope->Find(node.name);
                }
                if (!symbol) {
                    symbol = CurrentScope().CreateUnnamed(SYM_UNRESOLVED, node.name, node.loc);
                    if (m_context && m_context->complete) {
                        Warning(node.loc, std::format("Unknown variable: {}", node.name));
                    }
                }
                node.symbol = symbol;
            }

            // assign an identifier, it declares a local if it isn't a constexpr/self/global
            void Write(AstIdentifier& node) {
                AstSymbol* symbol{ FindScriptSymbol(Lower(node.name)) };
                if (symbol) {
                    node.symbol = symbol;
                } else {
                    DeclareLocal(node);
                }
            }

            // visit a left value, like the compiler does: the caller of a field is read and the base of an array
            // access is assigned
            void LValue(AstExpr& expr) {
                switch (expr.GetType()) {
                case AST_IDENTIFIER:
                    Write(*expr.As<AstIdentifier>());
                    break;
                case AST_MEMBER: {
                    AstMember& member{ *expr.As<AstMember>() };
                    VisitNode(member.object);
                    VisitNode(member.fieldExpr);
                    break;
                }
                case AST_INDEX: {
                    AstIndex& index{ *expr.As<AstIndex>() };
                    VisitNode(index.index);
                    if (index.object) {
                        LValue(*index.object);
                    }
                    break;
                }
                default:
                    expr.Visit(*this);
                    break;
                }
            }

            void VisitNode(const ExprPtr& node) {
                if (node) {
                    node->Visit(*this);
                }
            }

            // visit an item of the script, the constexpr are defined after their value
            void VisitItem(AstNode& item) {
                AstConstExpr* constExpr{ item.As<AstConstExpr>() };
                if (!constExpr) {
                    item.Visit(*this);
                    return;
                }
                VisitNode(constExpr->value);
                AstSymbol* symbol{
                    m_progScope->Declare(Lower(constExpr->name), SYM_CONSTEXPR, constExpr->name, constExpr->loc)
                };
                symbol->node = constExpr; // redefinition, the last one is used
            }

            /*
             * Visitors
             */

            void Visit(AstNode& node) override { node.VisitChildren(*this); }

            void Visit(AstIdentifier& node) override { Read(node); }

            void Visit(AstFunction& node) override {
                // the lambdas don't capture the variables of the parent function
                AstScope* parent{ m_scope };
                node.scope = std::make_unique<AstScope>();
                m_scope = node.scope.get();

                for (AstParam& param : node.params) {
                    if (param.vararg) {
                        m_scope->Declare("vararg", SYM_PARAM, "vararg", param.loc);
                        continue;
                    }
                    m_scope->Declare(param.name, SYM_PARAM, param.name, param.nameLoc);
                    VisitNode(param.defaultValue);
                }

                VisitNode(node.autoexecOrder);
                if (node.body) {
                    node.body->Visit(*this);
                }

                m_scope = parent;
            }

            void Visit(AstAssign& node) override {
                if (node.op == "=") {
                    VisitNode(node.value);
                    if (node.target) {
                        LValue(*node.target);
                    }
                    return;
                }
                // the target is read before the assignment
                VisitNode(node.target);
                VisitNode(node.value);
                if (node.target) {
                    LValue(*node.target);
                }
            }

            void Visit(AstIncDec& node) override {
                if (node.target) {
                    LValue(*node.target);
                }
            }

            void Visit(AstFunctionRef& node) override {
                if (node.kind == FUNCREF_LVALUE && node.target) {
                    LValue(*node.target);
                }
            }

            void Visit(AstFor& node) override {
                // same order as the compiler: the step is compiled after the body
                VisitNode(node.init);
                VisitNode(node.cond);
                if (node.body) {
                    node.body->Visit(*this);
                }
                VisitNode(node.step);
            }

            void Visit(AstForeach& node) override {
                // the variables are registered before the iterable
                if (!node.key.empty()) {
                    DeclareLocalName(node.key, node.keyLoc);
                }
                DeclareLocalName(node.value, node.valueLoc);
                VisitNode(node.iterable);
                if (node.body) {
                    node.body->Visit(*this);
                }
            }

            void Visit(AstArrayUnpack& node) override {
                VisitNode(node.value);
                for (const AstNamedLoc& named : node.names) {
                    DeclareLocalName(named.name, named.loc);
                }
            }

            void Visit(AstCall& node) override {
                VisitNode(node.self);
                VisitNode(node.pointer);

                bool unpack{ node.targetKind == CALLTARGET_NAME && node.nsp.empty() && !node.args.empty() &&
                             m_context && m_context->IsUnpackOperator(node.name) };

                for (size_t i = 0; i < node.args.size(); i++) {
                    AstIdentifier* idf{ unpack && i > 0 ? node.args[i]->As<AstIdentifier>() : nullptr };
                    if (idf) {
                        // the params of the operator are variables declared by the operator
                        DeclareLocal(*idf);
                    } else {
                        VisitNode(node.args[i]);
                    }
                }
            }
        };
    } // namespace

    void AstResolveContext::AddGlobal(std::string_view name) { globals.insert(Lower(name)); }

    void AstResolveContext::AddUnpackOperator(std::string_view name) { unpackOperators.insert(Lower(name)); }

    void AstResolveContext::AddOperatorSignature(std::string_view name, AstOperatorSignature signature) {
        operators[Lower(name)] = std::move(signature);
    }

    const AstOperatorSignature* AstResolveContext::GetOperatorSignature(std::string_view name) const {
        std::unordered_map<std::string, AstOperatorSignature>::const_iterator it{ operators.find(Lower(name)) };
        return it == operators.end() ? nullptr : &it->second;
    }

    bool AstResolveContext::IsGlobal(std::string_view name) const { return globals.contains(Lower(name)); }

    bool AstResolveContext::IsUnpackOperator(std::string_view name) const {
        return unpackOperators.contains(Lower(name));
    }

    void ResolveAstNames(AstProg& prog, const AstResolveContext* context, std::vector<AstDiagnostic>& diagnostics) {
        prog.scope = std::make_unique<AstScope>();
        AstResolver resolver{ context, diagnostics, prog.scope.get() };
        for (NodePtr& item : prog.items) {
            resolver.VisitItem(*item);
        }
    }
} // namespace tool::gsc::ast
