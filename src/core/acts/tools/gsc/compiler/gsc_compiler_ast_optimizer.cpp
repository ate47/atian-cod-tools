#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <tools/gsc/gsc_opcodes.hpp>

namespace tool::gsc::ast {
    namespace {
        // max length of a string constant, same limit as the compiler (it can't register longer strings)
        constexpr size_t MAX_STRING_LENGTH = 255;

        // overflow checks, the signed overflows can't be computed (undefined behavior), the VM integers are signed 64
        // bits
        bool AddOverflows(int64_t a, int64_t b) { return (b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b); }

        bool SubOverflows(int64_t a, int64_t b) { return (b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b); }

        bool MulOverflows(int64_t a, int64_t b) {
            if (a > 0) {
                return b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a;
            }
            if (b > 0) {
                return a < INT64_MIN / b;
            }
            return a != 0 && b < INT64_MAX / a;
        }

        // value of a constant node
        struct ConstValue {
            enum Kind { NONE, INT, FLOAT, STRING };
            Kind kind{ NONE };
            int64_t intValue{};
            float floatValue{};
            std::string stringValue{};

            bool IsNumber() const { return kind == INT || kind == FLOAT; }
            float AsFloat() const { return kind == INT ? (float)intValue : floatValue; }
        };

        bool GetConst(const AstExpr* expr, ConstValue& out) {
            if (!expr) {
                return false;
            }
            if (const AstInteger* num = expr->As<AstInteger>()) {
                out.kind = ConstValue::INT;
                out.intValue = num->value;
                return true;
            }
            if (const AstFloat* num = expr->As<AstFloat>()) {
                out.kind = ConstValue::FLOAT;
                out.floatValue = num->value;
                return true;
            }
            if (const AstString* str = expr->As<AstString>()) {
                out.kind = ConstValue::STRING;
                out.stringValue = str->value;
                return true;
            }
            return false;
        }

        // check if a node is the constant 0 (integer or float)
        bool IsZero(const AstExpr* expr) {
            if (!expr) {
                return false;
            }
            if (const AstInteger* num = expr->As<AstInteger>()) {
                return num->value == 0;
            }
            if (const AstFloat* num = expr->As<AstFloat>()) {
                return num->value == 0;
            }
            return false;
        }

        std::string Lower(std::string_view name) {
            std::string res{ name };
            for (char& c : res) {
                c = (char)std::tolower((unsigned char)c);
            }
            return res;
        }

        // check if a node is a constant that can be copied: a literal, a vector of constants or a function reference
        bool IsConstant(const AstExpr& expr) {
            switch (expr.GetType()) {
            case AST_INTEGER:
            case AST_FLOAT:
            case AST_BOOL:
            case AST_UNDEFINED:
            case AST_STRING:
            case AST_ISTRING:
            case AST_HASH_STRING:
            case AST_ANIMTREE:
            case AST_ANIM_REF:
                return true;
            case AST_VECTOR: {
                const AstVector& vec{ *expr.As<AstVector>() };
                return vec.x && vec.y && vec.z && IsConstant(*vec.x) && IsConstant(*vec.y) && IsConstant(*vec.z);
            }
            case AST_FUNCTION_REF:
                return expr.As<AstFunctionRef>()->kind != FUNCREF_LVALUE;
            default:
                return false;
            }
        }

