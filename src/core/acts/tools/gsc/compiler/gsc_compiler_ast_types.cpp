#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

/*
 * Computation of the types of the AST nodes.
 *
 * The visitor computes the type of the children before the type of the parent. The types of the variables, the calls,
 * the members, ... are unknown (ADT_ANY), the constants have the type of their data and the operators have a type
 * depending on the type of their operands. When an operator is used with operands that can't work with it, a warning
 * is reported and the type of the result is ADT_ANY.
 */
namespace tool::gsc::ast {
    std::string_view TypeName(AstDataType type) {
        std::string_view name{ magic_enum::enum_name(type) };
        return name.empty() ? "unknown" : name;
    }

    namespace {
        bool IsInt(AstDataType type) { return type == ADT_INTEGER; }
        bool IsNumber(AstDataType type) { return type == ADT_INTEGER || type == ADT_FLOAT; }
        bool IsVector(AstDataType type) { return type == ADT_VECTOR2 || type == ADT_VECTOR3 || type == ADT_VECTOR4; }
        bool IsXHash(AstDataType type) {
            return type == ADT_XHASH || type == ADT_XHASH_ASSET || type == ADT_XHASH_DVAR || type == ADT_XHASH32 ||
                   type == ADT_XHASH_SCR;
        }

        class AstTypeVisitor : public AbstractAstNodeVisitor {
            std::vector<AstDiagnostic>& diagnostics;
            // types of the constexpr already defined
            std::unordered_map<std::string, AstDataType> constexprs{};

          public:
            AstTypeVisitor(std::vector<AstDiagnostic>& diagnostics) : diagnostics(diagnostics) {}

            void Warning(const Location& loc, const std::string& message) {
                diagnostics.emplace_back(AST_DIAG_WARNING, loc, message);
            }

            /*
             * Types
             */

            // type of the result of a bitwise operation (| ^ & << >>)
            AstDataType BitwiseType(AstDataType left, AstDataType right, const Location& loc, std::string_view op) {
                if (IsInt(left) && IsInt(right)) {
                    return ADT_INTEGER;
                }
                bool leftOk{ IsInt(left) || left == ADT_ANY };
                bool rightOk{ IsInt(right) || right == ADT_ANY };
                if (!leftOk || !rightOk) {
                    Warning(
                        loc,
                        std::format(
                            "The operator {} needs integers, but it is used with {} and {}",
                            op,
                            TypeName(left),
                            TypeName(right)
                        )
                    );
                }
                return ADT_ANY;
            }

            // type of the result of an arithmetic operation (+ - * / %)
            AstDataType ArithmeticType(AstDataType left, AstDataType right, const Location& loc, std::string_view op) {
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
                if (op == "+" && left != ADT_UNDEFINED && right != ADT_UNDEFINED) {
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
                Warning(
                    loc,
                    std::format("The operator {} can't be used with {} and {}", op, TypeName(left), TypeName(right))
                );
                return ADT_ANY;
            }

            // type of the result of the ?? operator
            static AstDataType CoalesceType(AstDataType left, AstDataType right) {
                if (left == ADT_UNDEFINED) {
                    // always the right value
                    return right;
                }
                // the type of the left value if it is defined, same logic as the other operators for ADT_ANY
                return left;
            }

            AstDataType BinaryType(AstBinaryOp op, AstDataType left, AstDataType right, const Location& loc) {
                std::string_view opName{ magic_enum::enum_name(op) };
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
                case BINOP_SHR:
                    return BitwiseType(left, right, loc, opName);
                case BINOP_ADD:
                case BINOP_SUB:
                case BINOP_MUL:
                case BINOP_DIV:
                case BINOP_MOD:
                    return ArithmeticType(left, right, loc, opName);
                case BINOP_COALESCE:
                    return CoalesceType(left, right);
                }
                return ADT_ANY;
            }

            // type of ++/--
            AstDataType IncDecType(AstDataType operand, const Location& loc, std::string_view op) {
                if (IsNumber(operand) || operand == ADT_ANY) {
                    return operand;
                }
                Warning(
                    loc,
                    std::format(
                        "The operator {} needs an integer or a float, but it is used with {}",
                        op,
                        TypeName(operand)
                    )
                );
                return ADT_ANY;
            }

            /*
             * Visitors, the children are visited first
             */

            using AbstractAstNodeVisitor::Visit;

            void Visit(AstNode& node) override { node.VisitChildren(*this); }

            void Visit(AstIdentifier& node) override {
                std::unordered_map<std::string, AstDataType>::iterator it{ constexprs.find(node.name) };
                node.dataType = it == constexprs.end() ? ADT_ANY : it->second;
            }

            void Visit(AstInteger& node) override { node.dataType = ADT_INTEGER; }
            void Visit(AstFloat& node) override { node.dataType = ADT_FLOAT; }
            void Visit(AstBool& node) override { node.dataType = ADT_INTEGER; }
            void Visit(AstUndefined& node) override { node.dataType = ADT_UNDEFINED; }
            void Visit(AstString& node) override { node.dataType = ADT_STRING; }
            void Visit(AstIString& node) override { node.dataType = ADT_LOCALIZED_STRING; }
            void Visit(AstHashString& node) override { node.dataType = ADT_XHASH; }
            void Visit(AstScrHash& node) override { node.dataType = ADT_XHASH_SCR; }
            void Visit(AstAnimTree& node) override { node.dataType = ADT_ANY; }
            void Visit(AstAnimRef& node) override { node.dataType = ADT_ANIMATION; }

