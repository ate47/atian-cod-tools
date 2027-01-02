#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

/*
 * Computation of the types of the AST nodes.
 *
 * The types of the nodes are sets (AstTypeSet). The constants have the type of their data, the operators have a type
 * depending on the types of their operands and the variables have the types of their assignments, following the flow
 * of the function: the type of a variable changes at each assignment, the types of the different paths are merged after
 * a condition or a loop, and the conditions can narrow the types of the variables (isdefined(a), a is defined, ...).
 * The types of the globals, the calls, the members, ... are unknown (any).
 *
 * When an operator is used with types that can't work with it, a warning is reported (all the possible types are
 * invalid) or a hint is reported (only some of the possible types are invalid, like a variable that can be undefined).
 */
namespace tool::gsc::ast {
    std::string_view TypeName(AstDataType type) {
        std::string_view name{ magic_enum::enum_name(type) };
        return name.empty() ? "unknown" : name;
    }

    std::string AstTypeSet::ToString() const {
        std::string res{};
        for (int type = 1; type <= ADT_TYPE_COUNT; type++) {
            if ((bits >> type) & 1) {
                if (!res.empty()) {
                    res += " | ";
                }
                res += TypeName((AstDataType)type);
            }
        }
        if (unknown) {
            if (!res.empty()) {
                res += " | ";
            }
            res += TypeName(ADT_ANY);
        }
        return res.empty() ? "never" : res;
    }

    namespace {
        bool IsInt(AstDataType type) { return type == ADT_INTEGER; }
        bool IsNumber(AstDataType type) { return type == ADT_INTEGER || type == ADT_FLOAT; }
        bool IsVector(AstDataType type) { return type == ADT_VECTOR2 || type == ADT_VECTOR3 || type == ADT_VECTOR4; }
        bool IsXHash(AstDataType type) {
            return type == ADT_XHASH || type == ADT_XHASH_ASSET || type == ADT_XHASH_DVAR || type == ADT_XHASH32 ||
                   type == ADT_XHASH_SCR;
        }

        std::string Lower(std::string_view name) {
            std::string res{ name };
            for (char& c : res) {
                c = (char)std::tolower((unsigned char)c);
            }
            return res;
        }

        bool IsBitwise(AstBinaryOp op) {
            return op == BINOP_BIT_OR || op == BINOP_BIT_XOR || op == BINOP_BIT_AND || op == BINOP_SHL ||
                   op == BINOP_SHR;
        }

        /*
         * Rules of the operators between 2 types, ADT_ANY is the unknown type. No result if the operation can't work.
         */
        std::optional<AstDataType> ScalarBinary(AstBinaryOp op, AstDataType left, AstDataType right) {
            switch (op) {
            case BINOP_OR:
            case BINOP_AND:
            case BINOP_EQ:
            case BINOP_NE:
            case BINOP_SUPER_EQ:
            case BINOP_SUPER_NE:
            case BINOP_LT:
            case BINOP_LE:
            case BINOP_GT:
            case BINOP_GE:
            case BINOP_LE_SUPER_EQ:
            case BINOP_GE_SUPER_EQ:
                return ADT_INTEGER; // bool
            case BINOP_BIT_OR:
            case BINOP_BIT_XOR:
            case BINOP_BIT_AND:
            case BINOP_SHL:
            case BINOP_SHR: {
                bool leftOk{ IsInt(left) || left == ADT_ANY };
                bool rightOk{ IsInt(right) || right == ADT_ANY };
                if (!leftOk || !rightOk) {
                    return std::nullopt;
                }
                return IsInt(left) && IsInt(right) ? ADT_INTEGER : ADT_ANY;
            }
            case BINOP_ADD:
            case BINOP_SUB:
            case BINOP_MUL:
            case BINOP_DIV:
            case BINOP_MOD: {
                if (left == ADT_ANY || right == ADT_ANY) {
                    return ADT_ANY;
                }
                if (IsNumber(left) && IsNumber(right)) {
                    return left == ADT_FLOAT || right == ADT_FLOAT ? ADT_FLOAT : ADT_INTEGER;
                }
                // the rules depend on the type of the left operand, they aren't commutative
                // vector op int|float|vector -> vector
                if (IsVector(left) && (IsNumber(right) || IsVector(right))) {
                    return left;
                }
                if (op == BINOP_ADD && left != ADT_UNDEFINED && right != ADT_UNDEFINED) {
                    // xhash + anything defined -> xhash (even a string, but string + xhash is a string)
                    // TODO: some vms don't support adding values to a hash, a warning should be added for them
                    if (IsXHash(left)) {
                        return ADT_XHASH;
                    }
                    // anything defined is converted to a string when it is added to a string, in both orders
                    if (left == ADT_STRING || right == ADT_STRING) {
                        return ADT_STRING;
                    }
                }
                return std::nullopt;
            }
            default:
                return ADT_ANY;
            }
        }

        // ~
        std::optional<AstDataType> ScalarComplement(AstDataType type) {
            if (IsInt(type) || type == ADT_ANY) {
                return type;
            }
            return std::nullopt;
        }

        // ++ and --
        std::optional<AstDataType> ScalarIncDec(AstDataType type) {
            if (IsNumber(type) || type == ADT_ANY) {
                return type;
            }
            return std::nullopt;
        }

        // condition of a ternary
        std::optional<AstDataType> ScalarCondition(AstDataType type) {
            if (IsInt(type) || type == ADT_ANY) {
                return type;
            }
            return std::nullopt;
        }