        // copy a constant (see IsConstant), the copy is located at loc
        ExprPtr CloneConstant(const AstExpr& expr, const Location& loc) {
            ExprPtr res{};
            switch (expr.GetType()) {
            case AST_INTEGER: {
                std::unique_ptr<AstInteger> node{ std::make_unique<AstInteger>() };
                node->value = expr.As<AstInteger>()->value;
                res = std::move(node);
                break;
            }
            case AST_FLOAT: {
                std::unique_ptr<AstFloat> node{ std::make_unique<AstFloat>() };
                node->value = expr.As<AstFloat>()->value;
                res = std::move(node);
                break;
            }
            case AST_BOOL: {
                std::unique_ptr<AstBool> node{ std::make_unique<AstBool>() };
                node->value = expr.As<AstBool>()->value;
                res = std::move(node);
                break;
            }
            case AST_UNDEFINED:
                res = std::make_unique<AstUndefined>();
                break;
            case AST_STRING: {
                std::unique_ptr<AstString> node{ std::make_unique<AstString>() };
                node->value = expr.As<AstString>()->value;
                res = std::move(node);
                break;
            }
            case AST_ISTRING: {
                std::unique_ptr<AstIString> node{ std::make_unique<AstIString>() };
                node->value = expr.As<AstIString>()->value;
                res = std::move(node);
                break;
            }
            case AST_HASH_STRING: {
                const AstHashString& from{ *expr.As<AstHashString>() };
                std::unique_ptr<AstHashString> node{ std::make_unique<AstHashString>() };
                node->typeChar = from.typeChar;
                node->value = from.value;
                node->hash = from.hash;
                res = std::move(node);
                break;
            }
            case AST_ANIMTREE: {
                std::unique_ptr<AstAnimTree> node{ std::make_unique<AstAnimTree>() };
                node->name = expr.As<AstAnimTree>()->name;
                res = std::move(node);
                break;
            }
            case AST_ANIM_REF: {
                const AstAnimRef& from{ *expr.As<AstAnimRef>() };
                std::unique_ptr<AstAnimRef> node{ std::make_unique<AstAnimRef>() };
                node->tree = from.tree;
                node->anim = from.anim;
                res = std::move(node);
                break;
            }
            case AST_VECTOR: {
                const AstVector& from{ *expr.As<AstVector>() };
                std::unique_ptr<AstVector> node{ std::make_unique<AstVector>() };
                node->x = CloneConstant(*from.x, loc);
                node->y = CloneConstant(*from.y, loc);
                node->z = CloneConstant(*from.z, loc);
                res = std::move(node);
                break;
            }
            case AST_FUNCTION_REF: {
                const AstFunctionRef& from{ *expr.As<AstFunctionRef>() };
                std::unique_ptr<AstFunctionRef> node{ std::make_unique<AstFunctionRef>() };
                node->kind = from.kind;
                node->nsp = from.nsp;
                node->path = from.path;
                node->name = from.name;
                res = std::move(node);
                break;
            }
            default:
                return nullptr;
            }
            res->loc = loc;
            res->SetTypes(expr.types);
            return res;
        }

        ExprPtr MakeInt(int64_t value) {
            std::unique_ptr<AstInteger> node{ std::make_unique<AstInteger>() };
            node->value = value;
            node->SetTypes(AstTypeSet::Of(ADT_INTEGER));
            return node;
        }

        ExprPtr MakeBool(bool value) { return MakeInt(value ? 1 : 0); }

        ExprPtr MakeFloat(float value) {
            if (!std::isfinite(value)) {
                return nullptr;
            }
            std::unique_ptr<AstFloat> node{ std::make_unique<AstFloat>() };
            node->value = value;
            node->SetTypes(AstTypeSet::Of(ADT_FLOAT));
            return node;
        }

        ExprPtr MakeString(std::string&& value) {
            if (value.length() > MAX_STRING_LENGTH) {
                return nullptr; // the compiler would refuse it
            }
            std::unique_ptr<AstString> node{ std::make_unique<AstString>() };
            node->value = std::move(value);
            node->SetTypes(AstTypeSet::Of(ADT_STRING));
            return node;
        }

        // "test" + 5 -> "test5", the other types of constants (floats) can't be converted without knowing the VM format
        bool ToStringConst(const ConstValue& value, std::string& out) {
            switch (value.kind) {
            case ConstValue::STRING:
                out = value.stringValue;
                return true;
            case ConstValue::INT:
                out = std::to_string(value.intValue);
                return true;
            default:
                return false;
            }
        }