            void Visit(AstVector& node) override {
                node.VisitChildren(*this);
                node.dataType = ADT_VECTOR3;
            }

            void Visit(AstArray& node) override {
                node.VisitChildren(*this);
                node.dataType = ADT_ARRAY;
            }

            void Visit(AstStruct& node) override {
                node.VisitChildren(*this);
                node.dataType = ADT_STRUCT;
            }

            void Visit(AstClassInit& node) override {
                node.VisitChildren(*this);
                node.dataType = ADT_STRUCT;
            }

            void Visit(AstFunctionRef& node) override {
                node.VisitChildren(*this);
                switch (node.kind) {
                case FUNCREF_LOCAL:
                case FUNCREF_NAMESPACE:
                    node.dataType = ADT_FUNCTION;
                    break;
                case FUNCREF_LAZY:
                    // function or undefined if the function can't be resolved, can't be expressed with one type
                    node.dataType = ADT_ANY;
                    break;
                case FUNCREF_LVALUE:
                    // reference to a variable, not a function
                    node.dataType = ADT_ANY;
                    break;
                }
            }

            // lambda, the declarations are reset to ADT_ANY by ComputeAstTypes
            void Visit(AstFunction& node) override {
                node.VisitChildren(*this);
                node.dataType = ADT_FUNCTION;
            }

            void Visit(AstUnary& node) override {
                node.VisitChildren(*this);
                AstDataType operand{ node.operand ? node.operand->dataType : ADT_ANY };
                if (node.op == "!") {
                    node.dataType = ADT_INTEGER; // bool
                } else if (IsInt(operand) || operand == ADT_ANY) {
                    node.dataType = operand;
                } else {
                    Warning(
                        node.loc,
                        std::format(
                            "The operator {} needs an integer, but it is used with {}",
                            node.op,
                            TypeName(operand)
                        )
                    );
                    node.dataType = ADT_ANY;
                }
            }

            void Visit(AstIncDec& node) override {
                node.VisitChildren(*this);
                AstDataType operand{ node.target ? node.target->dataType : ADT_ANY };
                node.dataType = IncDecType(operand, node.loc, node.increment ? "++" : "--");
            }

            void Visit(AstBinary& node) override {
                node.VisitChildren(*this);
                AstDataType left{ node.left ? node.left->dataType : ADT_ANY };
                AstDataType right{ node.right ? node.right->dataType : ADT_ANY };
                node.dataType = BinaryType(node.op, left, right, node.opLoc);
            }

            void Visit(AstTernary& node) override {
                node.VisitChildren(*this);
                AstDataType cond{ node.cond ? node.cond->dataType : ADT_ANY };
                if (!IsInt(cond) && cond != ADT_ANY) {
                    Warning(
                        node.cond->loc,
                        std::format("The condition of a ternary should be an integer, but it is {}", TypeName(cond))
                    );
                }
                AstDataType onTrue{ node.onTrue ? node.onTrue->dataType : ADT_ANY };
                AstDataType onFalse{ node.onFalse ? node.onFalse->dataType : ADT_ANY };
                node.dataType = onTrue == onFalse ? onTrue : ADT_ANY;
            }

            void Visit(AstAssign& node) override {
                node.VisitChildren(*this);
                AstDataType value{ node.value ? node.value->dataType : ADT_ANY };
                if (node.op == "=") {
                    node.dataType = value;
                    return;
                }
                // op= : use the type of the operation (target op value)
                std::optional<AstBinaryOp> op{
                    magic_enum::enum_cast<AstBinaryOp>(std::string_view{ node.op }.substr(0, node.op.size() - 1))
                };
                if (!op) {
                    node.dataType = ADT_ANY;
                    return;
                }
                AstDataType target{ node.target ? node.target->dataType : ADT_ANY };
                node.dataType = BinaryType(*op, target, value, node.opLoc);
            }

            void Visit(AstIs& node) override {
                node.VisitChildren(*this);
                node.dataType = ADT_INTEGER; // bool
            }

            void Visit(AstConstExpr& node) override {
                node.VisitChildren(*this);
                node.dataType = node.value ? node.value->dataType : ADT_ANY;
                constexprs[node.name] = node.dataType;
            }
        };
    } // namespace

    void ComputeAstTypes(AstProg& prog, std::vector<AstDiagnostic>& diagnostics) {
        AstTypeVisitor visitor{ diagnostics };
        prog.VisitChildren(visitor);

        // ADT_FUNCTION is the type of a function reference or of a lambda, not of a function declaration
        for (NodePtr& item : prog.items) {
            if (AstFunction* func = item->As<AstFunction>()) {
                func->dataType = ADT_ANY;
            } else if (AstClassDef* cls = item->As<AstClassDef>()) {
                for (std::unique_ptr<AstFunction>& method : cls->functions) {
                    method->dataType = ADT_ANY;
                }
            }
        }
    }
} // namespace tool::gsc::ast