        /*
         * Flow
         */

        // types of the variables at a point of a function
        struct TypeEnv {
            std::unordered_map<const AstSymbol*, AstTypeSet> vars{};
            // the point can't be reached
            bool dead{};

            bool operator==(const TypeEnv& other) const { return dead == other.dead && vars == other.vars; }
        };

        TypeEnv DeadEnv() {
            TypeEnv env{};
            env.dead = true;
            return env;
        }

        // merge the state of 2 paths
        TypeEnv Join(const TypeEnv& left, const TypeEnv& right) {
            if (left.dead) {
                return right;
            }
            if (right.dead) {
                return left;
            }
            TypeEnv res{};
            for (const std::pair<const AstSymbol* const, AstTypeSet>& entry : left.vars) {
                std::unordered_map<const AstSymbol*, AstTypeSet>::const_iterator it{ right.vars.find(entry.first) };
                res.vars[entry.first] = it == right.vars.end() ? AstTypeSet::Any() : entry.second.Union(it->second);
            }
            for (const std::pair<const AstSymbol* const, AstTypeSet>& entry : right.vars) {
                if (!left.vars.contains(entry.first)) {
                    res.vars[entry.first] = AstTypeSet::Any();
                }
            }
            return res;
        }

        // targets of the break/continue
        struct JumpContext {
            bool loop{};
            std::vector<TypeEnv> breaks{};
            std::vector<TypeEnv> continues{};
        };

        // find the functions using the jumps that the analysis can't follow (goto, labels)
        class FlowScanner : public AbstractAstNodeVisitor {
          public:
            bool found{};

            using AbstractAstNodeVisitor::Visit;

            void Visit(AstNode& node) override {
                if (found) {
                    return;
                }
                AstStatement* stmt{ dynamic_cast<AstStatement*>(&node) };
                if (stmt && !stmt->label.empty()) {
                    found = true;
                    return;
                }
                AstOperator* op{ node.As<AstOperator>() };
                if (op && (op->op == OPERATOR_GOTO || op->op == OPERATOR_JUMPDEV)) {
                    found = true;
                    return;
                }
                node.VisitChildren(*this);
            }

            // the lambdas have their own flow
            void Visit(AstFunction& node) override {}
        };

        class AstTypeVisitor : public AbstractAstNodeVisitor {
            std::vector<AstDiagnostic>& m_diagnostics;
            const AstScope* m_progScope;
            // info of the VM, can be null
            const AstResolveContext* m_context;
            // scope of the function
            const AstScope* m_scope{};
            TypeEnv m_env{};
            // the jumps can't be followed in the function, the types of the variables are unknown
            bool m_flowDisabled{};
            // the diagnostics are ignored when > 0 (analysis of the loops before the final one)
            int m_muted{};
            std::vector<JumpContext> m_jumps{};
            // types of the values of the constexpr
            std::unordered_map<const AstSymbol*, AstTypeSet> m_constTypes{};

          public:
            using AbstractAstNodeVisitor::Visit;

            AstTypeVisitor(
                std::vector<AstDiagnostic>& diagnostics, const AstScope* progScope, const AstResolveContext* context
            )
                : m_diagnostics(diagnostics), m_progScope(progScope), m_context(context) {}

            void Report(AstDiagnosticLevel level, const Location& loc, const std::string& message) {
                if (m_muted || m_env.dead) {
                    return;
                }
                m_diagnostics.emplace_back(level, loc, message);
            }

            // visit an expression and get its types
            AstTypeSet Eval(AstExpr* expr) {
                if (!expr) {
                    return AstTypeSet::Any();
                }
                expr->Visit(*this);
                return expr->types;
            }

            void Exec(AstNode* node) {
                if (node) {
                    node->Visit(*this);
                }
            }

            void Exec(std::vector<StmtPtr>& stmts) {
                for (StmtPtr& stmt : stmts) {
                    Exec(stmt.get());
                }
            }

            /*
             * Operators
             */

            // apply the operator on all the possible types, report the operation that can't work
            AstTypeSet
            ApplyBinary(AstBinaryOp op, const AstTypeSet& left, const AstTypeSet& right, const Location& loc) {
                if (left.IsEmpty() || right.IsEmpty()) {
                    return AstTypeSet::Any();
                }
                bool valid{};
                bool invalid{};
                AstTypeSet result{ AstTypeSet::Empty() };
                left.ForEach([&](AstDataType l) {
                    right.ForEach([&](AstDataType r) {
                        std::optional<AstDataType> type{ ScalarBinary(op, l, r) };
                        if (type) {
                            valid = true;
                            result = result.Union(AstTypeSet::Of(*type));
                        } else {
                            invalid = true;
                        }
                    });
                });

                if (!invalid) {
                    return result;
                }

                std::string_view opText{ magic_enum::enum_name(op) };
                if (valid) {
                    Report(
                        AST_DIAG_HINT,
                        loc,
                        std::format(
                            "The operator {} can fail, the operands can be {} and {}",
                            opText,
                            left.ToString(),
                            right.ToString()
                        )
                    );
                    return result;
                }

                if (IsBitwise(op)) {
                    Report(
                        AST_DIAG_WARNING,
                        loc,
                        std::format(
                            "The operator {} needs integers, but it is used with {} and {}",
                            opText,
                            left.ToString(),
                            right.ToString()
                        )
                    );
                } else {
                    Report(
                        AST_DIAG_WARNING,
                        loc,
                        std::format(
                            "The operator {} can't be used with {} and {}",
                            opText,
                            left.ToString(),
                            right.ToString()
                        )
                    );
                }
                return AstTypeSet::Any();
            }