        ExprPtr FoldIntegers(AstBinaryOp op, int64_t a, int64_t b) {
            int64_t res;
            switch (op) {
            case BINOP_ADD:
                if (AddOverflows(a, b)) {
                    return nullptr;
                }
                res = a + b;
                break;
            case BINOP_SUB:
                if (SubOverflows(a, b)) {
                    return nullptr;
                }
                res = a - b;
                break;
            case BINOP_MUL:
                if (MulOverflows(a, b)) {
                    return nullptr;
                }
                res = a * b;
                break;
            case BINOP_MOD:
                if (a < 0 || b <= 0) {
                    return nullptr; // the sign of the result depends on the implementation
                }
                res = a % b;
                break;
            case BINOP_BIT_OR:
                res = a | b;
                break;
            case BINOP_BIT_XOR:
                res = a ^ b;
                break;
            case BINOP_BIT_AND:
                res = a & b;
                break;
            case BINOP_SHL:
                if (a < 0 || b < 0 || b >= 64 || a > (INT64_MAX >> b)) {
                    return nullptr; // overflow
                }
                res = a << b;
                break;
            case BINOP_SHR:
                if (a < 0 || b < 0 || b >= 64) {
                    return nullptr;
                }
                res = a >> b;
                break;
            case BINOP_EQ:
                return MakeBool(a == b);
            case BINOP_NE:
                return MakeBool(a != b);
            case BINOP_LT:
                return MakeBool(a < b);
            case BINOP_LE:
                return MakeBool(a <= b);
            case BINOP_GT:
                return MakeBool(a > b);
            case BINOP_GE:
                return MakeBool(a >= b);
            default:
                // integer divisions aren't computed, the result can be a float for the VM
                return nullptr;
            }
            return MakeInt(res);
        }

        ExprPtr FoldFloats(AstBinaryOp op, float a, float b) {
            switch (op) {
            case BINOP_ADD:
                return MakeFloat(a + b);
            case BINOP_SUB:
                return MakeFloat(a - b);
            case BINOP_MUL:
                return MakeFloat(a * b);
            case BINOP_DIV:
                return b == 0 ? nullptr : MakeFloat(a / b);
            case BINOP_EQ:
                return MakeBool(a == b);
            case BINOP_NE:
                return MakeBool(a != b);
            case BINOP_LT:
                return MakeBool(a < b);
            case BINOP_LE:
                return MakeBool(a <= b);
            case BINOP_GT:
                return MakeBool(a > b);
            case BINOP_GE:
                return MakeBool(a >= b);
            default:
                return nullptr;
            }
        }

        // fold an operation between 2 constants
        // compare 2 strings ignoring the case
        bool EqualsIgnoreCase(const std::string& a, const std::string& b) {
            if (a.size() != b.size()) {
                return false;
            }
            for (size_t i = 0; i < a.size(); i++) {
                if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) {
                    return false;
                }
            }
            return true;
        }

        ExprPtr FoldBinaryConsts(AstBinaryOp op, const ConstValue& a, const ConstValue& b) {
            if (a.kind == ConstValue::STRING && b.kind == ConstValue::STRING &&
                (op == BINOP_EQ || op == BINOP_NE || op == BINOP_SUPER_EQ || op == BINOP_SUPER_NE)) {
                bool equals;
                if (a.stringValue == b.stringValue) {
                    equals = true;
                } else if (EqualsIgnoreCase(a.stringValue, b.stringValue)) {
                    // the result depends on the case sensitivity of the VM
                    return nullptr;
                } else {
                    equals = false;
                }
                bool negate{ op == BINOP_NE || op == BINOP_SUPER_NE };
                return MakeBool(equals != negate);
            }

            if (op == BINOP_ADD && (a.kind == ConstValue::STRING || b.kind == ConstValue::STRING)) {
                std::string left;
                std::string right;
                if (!ToStringConst(a, left) || !ToStringConst(b, right)) {
                    return nullptr;
                }
                return MakeString(left + right);
            }

            if (!a.IsNumber() || !b.IsNumber()) {
                return nullptr;
            }

            if (a.kind == ConstValue::INT && b.kind == ConstValue::INT) {
                return FoldIntegers(op, a.intValue, b.intValue);
            }
            return FoldFloats(op, a.AsFloat(), b.AsFloat());
        }

        /*
         * Visitor computing the hash of the hash strings
         */
        class AstHashComputer : public AbstractAstNodeVisitor {
            tool::gsc::opcode::VmInfo& m_vmInfo;
            std::vector<AstDiagnostic>& m_diagnostics;

          public:
            using AbstractAstNodeVisitor::Visit;

            AstHashComputer(tool::gsc::opcode::VmInfo& vmInfo, std::vector<AstDiagnostic>& diagnostics)
                : m_vmInfo(vmInfo), m_diagnostics(diagnostics) {}

            void Visit(AstNode& node) override { node.VisitChildren(*this); }

            void Visit(AstHashString& node) override {
                tool::gsc::opcode::VmHashFunc* func{ m_vmInfo.GetVMHashOPCode(node.typeChar) };
                if (!func) {
                    return; // type not available for this vm, it is reported by the compiler
                }

                const char* str{ node.value.c_str() };

                uint64_t pattern;
                if (hash::TryHashPattern(str, pattern)) {
                    // hash_123, the hash is in the string
                    node.hash = pattern;
                    return;
                }

                node.hash = (*func)(str);
                if (!node.hash && !node.value.empty()) {
                    m_diagnostics.emplace_back(
                        AST_DIAG_ERROR,
                        node.loc,
                        std::format("Can't hash the string '{}' with the type {}", node.value, node.typeChar)
                    );
                }
            }
        };

        /*
         * Visitor replacing the constant expressions by their value.
         *
         * A visitor can't replace the node it is visiting, so the expressions are visited with Optimize(slot), the
         * slot (the unique_ptr owning the expression) is stored in m_slot while the expression is visited. The Visit
         * functions of the operators (binary, unary, ternary) use it to replace themselves by their result, after the
         * optimization of their children, so the children are always optimized before their parent.
         *
         * The left values (assignment targets, ++/-- targets, ...) aren't visited with Optimize, they are never
         * replaced.
         */
        class AstOptimizer : public AbstractAstNodeVisitor {
            std::vector<AstDiagnostic>& m_diagnostics;
            // info of the VM, null to ignore the hashes
            tool::gsc::opcode::VmInfo* m_vmInfo;
            // symbols of the script, used to find the constexpr
            const AstScope* m_progScope;
            // values of the constexpr(value), can be null
            std::vector<AstConstEvalResult>* m_evaluations;
            // current value of the constexpr already optimized
            std::unordered_map<const AstSymbol*, const AstExpr*> m_constants{};
            size_t m_folded{};
            // slot of the expression currently visited, only valid if it contains the visited node
            ExprPtr* m_slot{};

          public:
            using AbstractAstNodeVisitor::Visit;

            AstOptimizer(
                std::vector<AstDiagnostic>& diagnostics, tool::gsc::opcode::VmInfo* vmInfo, const AstScope* progScope,
                std::vector<AstConstEvalResult>* evaluations
            )
                : m_diagnostics(diagnostics), m_vmInfo(vmInfo), m_progScope(progScope), m_evaluations(evaluations) {}

            size_t GetFoldedCount() const { return m_folded; }

            /*
             * Warnings
             */

            void Warning(const Location& loc, const std::string& message) {
                m_diagnostics.emplace_back(AST_DIAG_WARNING, loc, message);
            }

            void Error(const Location& loc, const std::string& message) {
                m_diagnostics.emplace_back(AST_DIAG_ERROR, loc, message);
            }

            // report the operations that can't work with a constant right operand (a / 0, a << 64, ...)
            void CheckOperation(AstBinaryOp op, const AstExpr* right, const Location& loc, std::string_view opText) {
                switch (op) {
                case BINOP_DIV:
                    if (IsZero(right)) {
                        Warning(loc, std::format("Division by zero with the operator {}", opText));
                    }
                    break;
                case BINOP_MOD:
                    if (IsZero(right)) {
                        Warning(loc, std::format("Modulo by zero with the operator {}", opText));
                    }
                    break;
                case BINOP_SHL:
                case BINOP_SHR: {
                    const AstInteger* count{ right ? right->As<AstInteger>() : nullptr };
                    if (count && (count->value < 0 || count->value >= 64)) {
                        Warning(
                            loc,
                            std::format(
                                "Shift by {} with the operator {}, the count should be in 0-63",
                                count->value,
                                opText
                            )
                        );
                    }
                    break;
                }
                default:
                    break;
                }
            }

            /*
             * Visit helpers
             */

            // visit an expression and replace it in its slot if it can be optimized
            void Optimize(ExprPtr& expr) {
                if (!expr) {
                    return;
                }
                ExprPtr* previous{ m_slot };
                m_slot = &expr;
                expr->Visit(*this);
                m_slot = previous;
            }

            void Optimize(std::vector<ExprPtr>& exprs) {
                for (ExprPtr& expr : exprs) {
                    Optimize(expr);
                }
            }

            void Optimize(std::vector<AstKeyValue>& items) {
                for (AstKeyValue& item : items) {
                    Optimize(item.key);
                    Optimize(item.value);
                }
            }