            // apply a rule on all the possible types of an operand
            template<typename F>
            AstTypeSet ApplyUnary(
                F&& rule, const AstTypeSet& operand, const Location& loc, std::string_view needs,
                std::string_view opText
            ) {
                if (operand.IsEmpty()) {
                    return AstTypeSet::Any();
                }
                bool valid{};
                bool invalid{};
                AstTypeSet result{ AstTypeSet::Empty() };
                operand.ForEach([&](AstDataType type) {
                    std::optional<AstDataType> res{ rule(type) };
                    if (res) {
                        valid = true;
                        result = result.Union(AstTypeSet::Of(*res));
                    } else {
                        invalid = true;
                    }
                });

                if (!invalid) {
                    return result;
                }
                if (valid) {
                    Report(
                        AST_DIAG_HINT,
                        loc,
                        std::format("The operator {} can fail, the operand can be {}", opText, operand.ToString())
                    );
                    return result;
                }
                Report(
                    AST_DIAG_WARNING,
                    loc,
                    std::format("The operator {} needs {}, but it is used with {}", opText, needs, operand.ToString())
                );
                return AstTypeSet::Any();
            }

            /*
             * Variables
             */

            static bool IsTracked(const AstSymbol* symbol) {
                return symbol && (symbol->kind == SYM_LOCAL || symbol->kind == SYM_PARAM);
            }

            // get the tracked variable of an expression
            static const AstSymbol* TrackedSymbolOf(const AstExpr* expr) {
                const AstIdentifier* idf{ expr ? expr->As<AstIdentifier>() : nullptr };
                return idf && IsTracked(idf->symbol) ? idf->symbol : nullptr;
            }

            void Assign(const AstSymbol* symbol, const AstTypeSet& types) {
                if (IsTracked(symbol) && !m_env.dead) {
                    m_env.vars[symbol] = types;
                }
            }

            // assign a value to a left value
            void AssignTarget(AstExpr& target, const AstTypeSet& types) {
                switch (target.GetType()) {
                case AST_IDENTIFIER: {
                    AstIdentifier& idf{ *target.As<AstIdentifier>() };
                    idf.SetTypes(types);
                    Assign(idf.symbol, types);
                    break;
                }
                case AST_MEMBER: {
                    AstMember& member{ *target.As<AstMember>() };
                    Eval(member.object.get());
                    Eval(member.fieldExpr.get());
                    target.SetTypes(AstTypeSet::Any());
                    break;
                }
                case AST_INDEX: {
                    AstIndex& index{ *target.As<AstIndex>() };
                    Eval(index.index.get());
                    Eval(index.object.get());
                    // a[0] = 1 creates the array if a is undefined
                    const AstSymbol* base{ TrackedSymbolOf(index.object.get()) };
                    if (base && !m_env.dead) {
                        std::unordered_map<const AstSymbol*, AstTypeSet>::iterator it{ m_env.vars.find(base) };
                        if (it != m_env.vars.end() && it->second == AstTypeSet::Of(ADT_UNDEFINED)) {
                            it->second = AstTypeSet::Of(ADT_ARRAY);
                        }
                    }
                    target.SetTypes(AstTypeSet::Any());
                    break;
                }
                default:
                    Eval(&target);
                    break;
                }
            }

            /*
             * Narrowing of the types by the conditions
             */

            // narrow a variable: defined (remove undefined) or undefined (only undefined)
            static TypeEnv NarrowDefined(const TypeEnv& base, const AstSymbol* symbol, bool defined) {
                TypeEnv res{ base };
                if (res.dead || !symbol) {
                    return res;
                }
                std::unordered_map<const AstSymbol*, AstTypeSet>::iterator it{ res.vars.find(symbol) };
                if (it == res.vars.end()) {
                    return res;
                }
                const AstTypeSet types{ it->second };
                if (defined) {
                    AstTypeSet narrowed{ types.Without(ADT_UNDEFINED) };
                    if (narrowed.IsEmpty()) {
                        res.dead = true; // the variable is always undefined, the path can't be reached
                    } else {
                        it->second = narrowed;
                    }
                } else if (types.Has(ADT_UNDEFINED) || types.unknown) {
                    it->second = AstTypeSet::Of(ADT_UNDEFINED);
                } else {
                    res.dead = true; // the variable is never undefined
                }
                return res;
            }

            // narrow a state with the result of a condition
            static TypeEnv Narrow(const TypeEnv& base, const AstExpr& cond, bool truth) {
                if (base.dead) {
                    return base;
                }
                switch (cond.GetType()) {
                case AST_INTEGER: {
                    // constant condition, one of the paths can't be reached
                    bool constTrue{ cond.As<AstInteger>()->value != 0 };
                    return constTrue == truth ? base : DeadEnv();
                }
                case AST_IDENTIFIER: {
                    // if (a)
                    return truth ? NarrowDefined(base, TrackedSymbolOf(&cond), true) : base;
                }
                case AST_UNARY: {
                    const AstUnary& un{ *cond.As<AstUnary>() };
                    return un.op == "!" && un.operand ? Narrow(base, *un.operand, !truth) : base;
                }
                case AST_BINARY:
                    return NarrowBinary(base, *cond.As<AstBinary>(), truth);
                case AST_IS:
                    return NarrowIs(base, *cond.As<AstIs>(), truth);
                case AST_CALL: {
                    // isdefined(a)
                    const AstCall& call{ *cond.As<AstCall>() };
                    if (call.targetKind == CALLTARGET_NAME && call.nsp.empty() && !call.self && call.args.size() == 1 &&
                        Lower(call.name) == "isdefined") {
                        return NarrowDefined(base, TrackedSymbolOf(call.args[0].get()), truth);
                    }
                    return base;
                }
                default:
                    return base;
                }
            }

            static TypeEnv NarrowBinary(const TypeEnv& base, const AstBinary& bin, bool truth) {
                if (!bin.left || !bin.right) {
                    return base;
                }
                switch (bin.op) {
                case BINOP_AND:
                    if (truth) {
                        return Narrow(Narrow(base, *bin.left, true), *bin.right, true);
                    }
                    return Join(
                        Narrow(base, *bin.left, false),
                        Narrow(Narrow(base, *bin.left, true), *bin.right, false)
                    );
                case BINOP_OR:
                    if (truth) {
                        return Join(
                            Narrow(base, *bin.left, true),
                            Narrow(Narrow(base, *bin.left, false), *bin.right, true)
                        );
                    }
                    return Narrow(Narrow(base, *bin.left, false), *bin.right, false);
                case BINOP_EQ:
                case BINOP_SUPER_EQ:
                case BINOP_NE:
                case BINOP_SUPER_NE: {
                    // a == undefined
                    const AstSymbol* symbol{ TrackedSymbolOf(bin.left.get()) };
                    const AstExpr* other{ bin.right.get() };
                    if (!symbol) {
                        symbol = TrackedSymbolOf(bin.right.get());
                        other = bin.left.get();
                    }
                    if (!symbol || !other->Is<AstUndefined>()) {
                        return base;
                    }
                    bool equals{ bin.op == BINOP_EQ || bin.op == BINOP_SUPER_EQ };
                    // equals and true / not equals and false -> undefined
                    return NarrowDefined(base, symbol, equals != truth);
                }
                default:
                    return base;
                }
            }

            static TypeEnv NarrowIs(const TypeEnv& base, const AstIs& is, bool truth) {
                const AstSymbol* symbol{ TrackedSymbolOf(is.value.get()) };
                if (!symbol) {
                    return base;
                }
                std::string typeName{ Lower(is.typeName) };
                bool definedTest{ typeName == "defined" || typeName == "undefined" };
                // value of "defined" when the test is true
                bool definedWhenTrue{ typeName == "undefined" ? is.negate : !is.negate };
                if (truth) {
                    // a is int, a is defined, a is not undefined -> defined, a is undefined -> undefined
                    // a is not int doesn't say anything
                    if (definedTest || !is.negate) {
                        return NarrowDefined(base, symbol, definedWhenTrue);
                    }
                    return base;
                }
                return definedTest ? NarrowDefined(base, symbol, !definedWhenTrue) : base;
            }

            /*
             * Expressions
             */

            void Visit(AstIdentifier& node) override {
                AstTypeSet types{ AstTypeSet::Any() };
                const AstSymbol* symbol{ node.symbol };
                if (IsTracked(symbol)) {
                    if (!m_flowDisabled && !m_env.dead) {
                        std::unordered_map<const AstSymbol*, AstTypeSet>::const_iterator it{ m_env.vars.find(symbol) };
                        if (it != m_env.vars.end()) {
                            types = it->second;
                        }
                    }
                } else if (symbol && symbol->kind == SYM_CONSTEXPR) {
                    std::unordered_map<const AstSymbol*, AstTypeSet>::const_iterator it{ m_constTypes.find(symbol) };
                    if (it != m_constTypes.end()) {
                        types = it->second;
                    }
                }
                node.SetTypes(types);
            }

            void Visit(AstInteger& node) override { node.SetTypes(AstTypeSet::Of(ADT_INTEGER)); }
            void Visit(AstFloat& node) override { node.SetTypes(AstTypeSet::Of(ADT_FLOAT)); }
            void Visit(AstBool& node) override { node.SetTypes(AstTypeSet::Of(ADT_INTEGER)); }
            void Visit(AstUndefined& node) override { node.SetTypes(AstTypeSet::Of(ADT_UNDEFINED)); }
            void Visit(AstString& node) override { node.SetTypes(AstTypeSet::Of(ADT_STRING)); }
            void Visit(AstIString& node) override { node.SetTypes(AstTypeSet::Of(ADT_LOCALIZED_STRING)); }
            void Visit(AstHashString& node) override {
                // types mapped by MapVMHashTypeToChar
                switch (node.typeChar) {
                case 's':
                    node.SetTypes(AstTypeSet::Of(ADT_XHASH_SCR));
                    break;
                case 'd':
                    node.SetTypes(AstTypeSet::Of(ADT_XHASH_DVAR));
                    break;
                case 'a':
                    node.SetTypes(AstTypeSet::Of(ADT_XHASH_ASSET));
                    break;
                case 't':
                    node.SetTypes(AstTypeSet::Of(ADT_XHASH32));
                    break;
                default:
                    node.SetTypes(AstTypeSet::Of(ADT_XHASH));
                    break;
                }
            }
            void Visit(AstAnimTree& node) override { node.SetTypes(AstTypeSet::Any()); }
            void Visit(AstAnimRef& node) override { node.SetTypes(AstTypeSet::Of(ADT_ANIMATION)); }