            // visit a node without allowing its replacement (statements, left values, ...)
            void Descend(AstNode* node) {
                if (node) {
                    node->Visit(*this);
                }
            }

            void Descend(std::vector<StmtPtr>& stmts) {
                for (StmtPtr& stmt : stmts) {
                    Descend(stmt.get());
                }
            }

            // get the slot of a node visited with Optimize (null if the node can't be replaced), the slot is reset
            // so it can't be used by the children
            ExprPtr* TakeSlot(const AstExpr& node) {
                ExprPtr* slot{ m_slot };
                m_slot = nullptr;
                return slot && slot->get() == &node ? slot : nullptr;
            }

            // replace the node owning the slot by a new expression, the node is destroyed, it can't be used after
            void Replace(ExprPtr* slot, ExprPtr&& res) {
                if (!res->loc.line) {
                    // new node, an existing child keeps its location
                    res->loc = (*slot)->loc;
                }
                *slot = std::move(res);
                m_folded++;
            }

            /*
             * Hashes
             */

            // hash + "str", the hash supports the addition of data if its function returns a hash with a start
            ExprPtr AddStringToHash(AstBinary& node, AstHashString& hash, const AstString& str) {
                if (str.value.empty()) {
                    // hash(x + "") = hash(x)
                    return std::move(node.left);
                }
                if (!hash.hash && !hash.value.empty()) {
                    return nullptr; // the hash can't be computed, the error is already reported
                }

                tool::gsc::opcode::VmHashFunc* func{ m_vmInfo->GetVMHashOPCode(hash.typeChar) };
                if (!func) {
                    return nullptr;
                }

                uint64_t res{ (*func)(str.value.c_str(), hash.hash) };
                if (!res) {
                    Warning(node.opLoc, std::format("Can't add a string to the hash type '{}'", hash.typeChar));
                    return nullptr;
                }

                std::unique_ptr<AstHashString> added{ std::make_unique<AstHashString>() };
                added->typeChar = hash.typeChar;
                added->value = hash.value + str.value;
                added->hash = res;
                added->SetTypes(hash.types);
                return added;
            }

            // "str" + hash, the hash is added in hexadecimal after the string
            ExprPtr AddHashToString(const AstString& str, const AstHashString& hash) {
                if (!hash.hash && !hash.value.empty()) {
                    return nullptr; // the hash can't be computed, the error is already reported
                }
                return MakeString(std::format("{}{:016x}", str.value, hash.hash));
            }

            // optimize an addition with a hash, only hash + string and string + hash are optimized
            ExprPtr FoldHashAddition(AstBinary& node) {
                AstHashString* leftHash{ node.left->As<AstHashString>() };
                const AstString* rightString{ node.right->As<AstString>() };
                if (leftHash && rightString) {
                    return AddStringToHash(node, *leftHash, *rightString);
                }

                const AstString* leftString{ node.left->As<AstString>() };
                const AstHashString* rightHash{ node.right->As<AstHashString>() };
                if (leftString && rightHash) {
                    return AddHashToString(*leftString, *rightHash);
                }
                return nullptr;
            }

            /*
             * Operators, the folds
             */

            void Visit(AstBinary& node) override {
                ExprPtr* slot{ TakeSlot(node) };
                Optimize(node.left);
                Optimize(node.right);
                CheckOperation(node.op, node.right.get(), node.opLoc, magic_enum::enum_name(node.op));
                if (!slot) {
                    return;
                }

                if (node.op == BINOP_COALESCE) {
                    ConstValue left;
                    if (node.left->Is<AstUndefined>()) {
                        Replace(slot, std::move(node.right)); // undefined ?? a -> a
                    } else if (GetConst(node.left.get(), left)) {
                        Replace(slot, std::move(node.left)); // 1 ?? a -> 1, a isn't evaluated
                    }
                    return;
                }

                if (node.op == BINOP_ADD && m_vmInfo &&
                    (node.left->Is<AstHashString>() || node.right->Is<AstHashString>())) {
                    ExprPtr hashRes{ FoldHashAddition(node) };
                    if (hashRes) {
                        Replace(slot, std::move(hashRes));
                    }
                    return;
                }

                ConstValue left;
                ConstValue right;
                if (!GetConst(node.left.get(), left) || !GetConst(node.right.get(), right)) {
                    return;
                }
                ExprPtr res{ FoldBinaryConsts(node.op, left, right) };
                if (res) {
                    Replace(slot, std::move(res));
                }
            }