            void Visit(AstVector& node) override {
                Eval(node.x.get());
                Eval(node.y.get());
                Eval(node.z.get());
                node.SetTypes(AstTypeSet::Of(ADT_VECTOR3));
            }

            void Visit(AstArray& node) override {
                for (AstKeyValue& item : node.items) {
                    Eval(item.key.get());
                    Eval(item.value.get());
                }
                node.SetTypes(AstTypeSet::Of(ADT_ARRAY));
            }

            void Visit(AstStruct& node) override {
                for (AstKeyValue& item : node.items) {
                    Eval(item.key.get());
                    Eval(item.value.get());
                }
                node.SetTypes(AstTypeSet::Of(ADT_STRUCT));
            }

            void Visit(AstClassInit& node) override {
                for (ExprPtr& arg : node.args) {
                    Eval(arg.get());
                }
                node.SetTypes(AstTypeSet::Of(ADT_STRUCT));
            }

            void Visit(AstFunctionRef& node) override {
                Eval(node.target.get());
                switch (node.kind) {
                case FUNCREF_LOCAL:
                case FUNCREF_NAMESPACE:
                    node.SetTypes(AstTypeSet::Of(ADT_FUNCTION));
                    break;
                case FUNCREF_LAZY:
                    // function or undefined if the function can't be resolved
                    node.SetTypes(AstTypeSet::Of(ADT_FUNCTION).Union(AstTypeSet::Of(ADT_UNDEFINED)));
                    break;
                case FUNCREF_LVALUE:
                    // reference to a variable, not a function
                    node.SetTypes(AstTypeSet::Any());
                    break;
                }
            }

            void Visit(AstUnary& node) override {
                AstTypeSet operand{ Eval(node.operand.get()) };
                if (node.op == "!") {
                    node.SetTypes(AstTypeSet::Of(ADT_INTEGER)); // bool
                    return;
                }
                node.SetTypes(ApplyUnary(ScalarComplement, operand, node.loc, "an integer", node.op));
            }

            void Visit(AstIncDec& node) override {
                AstTypeSet operand{ Eval(node.target.get()) };
                AstTypeSet result{
                    ApplyUnary(ScalarIncDec, operand, node.loc, "an integer or a float", node.increment ? "++" : "--")
                };
                if (node.target) {
                    AssignTarget(*node.target, result);
                }
                if (node.prefix) {
                    node.SetTypes(result);
                } else {
                    // the value of a++ is the value before the increment, only the types that can be incremented
                    AstTypeSet before{ AstTypeSet::Empty() };
                    operand.ForEach([&](AstDataType type) {
                        if (ScalarIncDec(type)) {
                            before = before.Union(AstTypeSet::Of(type));
                        }
                    });
                    node.SetTypes(before.IsEmpty() ? AstTypeSet::Any() : before);
                }
            }

            void Visit(AstBinary& node) override {
                if (node.op == BINOP_AND || node.op == BINOP_OR) {
                    // the right operand is evaluated only if the left one is true (&&) or false (||)
                    Eval(node.left.get());
                    bool isAnd{ node.op == BINOP_AND };
                    TypeEnv skipped{ node.left ? Narrow(m_env, *node.left, !isAnd) : m_env };
                    if (node.left) {
                        m_env = Narrow(m_env, *node.left, isAnd);
                    }
                    Eval(node.right.get());
                    m_env = Join(m_env, skipped);
                    node.SetTypes(AstTypeSet::Of(ADT_INTEGER)); // bool
                    return;
                }

                if (node.op == BINOP_COALESCE) {
                    AstTypeSet left{ Eval(node.left.get()) };
                    // the right operand is evaluated only if the left one is undefined
                    TypeEnv afterLeft{ m_env };
                    AstTypeSet right{ Eval(node.right.get()) };
                    m_env = Join(afterLeft, m_env);

                    if (!left.Has(ADT_UNDEFINED) && !left.unknown) {
                        node.SetTypes(left);
                    } else if (left == AstTypeSet::Of(ADT_UNDEFINED)) {
                        node.SetTypes(right);
                    } else {
                        node.SetTypes(left.Without(ADT_UNDEFINED).Union(right));
                    }
                    return;
                }

                AstTypeSet left{ Eval(node.left.get()) };
                AstTypeSet right{ Eval(node.right.get()) };
                node.SetTypes(ApplyBinary(node.op, left, right, node.opLoc));
            }

            // check that the condition is an integer (a bool), a warning is reported if all its types are invalid and a
            // hint if only some of them are (a variable that can be undefined)
            void CheckCondition(const AstTypeSet& cond, const AstExpr* condNode, std::string_view what) {
                if (!condNode) {
                    return;
                }
                bool valid{};
                bool invalid{};
                cond.ForEach([&](AstDataType type) {
                    if (ScalarCondition(type)) {
                        valid = true;
                    } else {
                        invalid = true;
                    }
                });
                if (!invalid) {
                    return;
                }
                if (valid) {
                    Report(
                        AST_DIAG_HINT,
                        condNode->loc,
                        std::format("The condition of {} can fail, it can be {}", what, cond.ToString())
                    );
                } else {
                    Report(
                        AST_DIAG_WARNING,
                        condNode->loc,
                        std::format("The condition of {} should be an integer, but it is {}", what, cond.ToString())
                    );
                }
            }

            void Visit(AstTernary& node) override {
                AstTypeSet cond{ Eval(node.cond.get()) };
                CheckCondition(cond, node.cond.get(), "a ternary");

                TypeEnv whenTrue{ node.cond ? Narrow(m_env, *node.cond, true) : m_env };
                TypeEnv whenFalse{ node.cond ? Narrow(m_env, *node.cond, false) : m_env };

                m_env = whenTrue;
                AstTypeSet onTrue{ Eval(node.onTrue.get()) };
                TypeEnv afterTrue{ m_env };
                m_env = whenFalse;
                AstTypeSet onFalse{ Eval(node.onFalse.get()) };
                m_env = Join(afterTrue, m_env);

                if (whenTrue.dead) {
                    node.SetTypes(onFalse);
                } else if (whenFalse.dead) {
                    node.SetTypes(onTrue);
                } else {
                    node.SetTypes(onTrue.Union(onFalse));
                }
            }

            static std::optional<AstBinaryOp> OperatorOfAssign(const std::string& op) {
                if (op.size() < 2) {
                    return std::nullopt;
                }
                return magic_enum::enum_cast<AstBinaryOp>(std::string_view{ op }.substr(0, op.size() - 1));
            }

            void Visit(AstAssign& node) override {
                AstTypeSet result{ AstTypeSet::Any() };
                if (node.op == "=") {
                    result = Eval(node.value.get());
                } else {
                    // target op= value -> target = target op value
                    AstTypeSet target{ Eval(node.target.get()) };
                    AstTypeSet value{ Eval(node.value.get()) };
                    std::optional<AstBinaryOp> op{ OperatorOfAssign(node.op) };
                    if (op) {
                        result = ApplyBinary(*op, target, value, node.opLoc);
                    }
                }
                if (node.target) {
                    AssignTarget(*node.target, result);
                }
                node.SetTypes(result);
            }

            void Visit(AstIs& node) override {
                Eval(node.value.get());
                node.SetTypes(AstTypeSet::Of(ADT_INTEGER)); // bool
            }

            // check the types of the params of an operator of the VM
            void CheckOperatorParams(const AstCall& node) {
                if (!m_context || node.targetKind != CALLTARGET_NAME || !node.nsp.empty()) {
                    return;
                }
                const AstOperatorSignature* signature{ m_context->GetOperatorSignature(node.name) };
                if (!signature) {
                    return;
                }
                for (size_t i = 0; i < node.args.size(); i++) {
                    const AstTypeSet& expected{ i < signature->params.size() ? signature->params[i]
                                                                             : signature->variadic };
                    const AstExpr* arg{ node.args[i].get() };
                    if (expected.unknown || !arg) {
                        continue;
                    }
                    bool valid{};
                    bool invalid{};
                    arg->types.ForEach([&](AstDataType type) {
                        if (type == ADT_ANY || expected.Has(type)) {
                            valid = true;
                        } else {
                            invalid = true;
                        }
                    });
                    if (!invalid) {
                        continue;
                    }
                    Report(
                        valid ? AST_DIAG_HINT : AST_DIAG_WARNING,
                        arg->loc,
                        std::format(
                            "The param {} of {} should be of type {}, but it is {}",
                            i + 1,
                            node.name,
                            // the string params accept all the hashes
                            expected.Has(ADT_STRING) ? "string or xhash" : expected.ToString(),
                            arg->types.ToString()
                        )
                    );
                }
            }

            void Visit(AstCall& node) override {
                Eval(node.self.get());
                Eval(node.pointer.get());
                for (ExprPtr& arg : node.args) {
                    Eval(arg.get());
                }
                CheckOperatorParams(node);
                // the operators like waittill declare the variables of their params, their values are unknown
                for (ExprPtr& arg : node.args) {
                    AstIdentifier* idf{ arg->As<AstIdentifier>() };
                    if (idf && idf->symbol && idf->symbol->kind == SYM_LOCAL && idf->symbol->decl == idf->loc) {
                        Assign(idf->symbol, AstTypeSet::Any());
                    }
                }
                node.SetTypes(AstTypeSet::Any());
            }

            void Visit(AstMember& node) override {
                Eval(node.object.get());
                Eval(node.fieldExpr.get());
                node.SetTypes(AstTypeSet::Any());
            }

            void Visit(AstIndex& node) override {
                Eval(node.object.get());
                Eval(node.index.get());
                node.SetTypes(AstTypeSet::Any());
            }

            // constexpr(value) has the type of the value
            void Visit(AstConstEval& node) override { node.SetTypes(Eval(node.value.get())); }

            void Visit(AstErrorExpr& node) override { node.SetTypes(AstTypeSet::Any()); }