            void Visit(AstUnary& node) override {
                ExprPtr* slot{ TakeSlot(node) };
                Optimize(node.operand);
                if (!slot) {
                    return;
                }

                const AstInteger* num{ node.operand->As<AstInteger>() };
                if (!num) {
                    return;
                }
                if (node.op == "!") {
                    Replace(slot, MakeBool(!num->value));
                } else if (node.op == "~") {
                    Replace(slot, MakeInt(~num->value));
                }
            }

            void Visit(AstTernary& node) override {
                ExprPtr* slot{ TakeSlot(node) };
                Optimize(node.cond);
                Optimize(node.onTrue);
                Optimize(node.onFalse);
                if (!slot) {
                    return;
                }

                const AstInteger* cond{ node.cond->As<AstInteger>() };
                if (cond) {
                    Replace(slot, std::move(cond->value ? node.onTrue : node.onFalse));
                }
            }

            /*
             * Nodes with expressions
             */

            void Visit(AstNode& node) override {
                // no slot for the children
                m_slot = nullptr;
                node.VisitChildren(*this);
            }

            void Visit(AstVector& node) override {
                Optimize(node.x);
                Optimize(node.y);
                Optimize(node.z);
            }

            void Visit(AstArray& node) override { Optimize(node.items); }

            void Visit(AstStruct& node) override { Optimize(node.items); }

            void Visit(AstClassInit& node) override { Optimize(node.args); }

            void Visit(AstAssign& node) override {
                Descend(node.target.get()); // left value
                Optimize(node.value);

                // op= -> op
                if (node.op.size() > 1) {
                    std::optional<AstBinaryOp> op{
                        magic_enum::enum_cast<AstBinaryOp>(std::string_view{ node.op }.substr(0, node.op.size() - 1))
                    };
                    if (op) {
                        CheckOperation(*op, node.value.get(), node.opLoc, node.op);
                    }
                }
            }

            void Visit(AstIs& node) override { Optimize(node.value); }

            void Visit(AstCall& node) override {
                Optimize(node.self);
                Optimize(node.pointer);
                Optimize(node.args);
            }

            void Visit(AstMember& node) override {
                Optimize(node.object);
                Optimize(node.fieldExpr);
            }

            void Visit(AstIndex& node) override {
                Optimize(node.object);
                Optimize(node.index);
            }

            void Visit(AstExprStmt& node) override { Optimize(node.expr); }

            void Visit(AstIf& node) override {
                Optimize(node.cond);
                Descend(node.onTrue.get());
                Descend(node.onFalse.get());
            }

            void Visit(AstWhile& node) override {
                Optimize(node.cond);
                Descend(node.body.get());
            }

            void Visit(AstDoWhile& node) override {
                Descend(node.body.get());
                Optimize(node.cond);
            }

            void Visit(AstFor& node) override {
                Optimize(node.init);
                Optimize(node.cond);
                Optimize(node.step);
                Descend(node.body.get());
            }

            void Visit(AstForeach& node) override {
                Optimize(node.iterable);
                Descend(node.body.get());
            }

            void Visit(AstSwitch& node) override {
                Optimize(node.value);
                for (AstSwitchCase& c : node.cases) {
                    Optimize(c.value);
                    Descend(c.stmts);
                }
            }

            void Visit(AstOperator& node) override { Optimize(node.value); }

            void Visit(AstNop& node) override { Optimize(node.count); }

            void Visit(AstDevOp& node) override { Optimize(node.value); }

            void Visit(AstArrayUnpack& node) override { Optimize(node.value); }

            void Visit(AstFunction& node) override {
                Optimize(node.autoexecOrder);
                for (AstParam& param : node.params) {
                    Optimize(param.defaultValue);
                }
                Descend(node.body.get());
            }