            // function declaration or lambda, the lambdas don't capture the variables of the parent function
            void Visit(AstFunction& node) override {
                TypeEnv savedEnv{ std::move(m_env) };
                const AstScope* savedScope{ m_scope };
                bool savedFlowDisabled{ m_flowDisabled };
                std::vector<JumpContext> savedJumps{ std::move(m_jumps) };

                m_env = TypeEnv{};
                m_jumps.clear();
                m_scope = node.scope.get();
                m_flowDisabled = !m_scope;

                if (m_scope) {
                    // the locals are undefined until their first assignment
                    for (const std::unique_ptr<AstSymbol>& symbol : m_scope->GetSymbols()) {
                        if (symbol->kind == SYM_LOCAL) {
                            m_env.vars[symbol.get()] = AstTypeSet::Of(ADT_UNDEFINED);
                        } else if (symbol->kind == SYM_PARAM) {
                            m_env.vars[symbol.get()] = AstTypeSet::Any();
                        }
                    }
                }

                if (node.body) {
                    FlowScanner scanner{};
                    node.body->Visit(scanner);
                    m_flowDisabled = m_flowDisabled || scanner.found;
                }

                for (AstParam& param : node.params) {
                    Eval(param.defaultValue.get());
                }
                Eval(node.autoexecOrder.get());
                Exec(node.body.get());

                m_env = std::move(savedEnv);
                m_scope = savedScope;
                m_flowDisabled = savedFlowDisabled;
                m_jumps = std::move(savedJumps);
                node.SetTypes(AstTypeSet::Of(ADT_FUNCTION));
            }

            /*
             * Statements
             */

            void Visit(AstNode& node) override { node.VisitChildren(*this); }

            void Visit(AstBlock& node) override { Exec(node.stmts); }

            void Visit(AstDevBlock& node) override {
                // the dev blocks are executed only in dev
                TypeEnv before{ m_env };
                Exec(node.stmts);
                m_env = Join(before, m_env);
            }

            void Visit(AstExprStmt& node) override { Eval(node.expr.get()); }

            void Visit(AstIf& node) override {
                CheckCondition(Eval(node.cond.get()), node.cond.get(), "an if");
                TypeEnv whenTrue{ node.cond ? Narrow(m_env, *node.cond, true) : m_env };
                TypeEnv whenFalse{ node.cond ? Narrow(m_env, *node.cond, false) : m_env };

                m_env = whenTrue;
                Exec(node.onTrue.get());
                TypeEnv afterTrue{ m_env };

                m_env = whenFalse;
                Exec(node.onFalse.get());
                m_env = Join(afterTrue, m_env);
            }

            /*
             * Loops: the state at the start of the loop (head) depends on the state at the end of the body, the
             * iteration is analyzed until the head is stable (without diagnostics) and a last time to report the
             * diagnostics and to set the types of the nodes.
             * iteration analyzes the loop starting with the state m_env, it returns the state at the end of the loop
             * (flowing back to the head).
             */
            TypeEnv ComputeLoopHead(const TypeEnv& entry, const std::function<TypeEnv()>& iteration) {
                TypeEnv head{ entry };
                m_muted++;
                for (int i = 0; i < 3; i++) {
                    m_env = head;
                    TypeEnv next{ Join(entry, iteration()) };
                    if (next == head) {
                        break;
                    }
                    head = std::move(next);
                }
                m_muted--;
                return head;
            }

            // end of the iteration: join the continues to the end of the body and get the breaks
            TypeEnv PopLoopContext(TypeEnv& exit) {
                JumpContext context{ std::move(m_jumps.back()) };
                m_jumps.pop_back();
                TypeEnv back{ m_env };
                for (const TypeEnv& env : context.continues) {
                    back = Join(back, env);
                }
                for (const TypeEnv& env : context.breaks) {
                    exit = Join(exit, env);
                }
                return back;
            }

            void Visit(AstWhile& node) override {
                TypeEnv entry{ m_env };
                TypeEnv exit{};
                std::function<TypeEnv()> iteration = [&]() -> TypeEnv {
                    CheckCondition(Eval(node.cond.get()), node.cond.get(), "a while");
                    TypeEnv whenTrue{ node.cond ? Narrow(m_env, *node.cond, true) : m_env };
                    exit = node.cond ? Narrow(m_env, *node.cond, false) : DeadEnv();
                    m_env = whenTrue;
                    m_jumps.push_back({ true });
                    Exec(node.body.get());
                    return PopLoopContext(exit);
                };
                TypeEnv head{ ComputeLoopHead(entry, iteration) };
                m_env = head;
                iteration();
                m_env = exit;
            }

            void Visit(AstDoWhile& node) override {
                TypeEnv entry{ m_env };
                TypeEnv exit{};
                std::function<TypeEnv()> iteration = [&]() -> TypeEnv {
                    exit = DeadEnv();
                    m_jumps.push_back({ true });
                    Exec(node.body.get());
                    m_env = PopLoopContext(exit);
                    CheckCondition(Eval(node.cond.get()), node.cond.get(), "a do while");
                    TypeEnv whenTrue{ node.cond ? Narrow(m_env, *node.cond, true) : m_env };
                    exit = Join(node.cond ? Narrow(m_env, *node.cond, false) : DeadEnv(), exit);
                    return whenTrue;
                };
                TypeEnv head{ ComputeLoopHead(entry, iteration) };
                m_env = head;
                iteration();
                m_env = exit;
            }

            void Visit(AstFor& node) override {
                Eval(node.init.get());
                TypeEnv entry{ m_env };
                TypeEnv exit{};
                std::function<TypeEnv()> iteration = [&]() -> TypeEnv {
                    TypeEnv whenTrue{ m_env };
                    exit = DeadEnv();
                    if (node.cond) {
                        CheckCondition(Eval(node.cond.get()), node.cond.get(), "a for");
                        whenTrue = Narrow(m_env, *node.cond, true);
                        exit = Narrow(m_env, *node.cond, false);
                    }
                    m_env = whenTrue;
                    m_jumps.push_back({ true });
                    Exec(node.body.get());
                    m_env = PopLoopContext(exit);
                    Eval(node.step.get());
                    return m_env;
                };
                TypeEnv head{ ComputeLoopHead(entry, iteration) };
                m_env = head;
                iteration();
                m_env = exit;
            }