            // constexpr(value): the value is computed and the operator is replaced by it
            void Visit(AstConstEval& node) override {
                ExprPtr* slot{ TakeSlot(node) };
                Optimize(node.value);
                if (!node.value) {
                    return; // syntax error
                }

                if (!IsConstant(*node.value)) {
                    Error(
                        node.value->loc.line ? node.value->loc : node.loc,
                        "The value of constexpr() isn't a constant"
                    );
                    return;
                }

                if (m_evaluations) {
                    m_evaluations->push_back({ node.loc, CloneConstant(*node.value, node.loc) });
                }
                if (slot) {
                    Replace(slot, CloneConstant(*node.value, node.loc)); // the operator is destroyed
                }
            }

            // replace the uses of a constexpr by a copy of its value
            void Visit(AstIdentifier& node) override {
                ExprPtr* slot{ TakeSlot(node) };
                if (!slot || !node.symbol || node.symbol->kind != SYM_CONSTEXPR) {
                    return;
                }
                std::unordered_map<const AstSymbol*, const AstExpr*>::const_iterator it{
                    m_constants.find(node.symbol)
                };
                if (it == m_constants.end()) {
                    return;
                }
                ExprPtr copy{ CloneConstant(*it->second, node.loc) };
                if (copy) {
                    Replace(slot, std::move(copy)); // the identifier is destroyed
                }
            }

            // the condition of a static assert should be a constant true number
            void Visit(AstStaticAssert& node) override {
                Optimize(node.condition);
                if (!node.condition) {
                    return; // syntax error
                }

                bool known{};
                bool value{};
                if (const AstInteger* num = node.condition->As<AstInteger>()) {
                    known = true;
                    value = num->value != 0;
                } else if (const AstBool* boolean = node.condition->As<AstBool>()) {
                    known = true;
                    value = boolean->value;
                } else if (const AstFloat* num = node.condition->As<AstFloat>()) {
                    known = true;
                    value = num->value != 0;
                }

                if (!known) {
                    Error(
                        node.condition->loc.line ? node.condition->loc : node.loc,
                        "The condition of the static assert isn't a constant number"
                    );
                } else if (!value) {
                    Error(
                        node.loc,
                        node.message.empty() ? std::string{ "Static assertion failed" }
                                             : std::format("Static assertion failed: {}", node.message)
                    );
                }
            }

            // the value of a constexpr should be a constant after the optimization
            void Visit(AstConstExpr& node) override {
                Optimize(node.value);
                if (!node.value) {
                    return; // syntax error
                }

                const AstSymbol* symbol{ m_progScope ? m_progScope->Find(Lower(node.name)) : nullptr };

                if (!IsConstant(*node.value)) {
                    Error(
                        node.value->loc.line ? node.value->loc : node.loc,
                        std::format("The value of the constexpr '{}' isn't a constant", node.name)
                    );
                    if (symbol) {
                        m_constants.erase(symbol);
                    }
                    return;
                }

                if (symbol) {
                    // the next uses of the name use this value
                    m_constants[symbol] = node.value.get();
                }
            }

            void Visit(AstClassDef& node) override {
                for (AstClassVar& var : node.vars) {
                    Optimize(var.defaultValue);
                }
                for (std::unique_ptr<AstFunction>& method : node.functions) {
                    Descend(method.get());
                }
            }
        };
    } // namespace

    bool IsAstConstant(const AstExpr& expr) { return IsConstant(expr); }

    size_t OptimizeGscAst(
        AstProg& prog, std::vector<AstDiagnostic>& diagnostics, tool::gsc::opcode::VmInfo* vmInfo,
        AstOptimizeScope scope, std::vector<AstConstEvalResult>* evaluations
    ) {
        AstOptimizer optimizer{ diagnostics, vmInfo, prog.scope.get(), evaluations };

        if (scope == AST_OPTIMIZE_CONSTEXPR) {
            // only the values of the constexpr, in the order of the script
            for (NodePtr& item : prog.items) {
                if (!item->Is<AstConstExpr>() && !item->Is<AstStaticAssert>()) {
                    continue;
                }
                if (vmInfo) {
                    AstHashComputer hashComputer{ *vmInfo, diagnostics };
                    item->Visit(hashComputer);
                }
                item->Visit(optimizer);
            }
            return optimizer.GetFoldedCount();
        }

        if (vmInfo) {
            AstHashComputer hashComputer{ *vmInfo, diagnostics };
            prog.VisitChildren(hashComputer);
        }
        prog.VisitChildren(optimizer);
        return optimizer.GetFoldedCount();
    }
} // namespace tool::gsc::ast