            void Visit(AstForeach& node) override {
                Eval(node.iterable.get());
                const AstSymbol* keySymbol{ m_scope && !node.key.empty() ? m_scope->Find(node.key) : nullptr };
                const AstSymbol* valueSymbol{ m_scope ? m_scope->Find(node.value) : nullptr };

                TypeEnv entry{ m_env };
                TypeEnv exit{};
                std::function<TypeEnv()> iteration = [&]() -> TypeEnv {
                    // the loop can be skipped
                    exit = m_env;
                    Assign(keySymbol, AstTypeSet::Any());
                    Assign(valueSymbol, AstTypeSet::Any());
                    m_jumps.push_back({ true });
                    Exec(node.body.get());
                    return PopLoopContext(exit);
                };
                TypeEnv head{ ComputeLoopHead(entry, iteration) };
                m_env = head;
                iteration();

                // in some VMs, the key is undefined after the loop
                if (!exit.dead && keySymbol) {
                    std::unordered_map<const AstSymbol*, AstTypeSet>::iterator it{ exit.vars.find(keySymbol) };
                    if (it != exit.vars.end()) {
                        it->second = it->second.Union(AstTypeSet::Of(ADT_UNDEFINED));
                    }
                }
                m_env = exit;
            }

            void Visit(AstSwitch& node) override {
                Eval(node.value.get());
                bool hasDefault{};
                for (AstSwitchCase& c : node.cases) {
                    if (c.isDefault) {
                        hasDefault = true;
                    } else {
                        Eval(c.value.get());
                    }
                }

                TypeEnv base{ m_env };
                m_jumps.push_back({ false });
                // a case continues in the next one if it doesn't break
                TypeEnv previous{ DeadEnv() };
                for (AstSwitchCase& c : node.cases) {
                    m_env = Join(base, previous);
                    Exec(c.stmts);
                    previous = m_env;
                }

                JumpContext context{ std::move(m_jumps.back()) };
                m_jumps.pop_back();
                TypeEnv exit{ previous };
                for (const TypeEnv& env : context.breaks) {
                    exit = Join(exit, env);
                }
                if (!hasDefault) {
                    exit = Join(exit, base);
                }
                m_env = exit;
            }

            void Visit(AstOperator& node) override {
                switch (node.op) {
                case OPERATOR_BREAK:
                    if (!m_env.dead && !m_jumps.empty()) {
                        m_jumps.back().breaks.push_back(m_env);
                    }
                    m_env = DeadEnv();
                    break;
                case OPERATOR_CONTINUE:
                    for (size_t i = m_jumps.size(); i > 0; i--) {
                        if (m_jumps[i - 1].loop) {
                            if (!m_env.dead) {
                                m_jumps[i - 1].continues.push_back(m_env);
                            }
                            break;
                        }
                    }
                    m_env = DeadEnv();
                    break;
                case OPERATOR_RETURN:
                    Eval(node.value.get());
                    m_env = DeadEnv();
                    break;
                case OPERATOR_WAIT:
                    Eval(node.value.get());
                    break;
                case OPERATOR_GOTO:
                case OPERATOR_JUMPDEV:
                    break; // the types of the variables are unknown in the functions using it
                }
            }

            void Visit(AstNop& node) override { Eval(node.count.get()); }

            void Visit(AstDevOp& node) override { Eval(node.value.get()); }

            void Visit(AstArrayUnpack& node) override {
                Eval(node.value.get());
                for (const AstNamedLoc& named : node.names) {
                    Assign(m_scope ? m_scope->Find(named.name) : nullptr, AstTypeSet::Any());
                }
            }

            /*
             * Top level
             */

            void Visit(AstStaticAssert& node) override {
                m_env = TypeEnv{};
                Eval(node.condition.get());
            }

            void Visit(AstConstExpr& node) override {
                m_env = TypeEnv{};
                AstTypeSet types{ Eval(node.value.get()) };
                node.SetTypes(types);
                const AstSymbol* symbol{ m_progScope ? m_progScope->Find(Lower(node.name)) : nullptr };
                if (symbol) {
                    m_constTypes[symbol] = types;
                }
            }
        };
    } // namespace

    void ComputeAstTypes(AstProg& prog, std::vector<AstDiagnostic>& diagnostics, const AstResolveContext* context) {
        if (!prog.scope) {
            std::vector<AstDiagnostic> ignored{};
            ResolveAstNames(prog, nullptr, ignored);
        }

        AstTypeVisitor visitor{ diagnostics, prog.scope.get(), context };
        prog.VisitChildren(visitor);

        // ADT_FUNCTION is the type of a function reference or of a lambda, not of a function declaration
        for (NodePtr& item : prog.items) {
            if (AstFunction* func = item->As<AstFunction>()) {
                func->SetTypes(AstTypeSet::Any());
            } else if (AstClassDef* cls = item->As<AstClassDef>()) {
                for (std::unique_ptr<AstFunction>& method : cls->functions) {
                    method->SetTypes(AstTypeSet::Any());
                }
            }
        }
    }
} // namespace tool::gsc::ast
