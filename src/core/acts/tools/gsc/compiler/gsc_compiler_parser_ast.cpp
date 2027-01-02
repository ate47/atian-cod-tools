#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>
#include <tools/gsc/compiler/gsc_compiler_grammar.hpp>
#include <tools/gsc/compiler/gsc_compiler_parser_ast.hpp>
#include <tools/gsc/compiler/gsc_compiler_script_object.hpp>
#include <utils/data_utils.hpp>

/*
 * AST version of gsc_compiler_parser.cpp.
 *
 * Compile the AST built by gsc_compiler_ast.cpp into the assembly nodes used by the CompileObject/FunctionObject,
 * the generated code is the same as the one generated from the ANTLR rules by gsc_compiler_parser.cpp.
 */
namespace tool::gsc::compiler {
    using namespace tool::gsc::opcode;
    using namespace tool::gsc::ast;

    namespace {
        constexpr size_t MAX_CONSTEXPR_DEPTH = 64;

        constexpr byte INVALID_VECTOR_FLAGS = 0xFF;

        bool FindConstVectorCommon(float& x, float& y, float& z, float& common) {
            common = x;
            if (y != 0) {
                if (!common) {
                    common = y;
                } else if (y != common && y != -common) {
                    return false;
                }
            }
            if (z != 0) {
                if (!common) {
                    common = z;
                } else if (z != common && z != -common) {
                    return false;
                }
            }

            if (common != 0 && common != 1 && common != -1) {
                if (common < 0) {
                    common *= -1;
                }
                x /= common;
                y /= common;
                z /= common;
                return true;
            }
            // no scale required
            return false;
        }

        byte ToConstVectorFlags(float x, float y, float z) {
            // 0 = 0, 1 = -1, 2 = 1
            byte flag{};

            if (x == -1) {
                flag |= 1 << 4;
            } else if (x == 1) {
                flag |= 2 << 4;
            } else if (x != 0) {
                return INVALID_VECTOR_FLAGS;
            }

            if (y == -1) {
                flag |= 1 << 2;
            } else if (y == 1) {
                flag |= 2 << 2;
            } else if (y != 0) {
                return INVALID_VECTOR_FLAGS;
            }

            if (z == -1) {
                flag |= 1;
            } else if (z == 1) {
                flag |= 2;
            } else if (z != 0) {
                return INVALID_VECTOR_FLAGS;
            }

            return flag;
        }

        size_t LineOf(const AstNode* node) { return node->loc.line; }

        bool IsVarArgName(std::string_view name) {
            constexpr std::string_view vararg{ "vararg" };
            return std::ranges::equal(name, vararg, [](char a, char b) { return std::tolower((byte)a) == b; });
        }

        bool IsVarArg(const AstExpr* expr) {
            const AstIdentifier* idf{ expr ? expr->As<AstIdentifier>() : nullptr };
            return idf && IsVarArgName(idf->name);
        }

        // find if vararg can be modified, in this case vararg.size can't be replaced by varargcount
        class VarArgWriteScanner : public AbstractAstNodeVisitor {
            // check a left value: vararg, vararg[i], vararg.field, ...
            void CheckTarget(const AstExpr* target) {
                while (target) {
                    if (const AstMember* member{ target->As<AstMember>() }) {
                        target = member->object.get();
                    } else if (const AstIndex* index{ target->As<AstIndex>() }) {
                        target = index->object.get();
                    } else {
                        found = found || IsVarArg(target);
                        return;
                    }
                }
            }

          public:
            using AbstractAstNodeVisitor::Visit;
            bool found{};

            void Visit(AstNode& node) override { node.VisitChildren(*this); }

            void Visit(AstAssign& node) override {
                CheckTarget(node.target.get());
                node.VisitChildren(*this);
            }

            void Visit(AstIncDec& node) override {
                CheckTarget(node.target.get());
                node.VisitChildren(*this);
            }

            void Visit(AstArrayUnpack& node) override {
                for (const AstNamedLoc& name : node.names) {
                    found = found || IsVarArgName(name.name);
                }
                node.VisitChildren(*this);
            }

            void Visit(AstForeach& node) override {
                found = found || IsVarArgName(node.key) || IsVarArgName(node.value);
                node.VisitChildren(*this);
            }

            void Visit(AstFunctionRef& node) override {
                // &vararg
                if (node.kind == FUNCREF_LVALUE) {
                    CheckTarget(node.target.get());
                }
                node.VisitChildren(*this);
            }
        };

        bool IsVarArgModified(AstNode* body) {
            VarArgWriteScanner scanner{};
            if (body) {
                body->Visit(scanner);
            }
            return scanner.found;
        }

        class AstCompiler {
            CompileObject& obj;
            // functions where vararg.size can be replaced by varargcount
            std::unordered_set<const FunctionObject*> varArgCountFuncs{};
            std::unordered_map<uint64_t, const AstExpr*> m_constexprs{};
            size_t m_constexprDepth{};

          public:
            AstCompiler(CompileObject& obj) : obj(obj) {}

            /*
             * Messages
             */

            void Log(core::logs::loglevel lvl, const Location& loc, const std::string& msg) {
                obj.info.container.PrintLineMessage(lvl, loc.line, loc.column, msg);
            }

            void Error(const AstNode* node, const std::string& msg) { Log(core::logs::LVL_ERROR, node->loc, msg); }
            void Error(const Location& loc, const std::string& msg) { Log(core::logs::LVL_ERROR, loc, msg); }
            void Warning(const AstNode* node, const std::string& msg) { Log(core::logs::LVL_WARNING, node->loc, msg); }

            /*
             * Constants
             */

            const AstExpr* FindConstExpr(const AstExpr* expr) const {
                const AstIdentifier* idf{ expr->As<AstIdentifier>() };
                if (!idf) {
                    return nullptr;
                }
                std::unordered_map<uint64_t, const AstExpr*>::const_iterator it{
                    m_constexprs.find(hash::Hash64(idf->name.c_str()))
                };
                if (it == m_constexprs.end()) {
                    return nullptr;
                }
                return it->second;
            }

            bool EvalInt(const AstExpr* expr, int64_t& out, size_t depth = 0) const {
                if (depth > MAX_CONSTEXPR_DEPTH) {
                    return false;
                }
                switch (expr->GetType()) {
                case AST_IDENTIFIER: {
                    const AstExpr* ce{ FindConstExpr(expr) };
                    return ce && EvalInt(ce, out, depth + 1);
                }
                case AST_INTEGER:
                    out = expr->As<AstInteger>()->value;
                    return true;
                case AST_BOOL:
                    out = expr->As<AstBool>()->value ? 1 : 0;
                    return true;
                case AST_CONST_EVAL:
                    // constexpr(value), replaced by the optimizer
                    return EvalInt(expr->As<AstConstEval>()->value.get(), out, depth + 1);
                case AST_UNARY: {
                    const AstUnary* un{ expr->As<AstUnary>() };
                    int64_t v;
                    if (!EvalInt(un->operand.get(), v, depth + 1)) {
                        return false;
                    }
                    if (un->op == "!") {
                        out = !v ? 1 : 0;
                        return true;
                    }
                    if (un->op == "~") {
                        out = ~v;
                        return true;
                    }
                    return false;
                }
                case AST_BINARY: {
                    const AstBinary* bin{ expr->As<AstBinary>() };
                    int64_t v1;
                    int64_t v2;
                    if (!EvalInt(bin->left.get(), v1, depth + 1) || !EvalInt(bin->right.get(), v2, depth + 1)) {
                        return false;
                    }
                    switch (bin->op) {
                    case BINOP_COALESCE:
                        out = v1 ? v1 : v2;
                        break;
                    case BINOP_AND:
                        out = v1 && v2 ? 1 : 0;
                        break;
                    case BINOP_OR:
                        out = v1 || v2 ? 1 : 0;
                        break;
                    case BINOP_LT:
                        out = v1 < v2 ? 1 : 0;
                        break;
                    case BINOP_GT:
                        out = v1 > v2 ? 1 : 0;
                        break;
                    case BINOP_EQ:
                    case BINOP_SUPER_EQ:
                        out = v1 == v2 ? 1 : 0;
                        break;
                    case BINOP_NE:
                    case BINOP_SUPER_NE:
                        out = v1 != v2 ? 1 : 0;
                        break;
                    case BINOP_LE:
                    case BINOP_LE_SUPER_EQ:
                        out = v1 <= v2 ? 1 : 0;
                        break;
                    case BINOP_GE:
                    case BINOP_GE_SUPER_EQ:
                        out = v1 >= v2 ? 1 : 0;
                        break;
                    case BINOP_ADD:
                        out = v1 + v2;
                        break;
                    case BINOP_SUB:
                        out = v1 - v2;
                        break;
                    case BINOP_DIV:
                        if (!v2) {
                            return false;
                        }
                        out = v1 / v2;
                        break;
                    case BINOP_MUL:
                        out = v1 * v2;
                        break;
                    case BINOP_MOD:
                        if (!v2) {
                            return false;
                        }
                        out = v1 % v2;
                        break;
                    case BINOP_BIT_OR:
                        out = v1 | v2;
                        break;
                    case BINOP_BIT_XOR:
                        out = v1 ^ v2;
                        break;
                    case BINOP_SHL:
                        out = v1 << v2;
                        break;
                    case BINOP_SHR:
                        out = v1 >> v2;
                        break;
                    case BINOP_BIT_AND:
                        out = v1 & v2;
                        break;
                    default:
                        return false;
                    }
                    return true;
                }
                default:
                    return false;
                }
            }

            // evaluate an integer, print an error if the value isn't a constant
            bool EvalIntError(const AstExpr* expr, int64_t& out) {
                if (EvalInt(expr, out)) {
                    return true;
                }
                Error(expr, "Not a valid const number");
                return false;
            }

            bool EvalFloat(const AstExpr* expr, float& out, size_t depth = 0) const {
                if (depth > MAX_CONSTEXPR_DEPTH) {
                    return false;
                }
                switch (expr->GetType()) {
                case AST_IDENTIFIER: {
                    const AstExpr* ce{ FindConstExpr(expr) };
                    return ce && EvalFloat(ce, out, depth + 1);
                }
                case AST_INTEGER:
                    out = (float)expr->As<AstInteger>()->value;
                    return true;
                case AST_FLOAT:
                    out = expr->As<AstFloat>()->value;
                    return true;
                default:
                    return false;
                }
            }

            const AstExpr* ResolveConst(const AstExpr* expr) const {
                for (size_t i = 0; i < MAX_CONSTEXPR_DEPTH; i++) {
                    const AstExpr* ce{ FindConstExpr(expr) };
                    if (!ce) {
                        break;
                    }
                    expr = ce;
                }
                return expr;
            }

            bool TryStringValue(const AstExpr* expr, std::string& output) {
                const AstString* str{ ResolveConst(expr)->As<AstString>() };
                if (!str) {
                    Error(expr, "Not a string expression, only string node available");
                    return false;
                }
                output = str->value;
                return true;
            }

            bool TryHashValue(const AstExpr* expr, uint64_t& output) {
                const AstExpr* res{ ResolveConst(expr) };
                if (const AstHashString* hs = res->As<AstHashString>()) {
                    char type{ hs->typeChar };
                    VmHashFunc* func{ obj.vmInfo->GetVMHashOPCode(type) };
                    if (!func) {
                        Error(expr, std::format("Hash type not available for this vm: {}", type));
                        return false;
                    }

                    const char* ss{ hs->value.c_str() };

                    if (hs->hash) {
                        // already computed by the optimizer
                        output = hs->hash;
                        uint64_t pattern;
                        if (!hash::TryHashPattern(ss, pattern)) {
                            obj.AddHash(hs->value);
                        }
                        return true;
                    }

                    if (!hash::TryHashPattern(ss, output)) {
                        output = (*func)(ss);
                        if (!output) {
                            Error(expr, std::format("Can't hash the string '{}' with the type {}", hs->value, type));
                            return false;
                        }
                        obj.AddHash(hs->value);
                    }
                    return true;
                }
                if (const AstString* str = res->As<AstString>()) {
                    constexpr char type = '#'; // default type
                    std::unordered_map<char, VmHashFunc>::iterator ith{ obj.vmInfo->hashesFunc.find(type) };

                    if (ith == obj.vmInfo->hashesFunc.end()) {
                        Error(expr, std::format("Hash type not available for this vm: {}", type));
                        return false;
                    }

                    const char* ss{ str->value.c_str() };

                    if (!hash::TryHashPattern(ss, output)) {
                        output = ith->second(ss);
                        if (!output) {
                            Error(expr, std::format("Can't hash the string '{}' with the type {}", str->value, type));
                            return false;
                        }
                        obj.AddHash(str->value);
                    }
                    return true;
                }
                Error(expr, "Not a hash expression, only string or hash node available");
                return false;
            }

            // add a hash node, knownHash is the hash of the string if it is already known (0 otherwise)
            bool AddHashNode(
                const AstNode* at, char type, const std::string& sub, FunctionObject& fobj, uint64_t knownHash = 0
            ) {
                obj.AddHash(sub);
                VmHashFunc* func{ obj.vmInfo->GetVMHashOPCode(type) };

                if (!func) {
                    Error(at, std::format("Hash type not available for this vm: {}", type));
                    return false;
                }

                const char* ss{ sub.c_str() };

                uint64_t val{ knownHash };

                if (!val && !hash::TryHashPattern(ss, val)) {
                    val = (*func)(ss);
                    if (!val) {
                        Error(at, std::format("Can't hash the string '{}' with the type: {}", sub, type));
                        return false;
                    }
                }

                switch (func->size) {
                case 8:
                    fobj.AddNode(LineOf(at), new AscmNodeData<uint64_t>((uint64_t)val, func->opCode));
                    break;
                case 4:
                    fobj.AddNode(LineOf(at), new AscmNodeData<uint32_t>((uint32_t)val, func->opCode));
                    break;
                case 2:
                    fobj.AddNode(LineOf(at), new AscmNodeData<uint16_t>((uint16_t)val, func->opCode));
                    break;
                case 1:
                    fobj.AddNode(LineOf(at), new AscmNodeData<uint8_t>((uint8_t)val, func->opCode));
                    break;
                default:
                    Error(at, std::format("Invalid hash size definition: {} / {} bytes", type, func->size));
                    return false;
                }
                return true;
            }

            /*
             * Common builders
             */

            void AddOp(FunctionObject& fobj, const AstNode* at, OPCode op) {
                fobj.AddNode(LineOf(at), new AscmNodeOpCode(op));
            }

            void AddVarOp(FunctionObject& fobj, const AstNode* at, FunctionVar* var, OPCode op) {
                fobj.AddNode(LineOf(at), new AscmNodeVariable(var->id, op));
            }

            // add a global access node
            bool AddGlobal(FunctionObject& fobj, const AstNode* at, GlobalVariableDef& gv, OPCode op) {
                if (!obj.gscHandler->HasFlag(tool::gsc::GOHF_GLOBAL)) {
                    Error(at, std::format("{} is defined as a global, but the vm doesn't support globals", gv.name));
                    return false;
                }

                GlobalVarObject& decl = obj.globals[gv.name];

                if (!decl.def) {
                    decl.def = &gv;
                }

                AscmNodeGlobalVariable* gvar = new AscmNodeGlobalVariable(&gv, op);
                decl.nodes.emplace_back(gvar);
                fobj.AddNode(LineOf(at), gvar);
                return true;
            }

            void AddScriptCall(
                FunctionObject& fobj, const AstNode* at, OPCode op, byte params, uint64_t func, uint64_t nsp,
                uint8_t importFlags
            ) {
                AscmNodeFunctionCall* node = new AscmNodeFunctionCall(op, 0, params, func, nsp, obj.vmInfo);
                obj.AddImport(node, nsp, func, params, importFlags);
                fobj.AddNode(LineOf(at), node);
            }

            /*
             * Left values
             */

            bool CompileLValue(const AstExpr* expr, FunctionObject& fobj) {
                switch (expr->GetType()) {
                case AST_IDENTIFIER:
                    return CompileLValueIdentifier(expr->As<AstIdentifier>(), fobj);
                case AST_MEMBER: {
                    const AstMember* member{ expr->As<AstMember>() };
                    if (member->safe) {
                        // assume that it'll fail by itself if it is undefined so we don't need to do anything
                        Warning(expr, "Usage of ?. in a left value");
                    }
                    if (!member->fieldExpr) {
                        if (!CompileExpr(member->object.get(), fobj, true)) {
                            return false;
                        }
                        if (member->field == "size") {
                            Error(expr, ".size can't be used as a lvalue");
                            return false;
                        }
                        fobj.AddNode(member->fieldLoc.line, new AscmNodeOpCode(OPCODE_CastFieldObject));
                        fobj.AddNode(
                            member->fieldLoc.line,
                            fobj.CreateFieldHash(member->field, OPCODE_EvalFieldVariableRef)
                        );
                        return true;
                    }
                    if (!CompileExpr(member->fieldExpr.get(), fobj, true)) {
                        return false;
                    }
                    AddOp(fobj, member->fieldExpr.get(), OPCODE_CastCanon);

                    if (!CompileExpr(member->object.get(), fobj, true)) {
                        return false;
                    }
                    AddOp(fobj, member->object.get(), OPCODE_CastFieldObject);
                    AddOp(fobj, member->object.get(), OPCODE_EvalFieldVariableOnStackRef);
                    return true;
                }
                case AST_INDEX: {
                    const AstIndex* index{ expr->As<AstIndex>() };
                    if (!CompileExpr(index->index.get(), fobj, true)) {
                        return false;
                    }
                    if (!CompileLValue(index->object.get(), fobj)) {
                        return false;
                    }
                    AddOp(fobj, index->object.get(), OPCODE_EvalArrayRef);
                    return true;
                }
                default:
                    Error(expr, "Not a valid lvalue");
                    return false;
                }
            }

            bool CompileLValueIdentifier(const AstIdentifier* idf, FunctionObject& fobj) {
                const std::string& varName{ idf->name };

                const AstExpr* ce{ FindConstExpr(idf) };
                if (ce) {
                    if (m_constexprDepth >= MAX_CONSTEXPR_DEPTH) {
                        Error(idf, std::format("constexpr recursion for {}", varName));
                        return false;
                    }
                    m_constexprDepth++;
                    bool ok{ CompileLValue(ce, fobj) };
                    m_constexprDepth--;
                    if (!ok) {
                        Error(idf, std::format("error when using constexpr {}", varName));
                    }
                    return ok;
                }

                if (varName == "self") {
                    Error(idf, "self can't be used as a lvalue");
                    return false;
                }

                std::unordered_map<uint64_t, GlobalVariableDef>::iterator gvarIt{
                    fobj.m_vmInfo->globalvars.find(obj.vmInfo->HashField(varName))
                };

                if (gvarIt != fobj.m_vmInfo->globalvars.end()) {
                    GlobalVariableDef& gv = gvarIt->second;

                    if (gv.refOpCode != OPCODE_Undefined) {
                        AddOp(fobj, idf, gv.refOpCode);
                        return true;
                    }

                    if (!gv.getOpCode) {
                        return AddGlobal(fobj, idf, gv, OPCODE_GetGlobalObject);
                    }

                    Warning(idf, std::format("The {} global variable can't be used as a lvalue", gv.name));
                    return false;
                }

                std::pair<const char*, FunctionVar*> var{ fobj.RegisterVar(varName, true, 0) };

                if (var.first) {
                    Error(idf, var.first);
                    return false;
                }

                AddVarOp(fobj, idf, var.second, OPCODE_EvalLocalVariableRefCached);
                return true;
            }

            /*
             * Expressions
             */

            bool WarnUseless(const AstExpr* expr) {
                Warning(expr, "Ignored useless value");
                return true;
            }

            bool CompileExpr(const AstExpr* expr, FunctionObject& fobj, bool expressVal) {
                switch (expr->GetType()) {
                case AST_IDENTIFIER:
                    return CompileIdentifier(expr->As<AstIdentifier>(), fobj, expressVal);
                case AST_INTEGER:
                case AST_FLOAT:
                case AST_BOOL:
                case AST_UNDEFINED:
                case AST_STRING:
                case AST_ISTRING:
                case AST_HASH_STRING:
                case AST_ANIMTREE:
                case AST_ANIM_REF:
                    if (!expressVal) {
                        return WarnUseless(expr);
                    }
                    return CompileConstant(expr, fobj);
                case AST_VECTOR:
                    return CompileVector(expr->As<AstVector>(), fobj, expressVal);
                case AST_ARRAY:
                    return CompileArray(expr->As<AstArray>(), fobj, expressVal);
                case AST_STRUCT:
                    return CompileStruct(expr->As<AstStruct>(), fobj, expressVal);
                case AST_CLASS_INIT:
                    return CompileClassInit(expr->As<AstClassInit>(), fobj);
                case AST_FUNCTION_REF:
                    return CompileFunctionRef(expr->As<AstFunctionRef>(), fobj, expressVal);
                case AST_UNARY:
                    return CompileUnary(expr->As<AstUnary>(), fobj, expressVal);
                case AST_INC_DEC:
                    return CompileIncDec(expr->As<AstIncDec>(), fobj, expressVal);
                case AST_BINARY:
                    return CompileBinary(expr->As<AstBinary>(), fobj, expressVal);
                case AST_TERNARY:
                    return CompileTernary(expr->As<AstTernary>(), fobj, expressVal);
                case AST_ASSIGN:
                    return CompileAssign(expr->As<AstAssign>(), fobj, expressVal);
                case AST_IS:
                    return CompileIs(expr->As<AstIs>(), fobj, expressVal);
                case AST_CALL:
                    return CompileCall(expr->As<AstCall>(), fobj, expressVal);
                case AST_MEMBER:
                    return CompileMember(expr->As<AstMember>(), fobj, expressVal);
                case AST_INDEX: {
                    if (!expressVal) {
                        return WarnUseless(expr);
                    }
                    const AstIndex* index{ expr->As<AstIndex>() };
                    if (!CompileExpr(index->index.get(), fobj, true)) {
                        return false;
                    }
                    if (!CompileExpr(index->object.get(), fobj, true)) {
                        return false;
                    }
                    AddOp(fobj, expr, OPCODE_EvalArray);
                    return true;
                }
                case AST_CONST_EVAL:
                    // replaced by the value by the optimizer, the value is used if it wasn't optimized
                    return CompileExpr(expr->As<AstConstEval>()->value.get(), fobj, expressVal);
                case AST_FUNCTION:
                    return CompileLambda(expr->As<AstFunction>(), fobj, expressVal);
                case AST_ERROR_EXPR:
                    // syntax error, already reported by the parser
                    return false;
                default:
                    Error(expr, "Unhandled expression type");
                    return false;
                }
            }

            bool CompileIdentifier(const AstIdentifier* idf, FunctionObject& fobj, bool expressVal) {
                const std::string& varName{ idf->name };

                const AstExpr* ce{ FindConstExpr(idf) };
                if (ce) {
                    if (m_constexprDepth >= MAX_CONSTEXPR_DEPTH) {
                        Error(idf, std::format("constexpr recursion for {}", varName));
                        return false;
                    }
                    m_constexprDepth++;
                    bool ok{ CompileExpr(ce, fobj, expressVal) };
                    m_constexprDepth--;
                    if (!ok) {
                        Error(idf, std::format("error when using constexpr {}", varName));
                    }
                    return ok;
                }

                if (!expressVal) {
                    return WarnUseless(idf);
                }

                if (varName == "self") {
                    AddOp(fobj, idf, OPCODE_GetSelf);
                    return true;
                }

                if (obj.HasOpCode(OPCODE_IW_GetPositionRef)) {
                    std::unordered_map<std::string, FunctionJumpLoc>::iterator itl{ fobj.m_jumpLocs.find(varName) };

                    if (itl != fobj.m_jumpLocs.end()) {
                        if (!itl->second.node) {
                            Error(idf, std::format("The jump location {} can't be referenced", varName));
                            return false;
                        }

                        fobj.AddNode(LineOf(idf), new AscmNodeJump(itl->second.node, OPCODE_IW_GetPositionRef));
                        return true;
                    }
                }

                std::unordered_map<uint64_t, GlobalVariableDef>::iterator gvarIt{
                    fobj.m_vmInfo->globalvars.find(obj.vmInfo->HashField(varName))
                };

                if (gvarIt != fobj.m_vmInfo->globalvars.end()) {
                    GlobalVariableDef& gv = gvarIt->second;

                    if (gv.getOpCode) {
                        AddOp(fobj, idf, gv.getOpCode);
                        return true;
                    }

                    return AddGlobal(fobj, idf, gv, OPCODE_GetGlobal);
                }

                FunctionVar* var{ fobj.FindVar(varName) };

                if (var == fobj.VarEnd()) {
                    Error(idf, std::format("Unknown variable: {}", varName));
                    return false;
                }

                AddVarOp(fobj, idf, var, OPCODE_EvalLocalVariableCached);
                return true;
            }

            AscmNodeOpCode* CreateAnimTreeNode() {
                if (obj.vmInfo->HasFlag(VmFlags::VMF_ANIMTREE_T7)) {
                    // t7 doesn't have a GetAnimationTree operator, it uses an integer
                    return new AscmNodeData<uint32_t>(0x12345678, OPCODE_GetInteger);
                }
                return new AscmNodeData<byte>(0x12, OPCODE_IW_GetAnimationTree);
            }

            // compile an always expressed constant
            bool CompileConstant(const AstExpr* expr, FunctionObject& fobj) {
                switch (expr->GetType()) {
                case AST_UNDEFINED:
                    AddOp(fobj, expr, OPCODE_GetUndefined);
                    return true;
                case AST_BOOL: {
                    int64_t val{};
                    if (expr->As<AstBool>()->value) {
                        val = obj.config.obfuscate ? utils::data::Rand() + 1 : 1;
                    }
                    fobj.AddNode(LineOf(expr), obj.BuildAscmNodeData(val));
                    return true;
                }
                case AST_FLOAT:
                    fobj.AddNode(LineOf(expr), new AscmNodeData<float>(expr->As<AstFloat>()->value, OPCODE_GetFloat));
                    return true;
                case AST_INTEGER:
                    fobj.AddNode(LineOf(expr), obj.BuildAscmNodeData(expr->As<AstInteger>()->value));
                    return true;
                case AST_HASH_STRING: {
                    const AstHashString* hs{ expr->As<AstHashString>() };

                    if (hs->typeChar != 's' || !utils::EqualIgnoreCase(hs->value, "animtree")) {
                        return AddHashNode(expr, hs->typeChar, hs->value, fobj, hs->hash);
                    }

                    // #animtree, use animtree
                    if (obj.lastAnimTree.empty()) {
                        Error(expr, "Can't use #animtree without having a #using_animtree before the function");
                        return false;
                    }

                    AscmNodeOpCode* asmc{ CreateAnimTreeNode() };
                    fobj.AddNode(LineOf(expr), asmc);
                    // add animtree ref
                    obj.animtrees[obj.lastAnimTree].animtree.push_back(asmc);
                    return true;
                }
                case AST_ANIMTREE: {
                    AscmNodeOpCode* asmc{ CreateAnimTreeNode() };
                    fobj.AddNode(LineOf(expr), asmc);
                    // add animtree ref
                    obj.animtrees[expr->As<AstAnimTree>()->name].animtree.push_back(asmc);
                    return true;
                }
                case AST_ANIM_REF: {
                    const AstAnimRef* ref{ expr->As<AstAnimRef>() };
                    std::string tree{ ref->tree };

                    if (tree.empty()) {
                        if (obj.lastAnimTree.empty()) {
                            Error(expr, "Can't use %anim without having a #using_animtree before the function");
                            return false;
                        }
                        tree = obj.lastAnimTree;
                    }

                    AscmNodeData<uint64_t>* asmc =
                        new AscmNodeData<uint64_t>(0x1234567812345678, OPCODE_IW_GetAnimation);
                    fobj.AddNode(LineOf(expr), asmc);

                    // add animtree + anim ref
                    obj.animtrees[tree].anims[ref->anim].anim.push_back(asmc);
                    return true;
                }
                case AST_STRING: {
                    const std::string& key{ expr->As<AstString>()->value };

                    if (key.length() >= 256) {
                        Error(expr, std::format("String too long: {}", key));
                        return false;
                    }

                    // link by the game
                    AscmNodeData<uint32_t>* asmc = new AscmNodeData<uint32_t>(0x12345678, OPCODE_GetString);
                    fobj.AddNode(LineOf(expr), asmc);

                    StringObject& str = obj.RegisterString(key);
                    str.nodes.push_back(asmc);
                    return true;
                }
                case AST_ISTRING: {
                    const std::string& node{ expr->As<AstIString>()->value };

                    if (obj.vmInfo->HasFlag(VmFlags::VMF_ISTRING_HASHED)) {
                        uint64_t h{ obj.vmInfo->HashPath(node.c_str()) };
                        fobj.AddNode(LineOf(expr), new AscmNodeData<uint64_t>(h, OPCODE_IW_GetLocalizedHash));
                        obj.AddHash(node);
                        return true;
                    }

                    if (node.length() >= 256) {
                        Error(expr, std::format("IString too long: {}", node));
                        return false;
                    }

                    // link by the game
                    AscmNodeData<uint32_t>* asmc = new AscmNodeData<uint32_t>(0x12345678, OPCODE_IW_GetIString);
                    fobj.AddNode(LineOf(expr), asmc);

                    StringObject& str = obj.RegisterString(node);
                    str.nodes.push_back(asmc);
                    return true;
                }
                default:
                    Error(expr, "Unhandled constant");
                    return false;
                }
            }

            bool CompileVector(const AstVector* vec, FunctionObject& fobj, bool expressVal) {
                if (!expressVal) { // no need to create vector
                    return WarnUseless(vec);
                }
                float x{ NAN };
                float y{ NAN };
                float z{ NAN };
                bool isConst{ EvalFloat(vec->x.get(), x) && EvalFloat(vec->y.get(), y) && EvalFloat(vec->z.get(), z) };

                if (isConst) {
                    // can be const

                    if (obj.HasOpCode(OPCODE_VectorConstant)) {
                        float common{};
                        // 0 = 0, 1 = -1, 2 = 1
                        if (obj.HasOpCode(OPCODE_VectorScale)) {
                            if (!FindConstVectorCommon(x, y, z, common)) {
                                common = 0;
                            }
                        }
                        byte flag{ ToConstVectorFlags(x, y, z) };
                        if (flag != INVALID_VECTOR_FLAGS) {
                            // can be expressed using constant

                            if (common != 0) {
                                fobj.AddNode(LineOf(vec), new AscmNodeData<float>(common, OPCODE_GetFloat));
                            }

                            AddOp(fobj, vec, OPCODE_VectorConstant);
                            fobj.AddNode(LineOf(vec), new AscmNodeRawData<byte>(flag));

                            if (common != 0) {
                                AddOp(fobj, vec, OPCODE_VectorScale);
                            }
                            return true;
                        }
                    }

                    if (obj.HasOpCode(OPCODE_GetVector)) {
                        AddOp(fobj, vec, OPCODE_GetVector);
                        fobj.AddNode(LineOf(vec), new AscmNodeRawData<float>(x));
                        fobj.AddNode(LineOf(vec), new AscmNodeRawData<float>(y));
                        fobj.AddNode(LineOf(vec), new AscmNodeRawData<float>(z));
                        return true;
                    }
                }

                bool ok{ true };
                ok = CompileExpr(vec->z.get(), fobj, true) && ok;
                ok = CompileExpr(vec->y.get(), fobj, true) && ok;
                ok = CompileExpr(vec->x.get(), fobj, true) && ok;
                if (!ok) {
                    return false;
                }
                AddOp(fobj, vec, OPCODE_Vector);
                return true;
            }

            bool CompileClassInit(const AstClassInit* init, FunctionObject& fobj) {
                if (!init->args.empty()) {
                    Warning(init, "Parameters not supported for class constructor");
                    return false;
                }
                obj.AddHash(init->name);
                fobj.AddNode(LineOf(init), fobj.CreateFieldHash(init->name, OPCODE_GetObjectType));
                AddOp(fobj, init, OPCODE_ClassFunctionCall);
                fobj.AddNode(LineOf(init), new AscmNodeRawData<byte>(0));             // params
                fobj.AddNode(LineOf(init), fobj.CreateFieldHashRaw("__constructor")); // cls name
                AddOp(fobj, init, OPCODE_DecTop);                                     // remove constructor result
                return true;
            }

            bool CompileArray(const AstArray* arr, FunctionObject& fobj, bool expressVal) {
                if (!expressVal) { // no need to create array
                    return WarnUseless(arr);
                }
                AddOp(fobj, arr, OPCODE_CreateArray);

                bool ok{ true };
                size_t count{ arr->items.size() };

                // the implicit keys are given in the order of the source
                std::vector<size_t> implicitKeys(count);
                size_t currentKey{};
                for (size_t i = 0; i < count; i++) {
                    if (!arr->items[i].key) {
                        implicitKeys[i] = currentKey++;
                    }
                }

                // some vms are adding the elements in the reverse order
                bool inv{ obj.vmInfo->HasFlag(VmFlags::VMF_INV_ADD_TO_OBJECT) };
                for (size_t idx = 0; idx < count; idx++) {
                    size_t i{ inv ? count - 1 - idx : idx };
                    const AstKeyValue& item{ arr->items[i] };
                    if (item.key) {
                        // value, key
                        ok = CompileExpr(item.value.get(), fobj, true) && ok;
                        ok = CompileExpr(item.key.get(), fobj, true) && ok;
                    } else {
                        ok = CompileExpr(item.value.get(), fobj, true) && ok;
                        // push current key
                        fobj.AddNode(LineOf(item.value.get()), obj.BuildAscmNodeData((int64_t)implicitKeys[i]));
                    }

                    AddOp(fobj, item.value.get(), OPCODE_AddToArray);
                }

                return ok;
            }

            bool CompileStruct(const AstStruct* str, FunctionObject& fobj, bool expressVal) {
                if (!expressVal) { // no need to create struct
                    return WarnUseless(str);
                }
                AddOp(fobj, str, OPCODE_CreateStruct);

                bool ok{ true };
                size_t count{ str->items.size() };
                // some vms are adding the elements in the reverse order
                bool inv{ obj.vmInfo->HasFlag(VmFlags::VMF_INV_ADD_TO_OBJECT) };
                for (size_t idx = 0; idx < count; idx++) {
                    const AstKeyValue& item{ str->items[inv ? count - 1 - idx : idx] };
                    ok = CompileExpr(item.value.get(), fobj, true) && ok;

                    // the keys with the script hash type are names, the other ones are expressions
                    const AstHashString* scrName{ item.key->As<AstHashString>() };
                    if (scrName && scrName->typeChar != 's') {
                        scrName = nullptr;
                    }

                    if (obj.HasOpCode(OPCODE_IW_AddToStruct)) {
                        if (!scrName) {
                            Error(item.key.get(), "Structure names in this vm should be hashes");
                            ok = false;
                        } else {
                            fobj.AddNode(
                                LineOf(item.value.get()),
                                fobj.CreateFieldHash(scrName->value, OPCODE_IW_AddToStruct)
                            );
                        }
                        continue;
                    }

                    if (!scrName) {
                        ok = CompileExpr(item.key.get(), fobj, true) && ok;
                        // cast the expression to a canon id
                        AddOp(fobj, item.key.get(), OPCODE_CastCanon);
                    } else {
                        // we can't use CreateField hash because the hash is on 64 bits, but 32 in reality
                        obj.AddHash(scrName->value);
                        fobj.AddNode(
                            LineOf(item.value.get()),
                            new AscmNodeData<uint64_t>(obj.vmInfo->HashField(scrName->value.c_str()), OPCODE_GetHash)
                        );
                    }

                    AddOp(fobj, item.value.get(), OPCODE_AddToStruct);
                }
                return ok;
            }

            bool CompileFunctionRef(const AstFunctionRef* ref, FunctionObject& fobj, bool expressVal) {
                if (!expressVal) {
                    return WarnUseless(ref);
                }

                if (ref->kind == FUNCREF_LVALUE) {
                    if (!CompileLValue(ref->target.get(), fobj)) {
                        Error(ref->target.get(), "Can't express field ref");
                        return false;
                    }
                    AddOp(fobj, ref, OPCODE_T9_GetVarRef);
                    return true;
                }

                if (ref->kind == FUNCREF_LAZY) {
                    // @nsp<path>::func
                    obj.AddHash(ref->nsp);
                    obj.AddHash(ref->path);
                    obj.AddHash(ref->name);

                    AscmNodeLazyLink* lazy = new AscmNodeLazyLink(
                        obj.vmInfo->HashPath(ref->path.c_str()),
                        (uint32_t)obj.vmInfo->HashField(ref->nsp.c_str()),
                        (uint32_t)obj.vmInfo->HashField(ref->name.c_str())
                    );

                    obj.AddLazy(lazy);

                    fobj.AddNode(LineOf(ref), lazy);
                    return true;
                }

                if (ref->kind == FUNCREF_LOCAL && obj.HasOpCode(OPCODE_T9_GetVarRef)) {
                    // single idf ref
                    // &var ?
                    FunctionVar* var{ fobj.FindVar(ref->name) };

                    if (var != fobj.VarEnd()) {
                        AddVarOp(fobj, ref, var, OPCODE_EvalLocalVariableRefCached);
                        AddOp(fobj, ref, OPCODE_T9_GetVarRef);
                        return true;
                    }
                }

                // &nsp::func || &func
                uint64_t nsp = obj.currentNamespace;

                byte flags = tool::gsc::T8GSCImportFlags::FUNC_METHOD;

                if (ref->kind == FUNCREF_NAMESPACE) {
                    // with nsp
                    obj.AddHash(ref->nsp);
                    nsp = obj.vmInfo->HashField(ref->nsp.c_str());
                } else {
                    flags |= tool::gsc::T8GSCImportFlags::GET_CALL;
                }

                obj.AddHash(ref->name);
                uint64_t func = obj.vmInfo->HashField(ref->name.c_str());

                // link by the game, but we write it for test
                AscmNodeFunctionCall* asmc =
                    new AscmNodeFunctionCall(OPCODE_GetResolveFunction, FCF_GETTER, 0, 0, 0, obj.vmInfo);
                obj.AddImport(asmc, nsp, func, 0, flags);
                fobj.AddNode(LineOf(ref), asmc);
                return true;
            }

            bool CompileUnary(const AstUnary* un, FunctionObject& fobj, bool expressVal) {
                OPCode op;
                if (un->op == "!") {
                    op = OPCODE_BoolNot;
                } else if (un->op == "~") {
                    op = OPCODE_BoolComplement;
                } else {
                    Error(un, std::format("Unhandled operator: {}", un->op));
                    return false;
                }

                if (!CompileExpr(un->operand.get(), fobj, true)) {
                    return false;
                }
                AddOp(fobj, un, op);

                if (!expressVal) {
                    AddOp(fobj, un, OPCODE_DecTop);
                }
                return true;
            }

            bool CompileIncDec(const AstIncDec* incdec, FunctionObject& fobj, bool expressVal) {
                OPCode op{ incdec->increment ? OPCODE_Inc : OPCODE_Dec };
                const AstExpr* target{ incdec->target.get() };

                if (incdec->prefix) {
                    // ++var
                    if (!CompileLValue(target, fobj)) {
                        return false;
                    }
                    AddOp(fobj, incdec, op);
                    if (expressVal && !CompileExpr(target, fobj, true)) {
                        return false;
                    }
                    return true;
                }

                // var++
                if (expressVal && !CompileExpr(target, fobj, true)) {
                    return false;
                }
                if (!CompileLValue(target, fobj)) {
                    return false;
                }
                AddOp(fobj, incdec, op);
                return true;
            }

            static OPCode BinaryOpCodeOf(AstBinaryOp op) {
                switch (op) {
                case BINOP_BIT_OR:
                    return OPCODE_Bit_Or;
                case BINOP_BIT_XOR:
                    return OPCODE_Bit_Xor;
                case BINOP_BIT_AND:
                    return OPCODE_Bit_And;
                case BINOP_NE:
                    return OPCODE_NotEqual;
                case BINOP_SUPER_NE:
                    return OPCODE_SuperNotEqual;
                case BINOP_EQ:
                    return OPCODE_Equal;
                case BINOP_SUPER_EQ:
                    return OPCODE_SuperEqual;
                case BINOP_LT:
                    return OPCODE_LessThan;
                case BINOP_LE:
                    return OPCODE_LessThanOrEqualTo;
                case BINOP_LE_SUPER_EQ:
                    return OPCODE_T10_LowerThanOrSuperEqualTo;
                case BINOP_GT:
                    return OPCODE_GreaterThan;
                case BINOP_GE:
                    return OPCODE_GreaterThanOrEqualTo;
                case BINOP_GE_SUPER_EQ:
                    return OPCODE_T10_GreaterThanOrSuperEqualTo;
                case BINOP_ADD:
                    return OPCODE_Plus;
                case BINOP_SUB:
                    return OPCODE_Minus;
                case BINOP_MUL:
                    return OPCODE_Multiply;
                case BINOP_DIV:
                    return OPCODE_Divide;
                case BINOP_MOD:
                    return OPCODE_Modulus;
                case BINOP_SHL:
                    return OPCODE_ShiftLeft;
                case BINOP_SHR:
                    return OPCODE_ShiftRight;
                default:
                    return OPCODE_Undefined;
                }
            }

            bool CompileBinary(const AstBinary* bin, FunctionObject& fobj, bool expressVal) {
                AstBinaryOp op{ bin->op };
                const AstExpr* left{ bin->left.get() };
                const AstExpr* right{ bin->right.get() };
                bool ok{ true };

                if (op == BINOP_OR || op == BINOP_AND) {
                    // boolean operators are defined using jumps, we need to handle them
                    ok = CompileExpr(left, fobj, true) && ok;
                    AscmNode* after = new AscmNode();

                    fobj.AddNode(
                        LineOf(bin),
                        new AscmNodeJump(after, op == BINOP_AND ? OPCODE_JumpOnFalseExpr : OPCODE_JumpOnTrueExpr)
                    );

                    ok = CompileExpr(right, fobj, true) && ok;

                    // after the operator
                    fobj.AddNode(LineOf(right), after);

                    if (!expressVal) {
                        AddOp(fobj, right, OPCODE_DecTop);
                    }
                    return ok;
                }

                if (op == BINOP_COALESCE) {
                    if (obj.HasOpCode(OPCODE_JumpOnDefinedExpr)) {
                        ok = CompileExpr(left, fobj, true) && ok;
                        AscmNode* end = new AscmNode();
                        fobj.AddNode(LineOf(bin), new AscmNodeJump(end, OPCODE_JumpOnDefinedExpr));

                        ok = CompileExpr(right, fobj, true) && ok;

                        fobj.AddNode(LineOf(bin), end);
                    } else {
                        std::pair<const char*, FunctionVar*> tmp{ fobj.GetSpecialTmpVar() };

                        if (tmp.first) {
                            Error(
                                bin->opLoc,
                                std::format("Can't create temp variable for ?? operation: {}", tmp.first)
                            );
                            return false;
                        }

                        ok = CompileExpr(left, fobj, true) && ok;

                        AddVarOp(fobj, bin, tmp.second, OPCODE_EvalLocalVariableRefCached);
                        AddOp(fobj, bin, OPCODE_SetVariableField);

                        AscmNode* onDefined = new AscmNode();
                        AddVarOp(fobj, bin, tmp.second, OPCODE_EvalLocalVariableCached);
                        AddOp(fobj, bin, OPCODE_IsDefined);
                        fobj.AddNode(LineOf(bin), new AscmNodeJump(onDefined, OPCODE_JumpOnTrue));

                        ok = CompileExpr(right, fobj, true) && ok;
                        AscmNode* end = new AscmNode();
                        fobj.AddNode(LineOf(bin), new AscmNodeJump(end, OPCODE_Jump));

                        fobj.AddNode(LineOf(bin), onDefined);
                        AddVarOp(fobj, bin, tmp.second, OPCODE_EvalLocalVariableCached);
                        fobj.AddNode(LineOf(bin), end);
                    }

                    if (!expressVal) {
                        AddOp(fobj, bin, OPCODE_DecTop);
                    }
                    return ok;
                }

                // push operands
                ok = CompileExpr(left, fobj, true) && ok;
                ok = CompileExpr(right, fobj, true) && ok;

                OPCode opcode{ BinaryOpCodeOf(op) };
                if (opcode == OPCODE_Undefined) {
                    Error(bin->opLoc, std::format("Unhandled operator: {}", magic_enum::enum_name(op)));
                    return false;
                }
                AddOp(fobj, bin, opcode);

                if (!expressVal) {
                    AddOp(fobj, bin, OPCODE_DecTop);
                }
                return ok;
            }

            bool CompileTernary(const AstTernary* tern, FunctionObject& fobj, bool expressVal) {
                bool ok{ true };

                ok = CompileExpr(tern->cond.get(), fobj, true) && ok;

                AscmNode* caseNo = new AscmNode();
                fobj.AddNode(LineOf(tern), new AscmNodeJump(caseNo, OPCODE_JumpOnFalse));

                ok = CompileExpr(tern->onTrue.get(), fobj, true) && ok;

                AscmNode* caseEnd = new AscmNode();
                fobj.AddNode(LineOf(tern), new AscmNodeJump(caseEnd, OPCODE_Jump));

                fobj.AddNode(LineOf(tern->onFalse.get()), caseNo);

                ok = CompileExpr(tern->onFalse.get(), fobj, true) && ok;

                fobj.AddNode(LineOf(tern->onFalse.get()), caseEnd);

                if (!expressVal) {
                    AddOp(fobj, tern, OPCODE_DecTop);
                }
                return ok;
            }

            bool CompileAssign(const AstAssign* set, FunctionObject& fobj, bool expressVal) {
                bool ok{ true };
                const std::string& op{ set->op };

                if (op == "=") {
                    ok = CompileExpr(set->value.get(), fobj, true) && ok;
                    ok = CompileLValue(set->target.get(), fobj) && ok;
                    AddOp(fobj, set, OPCODE_SetVariableField);
                    if (expressVal) {
                        ok = CompileExpr(set->target.get(), fobj, true) && ok;
                    }
                    return ok;
                }

                OPCode opcode;
                if (op == "+=") {
                    opcode = OPCODE_Plus;
                } else if (op == "-=") {
                    opcode = OPCODE_Minus;
                } else if (op == "/=") {
                    opcode = OPCODE_Divide;
                } else if (op == "*=") {
                    opcode = OPCODE_Multiply;
                } else if (op == "%=") {
                    opcode = OPCODE_Modulus;
                } else if (op == "&=") {
                    opcode = OPCODE_Bit_And;
                } else if (op == "|=") {
                    opcode = OPCODE_Bit_Or;
                } else if (op == "^=") {
                    opcode = OPCODE_Bit_Xor;
                } else if (op == "<<=") {
                    opcode = OPCODE_ShiftLeft;
                } else if (op == ">>=") {
                    opcode = OPCODE_ShiftRight;
                } else if (op == "~=") {
                    opcode = OPCODE_BoolComplement;
                } else {
                    Error(set->opLoc, std::format("Unhandled set operator: {}", op));
                    return false;
                }

                ok = CompileExpr(set->target.get(), fobj, true) && ok;
                ok = CompileExpr(set->value.get(), fobj, true) && ok;
                AddOp(fobj, set, opcode);

                // dogshit way, but it seems to be the same in their compiler...
                ok = CompileLValue(set->target.get(), fobj) && ok;

                AddOp(fobj, set, OPCODE_SetVariableField);
                if (expressVal) {
                    ok = CompileExpr(set->target.get(), fobj, true) && ok;
                }
                return ok;
            }

            bool CompileIs(const AstIs* is, FunctionObject& fobj, bool expressVal) {
                if (!CompileExpr(is->value.get(), fobj, true)) {
                    return false;
                }
                bool hasNot{ is->negate };
                // defs:
                // a is hash|int|etc. -> use ishash(a) functions
                // a is true -> use is_true operator (mw) or super equal (others)
                // a is false -> super equal (others) / mw???
                // a is undefined -> !isdefined(a)

                if (!CompileIsType(is, fobj, hasNot)) {
                    return false;
                }

                if (!expressVal) {
                    AddOp(fobj, is, OPCODE_DecTop);
                }
                return true;
            }

            bool CompileIsType(const AstIs* is, FunctionObject& fobj, bool hasNot) {
                const std::string& typeName{ is->typeName };
                uint64_t typeNameHash = hash::Hash64(typeName.data());

                if (typeNameHash == hash::Hash64("undefined")) {
                    AddOp(fobj, is, OPCODE_IsDefined);
                    if (!hasNot) {
                        AddOp(fobj, is, OPCODE_BoolNot);
                    }
                    return true;
                }

                if (typeNameHash == hash::Hash64("defined")) {
                    AddOp(fobj, is, OPCODE_IsDefined);
                    if (hasNot) {
                        AddOp(fobj, is, OPCODE_BoolNot);
                    }
                    return true;
                }

                if (typeNameHash == hash::Hash64("true")) {
                    if (obj.HasOpCode(OPCODE_IW_IsTrue)) {
                        AddOp(fobj, is, OPCODE_IW_IsTrue);
                        if (hasNot) {
                            AddOp(fobj, is, OPCODE_BoolNot);
                        }
                        return true;
                    }

                    fobj.AddNode(LineOf(is), obj.BuildAscmNodeData(1));
                    AddOp(fobj, is, hasNot ? OPCODE_SuperNotEqual : OPCODE_SuperEqual);
                    return true;
                }

                if (typeNameHash == hash::Hash64("false")) {
                    if (!obj.HasOpCode(OPCODE_SuperEqual)) {
                        std::pair<const char*, FunctionVar*> tmp{ fobj.GetSpecialTmpVar() };

                        if (tmp.first) {
                            Error(
                                is->typeLoc,
                                std::format("Can't create temp variable for is operation: {}", tmp.first)
                            );
                            return false;
                        }
                        // tmp = ...
                        // isdefined(tmp) && tmp == false
                        AddVarOp(fobj, is, tmp.second, OPCODE_EvalLocalVariableRefCached);
                        AddOp(fobj, is, OPCODE_SetVariableField);

                        AddVarOp(fobj, is, tmp.second, OPCODE_EvalLocalVariableCached);
                        AddOp(fobj, is, OPCODE_IsDefined);

                        AscmNode* after = new AscmNode();
                        fobj.AddNode(LineOf(is), new AscmNodeJump(after, OPCODE_JumpOnFalseExpr));

                        // tmp == false
                        AddVarOp(fobj, is, tmp.second, OPCODE_EvalLocalVariableCached);
                        fobj.AddNode(LineOf(is), obj.BuildAscmNodeData(0));
                        AddOp(fobj, is, hasNot ? OPCODE_NotEqual : OPCODE_Equal);

                        fobj.AddNode(LineOf(is), after);
                        return true;
                    }

                    fobj.AddNode(LineOf(is), obj.BuildAscmNodeData(0));
                    AddOp(fobj, is, hasNot ? OPCODE_SuperNotEqual : OPCODE_SuperEqual);
                    return true;
                }

                std::unordered_map<uint64_t, const char*>::iterator dtit{ obj.vmInfo->dataType.find(typeNameHash) };

                if (dtit == obj.vmInfo->dataType.end()) {
                    Warning(is, std::format("Can't find datatype '{}' for this VM", typeName));
                    return false;
                }

                const char* name = utils::va("is%s", dtit->second);
                obj.AddHash(name);
                uint64_t funcName = obj.vmInfo->HashField(name);
                AddScriptCall(
                    fobj,
                    is,
                    OPCODE_CallBuiltinFunction,
                    1,
                    funcName,
                    obj.currentNamespace,
                    tool::gsc::T8GSCImportFlags::FUNCTION | tool::gsc::T8GSCImportFlags::GET_CALL
                );

                // reverse the op if possible
                if (hasNot) {
                    AddOp(fobj, is, OPCODE_BoolNot);
                }
                return true;
            }

            // access the field of the value on the stack for the right value
            void AddFieldAccess(FunctionObject& fobj, const AstMember* member, const AstNode* at) {
                if (member->field == "size") {
                    AddOp(fobj, at, OPCODE_SizeOf);
                } else if (obj.HasOpCode(OPCODE_CastAndEvalFieldVariable)) {
                    fobj.AddNode(LineOf(at), fobj.CreateFieldHash(member->field, OPCODE_CastAndEvalFieldVariable));
                } else {
                    AddOp(fobj, at, OPCODE_CastFieldObject);
                    fobj.AddNode(LineOf(at), fobj.CreateFieldHash(member->field, OPCODE_EvalFieldVariable));
                }
            }

            bool CompileMember(const AstMember* member, FunctionObject& fobj, bool expressVal) {
                if (!expressVal) {
                    return WarnUseless(member);
                }

                // vararg.size -> varargcount
                if (!member->fieldExpr && member->field == "size" && varArgCountFuncs.contains(&fobj) &&
                    IsVarArg(member->object.get())) {
                    FunctionVar* count{ fobj.FindVar("varargcount") };
                    if (count) {
                        AddVarOp(fobj, member, count, OPCODE_EvalLocalVariableCached);
                        return true;
                    }
                }

                if (!member->safe) {
                    if (!member->fieldExpr) {
                        if (!CompileExpr(member->object.get(), fobj, true)) {
                            return false;
                        }
                        AddFieldAccess(fobj, member, member);
                        return true;
                    }

                    if (!CompileExpr(member->fieldExpr.get(), fobj, true)) {
                        return false;
                    }
                    AddOp(fobj, member, OPCODE_CastCanon);

                    if (!CompileExpr(member->object.get(), fobj, true)) {
                        return false;
                    }
                    AddOp(fobj, member, OPCODE_CastFieldObject);
                    AddOp(fobj, member, OPCODE_EvalFieldVariableOnStack);
                    return true;
                }

                // object?.field
                std::pair<const char*, FunctionVar*> tmp{ fobj.GetSpecialTmpVar() };
                if (tmp.first) {
                    Error(member, std::format("Can't allocate temp variable for ?. operator: {}", tmp.first));
                    return false;
                }

                // tmp = left
                if (!CompileExpr(member->object.get(), fobj, true)) {
                    return false;
                }
                AddVarOp(fobj, member, tmp.second, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, member, OPCODE_SetVariableField);

                AscmNode* valUndefined = new AscmNode();
                AddVarOp(fobj, member, tmp.second, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, member, OPCODE_IsDefined);
                fobj.AddNode(LineOf(member), new AscmNodeJump(valUndefined, OPCODE_JumpOnFalse));

                // object access
                bool ok{ true };
                AscmNode* end = new AscmNode();
                AddVarOp(fobj, member, tmp.second, OPCODE_EvalLocalVariableCached);
                if (!member->fieldExpr) {
                    AddFieldAccess(fobj, member, member);
                } else {
                    ok = CompileExpr(member->fieldExpr.get(), fobj, true) && ok;
                    AddOp(fobj, member, OPCODE_CastCanon);

                    ok = CompileExpr(member->object.get(), fobj, true) && ok;
                    AddOp(fobj, member, OPCODE_CastFieldObject);
                    AddOp(fobj, member, OPCODE_EvalFieldVariableOnStack);
                }
                fobj.AddNode(LineOf(member), new AscmNodeJump(end, OPCODE_Jump));

                fobj.AddNode(LineOf(member), valUndefined);
                AddOp(fobj, member, OPCODE_GetUndefined);
                fobj.AddNode(LineOf(member), end);

                return ok;
            }

            bool CompileLambda(const AstFunction* func, FunctionObject& fobj, bool expressVal) {
                FunctionObject* sfobj{ CompileFunction(func, tool::gsc::T8GSCExportFlags::PRIVATE) };

                if (!sfobj) {
                    Error(func, "Can't parse sub function");
                    return false;
                }

                if (expressVal) {
                    AscmNodeFunctionCall* asmc =
                        new AscmNodeFunctionCall(OPCODE_GetResolveFunction, FCF_GETTER, 0, 0, 0, obj.vmInfo);

                    obj.AddImport(
                        asmc,
                        sfobj->m_name_space,
                        sfobj->m_name,
                        0,
                        tool::gsc::T8GSCImportFlags::FUNC_METHOD | tool::gsc::T8GSCImportFlags::GET_CALL
                    );
                    fobj.AddNode(LineOf(func), asmc);
                }

                return true;
            }

            /*
             * Calls
             */

            // compile an operator call (function defined in the vm)
            bool CompileOperatorCall(const AstCall* call, FunctionObject& fobj, bool expressVal, FunctionOperator& f) {
                const std::string& funcName{ call->name };
                const std::vector<ExprPtr>& args{ call->args };

                if (f.HasFlag(VPFD_SELF_PARAM) && !call->self) {
                    Error(
                        call->targetLoc,
                        std::format("Operator '{}' should have a caller, Usage: {}", funcName, f.usage)
                    );
                    return false;
                }
                if (expressVal && !f.HasFlag(VPFD_RETURN_VALUE)) {
                    Error(
                        call->targetLoc,
                        std::format("Operator '{}' doesn't return a value, Usage: {}", funcName, f.usage)
                    );
                    return false;
                }
                if (call->modifier != CALLMOD_NONE) {
                    Error(
                        call->targetLoc,
                        std::format("Operator '{}' can't have a call modifier, Usage: {}", funcName, f.usage)
                    );
                    return false;
                }

                if (f.HasFlag(VPFD_USE_PRE_SCRIPT_CALL)) {
                    AddOp(fobj, call, OPCODE_PreScriptCall);
                }

                bool paramError{};
                int paramCount{};
                uint64_t hashVal{};
                std::string strVal{};

                if (f.HasFlag(VPFD_UNPACK)) {
                    if (expressVal) {
                        Error(
                            call->targetLoc,
                            std::format("Operator '{}' can't express a value, Usage: {}", funcName, f.usage)
                        );
                        paramError = true;
                    } else if (args.empty()) {
                        Error(
                            call->targetLoc,
                            std::format("Operator '{}' needs at least one param, Usage: {}", funcName, f.usage)
                        );
                        paramError = true;
                    } else {
                        if (!CompileExpr(args[0].get(), fobj, true)) {
                            paramError = true;
                        }

                        paramCount++;

                        for (size_t i = args.size() - 1; i > 0; i--) {
                            if (!args[i]->Is<AstIdentifier>()) {
                                Error(
                                    call->targetLoc,
                                    std::format(
                                        "Operator '{}' needs to be unpacked with variables, Usage: {}",
                                        funcName,
                                        f.usage
                                    )
                                );
                                return false;
                            }
                            paramCount++;
                        }
                    }
                } else {
                    size_t removedStart{};
                    if (f.HasFlag(VPFD_HASH_PARAM)) {
                        if (args.size() <= removedStart) {
                            Error(
                                call->targetLoc,
                                std::format(
                                    "Operator '{}' needs to have at least one param, Usage: {}",
                                    funcName,
                                    f.usage
                                )
                            );
                            return false;
                        }

                        if (!TryHashValue(args[removedStart].get(), hashVal)) {
                            Error(
                                call->targetLoc,
                                std::format(
                                    "Operator '{}' should start with a valid hash param, Usage: {}",
                                    funcName,
                                    f.usage
                                )
                            );
                            return false;
                        }

                        removedStart++; // use the first param as hash
                    }
                    if (f.HasFlag(VPFD_STRING_PARAM)) {
                        if (args.size() <= removedStart) {
                            Error(
                                call->targetLoc,
                                std::format(
                                    "Operator '{}' needs to have at least one param, Usage: {}",
                                    funcName,
                                    f.usage
                                )
                            );
                            return false;
                        }

                        if (!TryStringValue(args[removedStart].get(), strVal)) {
                            Error(
                                call->targetLoc,
                                std::format(
                                    "Operator '{}' should have a valid string param, Usage: {}",
                                    funcName,
                                    f.usage
                                )
                            );
                            return false;
                        }

                        removedStart++; // use the next param as string
                    }
                    for (size_t i = args.size(); i > removedStart; i--) {
                        if (!CompileExpr(args[i - 1].get(), fobj, true)) {
                            paramError = true;
                        }
                        paramCount++;
                    }
                }

                // add self
                if (call->self) {
                    if (!CompileExpr(call->self.get(), fobj, true)) {
                        Error(call->targetLoc, "Error when parsing caller");
                        return false;
                    }
                }

                if (paramError) {
                    Error(call->argsLoc, "Error when parsing param list");
                    return false;
                }

                if (paramCount < f.minParam) {
                    Error(
                        call->argsLoc,
                        std::format("Not enought params for operator '{}', Usage: {}", funcName, f.usage)
                    );
                    return false;
                }

                if (paramCount > f.maxParam) {
                    Error(
                        call->argsLoc,
                        std::format("Too many params for operator '{}', Usage: {}", funcName, f.usage)
                    );
                    return false;
                }
                AddOp(fobj, call, f.opCode);

                if (f.HasFlag(VPFD_USE_COUNT)) {
                    fobj.AddNode(LineOf(call), new AscmNodeRawData<byte>((byte)paramCount));
                }
                if (f.HasFlag(VPFD_HASH_PARAM)) {
                    fobj.AddNode(LineOf(call), new AscmNodeRawData<uint64_t>(hashVal));
                }
                if (f.HasFlag(VPFD_STRING_PARAM)) {
                    AscmNodeRaw* node = new AscmNodeRaw();
                    node->data.insert(node->data.end(), (byte*)strVal.data(), (byte*)strVal.data() + strVal.size() + 1);
                    fobj.AddNode(LineOf(call), node);
                }

                if (f.HasFlag(VPFD_UNPACK)) {
                    for (size_t i = 1; i < (size_t)paramCount; i++) {
                        const AstIdentifier* pnode{ args[i]->As<AstIdentifier>() };
                        std::pair<const char*, FunctionVar*> var{ fobj.RegisterVar(pnode->name, true) };
                        if (var.first) {
                            Error(pnode, std::format("Can't register variable: {}", var.first));
                            return false;
                        }

                        // register var
                        AddVarOp(fobj, pnode, var.second, OPCODE_IW_SetWaittillVariableFieldCached);
                    }

                    AddOp(fobj, call, OPCODE_ClearParams);
                }

                if (!expressVal && f.HasFlag(VPFD_RETURN_VALUE)) {
                    AddOp(fobj, call, OPCODE_DecTop);
                }

                return true;
            }

            bool CompileCall(const AstCall* call, FunctionObject& fobj, bool expressVal) {
                uint64_t compilerCallHash{};
                uint64_t funcNspHash{};
                uint64_t funcHash{};
                AscmNode* devCallInlineEnd{};

                int flags{};
                byte importFlags{};

                if (call->self) {
                    flags |= FCF_METHOD;
                }
                switch (call->modifier) {
                case CALLMOD_THREAD:
                    flags |= FCF_THREAD;
                    break;
                case CALLMOD_CHILDTHREAD:
                    flags |= FCF_CHILDTHREAD;
                    break;
                case CALLMOD_BUILTIN:
                    flags |= FCF_BUILTIN;
                    break;
                case CALLMOD_NONE:
                    break;
                }

                switch (call->targetKind) {
                case CALLTARGET_NAME:
                    if (call->nsp.empty()) {
                        // func
                        importFlags |= tool::gsc::GET_CALL;
                        funcNspHash = obj.currentNamespace;
                        funcHash = obj.vmInfo->HashField(call->name.c_str());

                        std::unordered_map<uint64_t, FunctionOperator>::iterator funcIt{
                            obj.vmInfo->opFuncs.find(funcHash)
                        };

                        if (funcIt != obj.vmInfo->opFuncs.end()) {
                            // internal function call
                            return CompileOperatorCall(call, fobj, expressVal, funcIt->second);
                        }

                        // test dev call
                        if (!obj.config.noDevCallInline && !obj.devBlockDepth &&
                            fobj.m_vmInfo->devCallsNames.find(funcHash & hash::MASK60) !=
                                fobj.m_vmInfo->devCallsNames.end()) {
                            if (!expressVal) { // can't inline a returned value
                                devCallInlineEnd = new AscmNode();
                                fobj.AddNode(LineOf(call), new AscmNodeJump(devCallInlineEnd, OPCODE_DevblockBegin));

                                obj.devBlockDepth++;
                            }
                        }
                        obj.AddHash(call->name);
                    } else {
                        // namespace::func
                        obj.AddHash(call->name);
                        funcHash = obj.vmInfo->HashField(call->name.c_str());

                        if (call->nspIsPath) {
                            // does not accept hashed file names
                            if (!obj.vmInfo->HasFlag(VmFlags::VMF_FULL_FILE_NAMESPACE)) {
                                // technically we can assume that the filename and the namespace are the same, but
                                // it wouldn't be a good thing to allow.
                                Error(call->targetLoc, "This vm doesn't support calls with a script path (path::func)");
                                return false;
                            }

                            obj.AddInclude(call->nsp);
                            obj.AddHash(call->nsp);
                            importFlags |= tool::gsc::ACTS_USE_FULL_NAMESPACE;
                            funcNspHash = obj.vmInfo->HashField(call->nsp.c_str());
                        } else if (utils::EqualIgnoreCase("compiler", call->nsp)) {
                            compilerCallHash = funcHash;
                            importFlags |= tool::gsc::GET_CALL;
                            funcNspHash = obj.currentNamespace;

                            if (!obj.vmInfo->compilerHookFunctionName) {
                                Error(call->targetLoc, "no compiler:: function hook name defined for this vm");
                                return false;
                            }
                            funcHash = obj.vmInfo->compilerHookFunctionName;
                        } else {
                            obj.AddHash(call->nsp);
                            funcNspHash = obj.vmInfo->HashField(call->nsp.c_str());
                        }
                    }
                    break;
                case CALLTARGET_POINTER:
                    flags |= FCF_POINTER;
                    break;
                case CALLTARGET_CLASS_POINTER:
                    if (flags & FCF_METHOD) {
                        Error(call->targetLoc, "A class call can't have a self caller");
                        return false;
                    }
                    // [[ expression ]] -> func
                    obj.AddHash(call->name);
                    funcHash = obj.vmInfo->HashField(call->name.c_str());

                    flags |= FCF_POINTER_CLASS | FCF_POINTER;
                    break;
                }

                AddOp(fobj, call, OPCODE_PreScriptCall);

                // push params
                bool paramError{};
                int paramCount{};
                for (size_t i = call->args.size(); i > 0; i--) {
                    if (!CompileExpr(call->args[i - 1].get(), fobj, true)) {
                        paramError = true;
                    }
                    paramCount++;
                }

                if (compilerCallHash) {
                    // compiler::test(1, 2, 3) = hookfunc(#test, 1, 2, 3)
                    fobj.AddNode(LineOf(call), obj.BuildAscmNodeData((int64_t)compilerCallHash));
                    paramCount++;
                }

                // add self
                if (call->self) {
                    if (!CompileExpr(call->self.get(), fobj, true)) {
                        Error(call->targetLoc, "Error when parsing caller");
                        return false;
                    }
                }

                // add ptr
                if (flags & FCF_POINTER) {
                    if (!CompileExpr(call->pointer.get(), fobj, true)) {
                        Error(call->targetLoc, "Error when parsing pointer");
                        return false;
                    }
                }

                if (paramError) {
                    Error(call->argsLoc, "Error when parsing param list");
                    return false;
                }

                if (paramCount >= 256) {
                    Error(call->argsLoc, "Too many parameters for call");
                    return false;
                }

                OPCode opcode;
                if (flags & FCF_POINTER) {
                    if (flags & FCF_POINTER_CLASS) {
                        if (flags & FCF_THREAD) {
                            opcode = OPCODE_ClassFunctionThreadCall;
                        } else if (flags & FCF_CHILDTHREAD) {
                            opcode = OPCODE_ClassFunctionThreadCallEndOn;
                        } else if (flags & FCF_BUILTIN) {
                            Error(call->argsLoc, "Class pointer can't be used with builtin calls");
                            return false;
                        } else {
                            opcode = OPCODE_ClassFunctionCall;
                        }
                    } else if (flags & FCF_METHOD) {
                        if (flags & FCF_THREAD) {
                            opcode = OPCODE_ScriptMethodThreadCallPointer;
                        } else if (flags & FCF_CHILDTHREAD) {
                            opcode = OPCODE_ScriptMethodThreadCallPointerEndOn;
                        } else if (flags & FCF_BUILTIN) {
                            opcode = OPCODE_IW_BuiltinMethodCallPointer;
                        } else {
                            opcode = OPCODE_ScriptMethodCallPointer;
                        }
                    } else {
                        if (flags & FCF_THREAD) {
                            opcode = OPCODE_ScriptThreadCallPointer;
                        } else if (flags & FCF_CHILDTHREAD) {
                            opcode = OPCODE_ScriptThreadCallPointerEndOn;
                        } else if (flags & FCF_BUILTIN) {
                            opcode = OPCODE_IW_BuiltinFunctionCallPointer;
                        } else {
                            opcode = OPCODE_ScriptFunctionCallPointer;
                        }
                    }
                    fobj.AddNode(
                        LineOf(call),
                        new AscmNodeFunctionCall(opcode, flags, (byte)paramCount, funcHash, funcNspHash, obj.vmInfo)
                    );
                } else {
                    if (flags & FCF_METHOD) {
                        if (flags & FCF_THREAD) {
                            opcode = OPCODE_ScriptMethodThreadCall;
                            importFlags |= tool::gsc::T8GSCImportFlags::METHOD_THREAD;
                        } else if (flags & FCF_CHILDTHREAD) {
                            opcode = OPCODE_ScriptMethodThreadCallEndOn;
                            importFlags |= tool::gsc::T8GSCImportFlags::METHOD_CHILDTHREAD;
                        } else if (flags & FCF_BUILTIN) {
                            Error(call->argsLoc, "builtin modifier can only be used with pointer calls");
                            return false;
                        } else {
                            opcode = OPCODE_ScriptMethodCall;
                            importFlags |= tool::gsc::T8GSCImportFlags::METHOD;
                        }
                    } else {
                        if (flags & FCF_THREAD) {
                            opcode = OPCODE_ScriptThreadCall;
                            importFlags |= tool::gsc::T8GSCImportFlags::FUNCTION_THREAD;
                        } else if (flags & FCF_CHILDTHREAD) {
                            opcode = OPCODE_ScriptThreadCallEndOn;
                            importFlags |= tool::gsc::T8GSCImportFlags::FUNCTION_CHILDTHREAD;
                        } else if (flags & FCF_BUILTIN) {
                            Error(call->argsLoc, "builtin modifier can only be used with pointer calls");
                            return false;
                        } else {
                            opcode = OPCODE_ScriptFunctionCall;
                            importFlags |= tool::gsc::T8GSCImportFlags::FUNCTION;
                        }
                    }

                    AscmNodeFunctionCall* funcCall =
                        new AscmNodeFunctionCall(opcode, flags, (byte)paramCount, funcHash, funcNspHash, obj.vmInfo);

                    obj.AddImport(funcCall, funcNspHash, funcHash, paramCount, importFlags);

                    fobj.AddNode(LineOf(call), funcCall);
                }

                if (!expressVal) {
                    AddOp(fobj, call, OPCODE_DecTop);
                }
                if (devCallInlineEnd) {
                    obj.devBlockDepth--;
                    fobj.AddNode(LineOf(call), devCallInlineEnd);
                }
                return true;
            }

            /*
             * Statements
             */

            bool CompileStatements(const std::vector<StmtPtr>& stmts, FunctionObject& fobj) {
                bool ok{ true };
                for (const StmtPtr& stmt : stmts) {
                    if (!CompileStmt(stmt.get(), fobj)) {
                        ok = false; // do not return false so we can have multiple issues
                    }
                }
                return ok;
            }

            bool DefineLabel(const AstStatement* stmt, FunctionObject& fobj) {
                FunctionJumpLoc& loc = fobj.m_jumpLocs[stmt->label];

                if (loc.defined) {
                    Error(stmt->labelLoc, std::format("The location {} was defined twice!", stmt->label));
                    return false;
                }

                loc.defined = true;

                if (!loc.node) {
                    loc.node = new AscmNode();
                }

                fobj.AddNode(LineOf(stmt), loc.node);
                return true;
            }

            FunctionJumpLoc& UseLabel(FunctionObject& fobj, const AstOperator* op) {
                FunctionJumpLoc& loc = fobj.m_jumpLocs[op->target];
                if (!loc.node) {
                    loc.node = new AscmNode();
                }
                if (!loc.defLine) {
                    loc.defLine = op->loc.line;
                    loc.defColumn = op->loc.column;
                }
                return loc;
            }

            bool CompileStmt(const AstStatement* stmt, FunctionObject& fobj) {
                if (!stmt->label.empty() && !DefineLabel(stmt, fobj)) {
                    return false;
                }

                switch (stmt->GetType()) {
                case AST_BLOCK:
                    return CompileStatements(stmt->As<AstBlock>()->stmts, fobj);
                case AST_DEV_BLOCK: {
                    const AstDevBlock* dev{ stmt->As<AstDevBlock>() };
                    AscmNode* endBlock = new AscmNode();
                    AscmNode* djmp = new AscmNodeJump(endBlock, OPCODE_DevblockBegin);
                    obj.m_devBlocks.push_back(djmp);
                    fobj.AddNode(LineOf(dev), djmp);
                    obj.devBlockDepth++;
                    bool ok{ CompileStatements(dev->stmts, fobj) };
                    obj.devBlockDepth--;
                    fobj.AddNode(dev->loc.endLine, endBlock);
                    return ok;
                }
                case AST_IF:
                    return CompileIf(stmt->As<AstIf>(), fobj);
                case AST_WHILE:
                    return CompileWhile(stmt->As<AstWhile>(), fobj);
                case AST_DO_WHILE:
                    return CompileDoWhile(stmt->As<AstDoWhile>(), fobj);
                case AST_FOR:
                    return CompileFor(stmt->As<AstFor>(), fobj);
                case AST_FOREACH:
                    return CompileForeach(stmt->As<AstForeach>(), fobj);
                case AST_SWITCH:
                    return CompileSwitch(stmt->As<AstSwitch>(), fobj);
                case AST_EXPR_STMT:
                    return CompileExpr(stmt->As<AstExprStmt>()->expr.get(), fobj, false);
                case AST_OPERATOR:
                    return CompileOperator(stmt->As<AstOperator>(), fobj);
                case AST_NOP: {
                    const AstNop* nop{ stmt->As<AstNop>() };
                    int64_t count{ 1 };
                    if (nop->count && !EvalIntError(nop->count.get(), count)) {
                        return false;
                    }
                    if (count < 0) {
                        Error(nop, "Can't define a negative amount of nop");
                        return false;
                    }

                    for (int64_t i = 0; i < count; i++) {
                        AddOp(fobj, nop, OPCODE_Nop);
                    }
                    return true;
                }
                case AST_DEVOP: {
                    const AstDevOp* devop{ stmt->As<AstDevOp>() };
                    int64_t val;
                    if (!EvalIntError(devop->value.get(), val)) {
                        return false;
                    }
                    if (val < 0) {
                        Error(devop, "Invalid devop value (Negative)");
                        return false;
                    }
                    if (val > (obj.vmInfo->HasFlag(VmFlags::VMF_OPCODE_U16) ? 0xFFFF : 0xFF)) {
                        Error(devop, "Invalid devop value (Too large)");
                        return false;
                    }

                    fobj.AddNode(LineOf(devop), new AscmNodeRawOpCode((uint16_t)val));
                    return true;
                }
                case AST_ARRAY_UNPACK:
                    return CompileArrayUnpack(stmt->As<AstArrayUnpack>(), fobj);
                case AST_ERROR_STMT:
                    // syntax error, already reported by the parser
                    return false;
                default:
                    Error(stmt, "Unhandled statement type");
                    return false;
                }
            }

            bool CompileIf(const AstIf* ifs, FunctionObject& fobj) {
                bool ok{ true };

                int64_t v;
                if (EvalInt(ifs->cond.get(), v)) {
                    if (v) {
                        // no else
                        return CompileStmt(ifs->onTrue.get(), fobj);
                    }
                    if (!ifs->onFalse) {
                        // no else
                        return true;
                    }
                    // only else
                    return CompileStmt(ifs->onFalse.get(), fobj);
                }

                AscmNode* elseStart = new AscmNode();
                ok = CompileExpr(ifs->cond.get(), fobj, true) && ok;

                fobj.AddNode(LineOf(ifs->cond.get()), new AscmNodeJump(elseStart, OPCODE_JumpOnFalse));

                ok = CompileStmt(ifs->onTrue.get(), fobj) && ok;

                if (ifs->onFalse) { // else
                    AscmNode* endElse = new AscmNode();
                    fobj.AddNode(LineOf(ifs->onFalse.get()), new AscmNodeJump(endElse, OPCODE_Jump));
                    fobj.AddNode(LineOf(ifs->onFalse.get()), elseStart);

                    ok = CompileStmt(ifs->onFalse.get(), fobj) && ok;

                    fobj.AddNode(ifs->loc.endLine, endElse);
                } else {
                    fobj.AddNode(ifs->loc.endLine, elseStart);
                }

                return ok;
            }

            bool CompileWhile(const AstWhile* wh, FunctionObject& fobj) {
                bool ok{ true };

                int64_t v;
                bool extracted{ EvalInt(wh->cond.get(), v) };

                if (extracted && !v) {
                    return true; // never executed
                }

                AscmNode* loopBreak = new AscmNode();
                AscmNode* loopContinue = new AscmNode();

                fobj.PushContinueNode(loopContinue);
                fobj.PushBreakNode(loopBreak);

                fobj.AddNode(LineOf(wh), loopContinue);

                if (!extracted) {
                    // if the value is constantly true, we don't need to write the condition
                    ok = CompileExpr(wh->cond.get(), fobj, true) && ok;

                    fobj.AddNode(LineOf(wh->cond.get()), new AscmNodeJump(loopBreak, OPCODE_JumpOnFalse));
                }

                ok = CompileStmt(wh->body.get(), fobj) && ok;

                fobj.AddNode(LineOf(wh->body.get()), new AscmNodeJump(loopContinue, OPCODE_Jump));

                fobj.AddNode(LineOf(wh->body.get()), loopBreak);

                fobj.PopContinueNode();
                fobj.PopBreakNode();

                return ok;
            }

            bool CompileDoWhile(const AstDoWhile* dw, FunctionObject& fobj) {
                bool ok{ true };
                AscmNode* loopStart = new AscmNode();
                AscmNode* loopBreak = new AscmNode();
                AscmNode* loopContinue = new AscmNode();

                fobj.PushContinueNode(loopContinue);
                fobj.PushBreakNode(loopBreak);

                fobj.AddNode(LineOf(dw), loopStart);

                ok = CompileStmt(dw->body.get(), fobj) && ok;

                fobj.AddNode(LineOf(dw), loopContinue);

                int64_t v;
                if (EvalInt(dw->cond.get(), v)) {
                    if (v) {
                        fobj.AddNode(LineOf(dw->cond.get()), new AscmNodeJump(loopStart, OPCODE_Jump));
                    }
                } else {
                    ok = CompileExpr(dw->cond.get(), fobj, true) && ok;
                    fobj.AddNode(LineOf(dw->cond.get()), new AscmNodeJump(loopStart, OPCODE_JumpOnTrue));
                }

                fobj.AddNode(LineOf(dw->cond.get()), loopBreak);

                fobj.PopContinueNode();
                fobj.PopBreakNode();

                return ok;
            }

            bool CompileFor(const AstFor* fr, FunctionObject& fobj) {
                bool ok{ true };

                // init expression
                if (fr->init) {
                    ok = CompileExpr(fr->init.get(), fobj, false) && ok;
                }

                AscmNode* loopStart = new AscmNode();
                AscmNode* loopBreak = new AscmNode();
                AscmNode* loopContinue = new AscmNode();

                fobj.AddNode(LineOf(fr), loopStart);

                // condition expression
                if (fr->cond) {
                    if (CompileExpr(fr->cond.get(), fobj, true)) {
                        fobj.AddNode(LineOf(fr->cond.get()), new AscmNodeJump(loopBreak, OPCODE_JumpOnFalse));
                    } else {
                        ok = false;
                    }
                }

                fobj.PushContinueNode(loopContinue);
                fobj.PushBreakNode(loopBreak);

                ok = CompileStmt(fr->body.get(), fobj) && ok;

                fobj.PopContinueNode();
                fobj.PopBreakNode();

                // delta expression
                fobj.AddNode(LineOf(fr->body.get()), loopContinue);

                if (fr->step) {
                    ok = CompileExpr(fr->step.get(), fobj, false) && ok;
                }

                fobj.AddNode(fr->loc.endLine, new AscmNodeJump(loopStart, OPCODE_Jump));
                fobj.AddNode(fr->loc.endLine, loopBreak);

                return ok;
            }

            bool RegisterTmpVar(FunctionObject& fobj, const AstNode* at, const char* what, FunctionVar*& out) {
                std::pair<const char*, FunctionVar*> var{ fobj.RegisterVarRnd() };
                if (var.first) {
                    Error(at, std::format("Error when registering {} variable: {}", what, var.first));
                    return false;
                }
                out = var.second;
                return true;
            }

            bool RegisterNamedVar(
                FunctionObject& fobj, const AstNode* at, const std::string& name, const char* what, FunctionVar*& out
            ) {
                std::pair<const char*, FunctionVar*> var{ fobj.RegisterVar(name, true) };
                if (var.first) {
                    Error(at, std::format("Error when registering {} variable: {}", what, var.first));
                    return false;
                }
                out = var.second;
                return true;
            }

            bool CompileForeach(const AstForeach* fe, FunctionObject& fobj) {
                FunctionVar* arrayVal{};
                FunctionVar* keyVar{};
                FunctionVar* valueVar{};

                if (!RegisterTmpVar(fobj, fe, "foreach", arrayVal)) {
                    return false;
                }

                // foreach (key, value in level.var_4afb8f5a) {
                if (!fe->key.empty()) {
                    // key,value in
                    if (!RegisterNamedVar(fobj, fe, fe->key, "foreach key", keyVar) ||
                        !RegisterNamedVar(fobj, fe, fe->value, "foreach value", valueVar)) {
                        return false;
                    }
                } else {
                    // value in
                    if (!RegisterTmpVar(fobj, fe, "foreach key", keyVar) ||
                        !RegisterNamedVar(fobj, fe, fe->value, "foreach value", valueVar)) {
                        return false;
                    }
                }

                bool ok{ true };

                const AstExpr* arrVal{ fe->iterable.get() };

                ok = CompileExpr(arrVal, fobj, true) && ok;

                uint64_t forEachType = obj.gscHandler->buildFlags & tool::gsc::GOHF_FOREACH_TYPE_MASK;

                switch (forEachType) {
                case tool::gsc::GOHF_FOREACH_TYPE_T8:
                    return CompileForeachT8(fe, fobj, arrayVal, keyVar, valueVar) && ok;
                case tool::gsc::GOHF_FOREACH_TYPE_T9:
                    return CompileForeachT9(fe, fobj, arrayVal, keyVar, valueVar) && ok;
                case tool::gsc::GOHF_FOREACH_TYPE_JUP:
                    return CompileForeachJup(fe, fobj, arrayVal, keyVar, valueVar) && ok;
                default:
                    Error(fe, std::format("foreach not implemented for vm {} (0x{:x})", obj.vmInfo->name, forEachType));
                    return false;
                }
            }

            bool CompileForeachT8(
                const AstForeach* fe, FunctionObject& fobj, FunctionVar* arrayVal, FunctionVar* keyVar,
                FunctionVar* valueVar
            ) {
                FunctionVar* iteratorVal{};
                if (!RegisterTmpVar(fobj, fe, "foreach iterator", iteratorVal)) {
                    return false;
                }
                const AstNode* arr{ fe->iterable.get() };
                const AstNode* body{ fe->body.get() };

                // array = ...;
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, arr, OPCODE_SetVariableField);
                // key = firstarray(array);
                AddVarOp(fobj, arr, arrayVal, OPCODE_FirstArrayKeyCached);
                AddVarOp(fobj, arr, keyVar, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, arr, OPCODE_SetVariableField);

                AscmNode* loopBreak = new AscmNode();
                AscmNode* loopContinue = new AscmNode();
                AscmNode* loopIt = new AscmNode();

                fobj.PushBreakNode(loopBreak);
                fobj.PushContinueNode(loopContinue);

                fobj.AddNode(LineOf(arr), loopIt);
                // jumpiffalse(isdefined(key)) loopBreak
                AddVarOp(fobj, arr, keyVar, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_IsDefined);
                fobj.AddNode(LineOf(arr), new AscmNodeJump(loopBreak, OPCODE_JumpOnFalse));

                // value = array[key];
                AddVarOp(fobj, arr, keyVar, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_EvalArray);
                AddVarOp(fobj, arr, valueVar, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, arr, OPCODE_SetVariableField);

                // nextarray(array, key, iterator)
                AddVarOp(fobj, arr, keyVar, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, arr, iteratorVal, OPCODE_SetNextArrayKeyCached);

                bool ok{ CompileStmt(fe->body.get(), fobj) };

                fobj.AddNode(LineOf(body), loopContinue);
                // key = iterator;
                AddVarOp(fobj, body, iteratorVal, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, body, keyVar, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, body, OPCODE_SetVariableField);

                // loop back
                fobj.AddNode(LineOf(body), new AscmNodeJump(loopIt, OPCODE_Jump));

                fobj.PopBreakNode();
                fobj.PopContinueNode();
                // end
                fobj.AddNode(LineOf(body), loopBreak);
                return ok;
            }

            bool CompileForeachT9(
                const AstForeach* fe, FunctionObject& fobj, FunctionVar* arrayVal, FunctionVar* keyVar,
                FunctionVar* valueVar
            ) {
                FunctionVar* nextVar{};
                FunctionVar* iteratorVal{};
                if (!RegisterTmpVar(fobj, fe, "foreach next", nextVar) ||
                    !RegisterTmpVar(fobj, fe, "foreach iterator", iteratorVal)) {
                    return false;
                }
                const AstNode* arr{ fe->iterable.get() };
                const AstNode* body{ fe->body.get() };

                // array = ...;
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, arr, OPCODE_SetVariableField);
                // iterator = firstarray(array);
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_FirstArrayKey);
                AddVarOp(fobj, arr, iteratorVal, OPCODE_SetLocalVariableCached);

                AscmNode* loopBreak = new AscmNode();
                AscmNode* loopContinue = new AscmNode();
                AscmNode* loopIt = new AscmNode();

                fobj.PushBreakNode(loopBreak);
                fobj.PushContinueNode(loopContinue);

                fobj.AddNode(LineOf(arr), loopIt);
                // jumpiffalse(isdefined(iterator)) loopBreak
                AddVarOp(fobj, arr, iteratorVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_IsDefined);
                fobj.AddNode(LineOf(arr), new AscmNodeJump(loopBreak, OPCODE_JumpOnFalse));

                // key = iteratorkey(iterator);
                AddVarOp(fobj, arr, iteratorVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_T9_IteratorKey);
                AddVarOp(fobj, arr, keyVar, OPCODE_SetLocalVariableCached);

                // val = iteratorval(iterator);
                AddVarOp(fobj, arr, iteratorVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_T9_IteratorVal);
                AddVarOp(fobj, arr, valueVar, OPCODE_SetLocalVariableCached);

                // next = iteratornext(iterator);
                AddVarOp(fobj, arr, iteratorVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_T9_IteratorNext);
                AddVarOp(fobj, arr, nextVar, OPCODE_SetLocalVariableCached);

                bool ok{ CompileStmt(fe->body.get(), fobj) };

                fobj.AddNode(LineOf(body), loopContinue);
                // iterator = next;
                AddVarOp(fobj, body, nextVar, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, body, iteratorVal, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, body, OPCODE_SetVariableField);

                // loop back
                fobj.AddNode(LineOf(body), new AscmNodeJump(loopIt, OPCODE_Jump));

                fobj.PopBreakNode();
                fobj.PopContinueNode();
                // end
                fobj.AddNode(LineOf(body), loopBreak);
                return ok;
            }

            bool CompileForeachJup(
                const AstForeach* fe, FunctionObject& fobj, FunctionVar* arrayVal, FunctionVar* keyVar,
                FunctionVar* valueVar
            ) {
                const AstNode* arr{ fe->iterable.get() };
                const AstNode* body{ fe->body.get() };

                // array = ...;
                AddVarOp(fobj, arr, arrayVal, OPCODE_SetLocalVariableCached);
                // key = getfirstarraykey(array);
                AddOp(fobj, arr, OPCODE_PreScriptCall);
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableCached);
                AddScriptCall(
                    fobj,
                    arr,
                    OPCODE_CallBuiltinFunction,
                    1,
                    obj.vmInfo->HashField("getfirstarraykey"),
                    obj.currentNamespace,
                    tool::gsc::FUNCTION | tool::gsc::GET_CALL
                );
                AddVarOp(fobj, arr, keyVar, OPCODE_SetLocalVariableCached);

                AscmNode* loopBreak = new AscmNode();
                AscmNode* loopContinue = new AscmNode();
                AscmNode* loopIt = new AscmNode();

                fobj.PushBreakNode(loopBreak);
                fobj.PushContinueNode(loopContinue);

                fobj.AddNode(LineOf(arr), loopIt);
                // jumpiffalse(isdefined(key)) loopBreak
                AddVarOp(fobj, arr, keyVar, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_IsDefined);
                fobj.AddNode(LineOf(arr), new AscmNodeJump(loopBreak, OPCODE_JumpOnFalse));

                // val = array[key];
                AddVarOp(fobj, arr, keyVar, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, arr, arrayVal, OPCODE_EvalLocalVariableCached);
                AddOp(fobj, arr, OPCODE_EvalArray);
                AddVarOp(fobj, arr, valueVar, OPCODE_SetLocalVariableCached);

                bool ok{ CompileStmt(fe->body.get(), fobj) };

                fobj.AddNode(LineOf(body), loopContinue);
                // key = getnextarraykey(array, key);
                AddOp(fobj, body, OPCODE_PreScriptCall);
                AddVarOp(fobj, body, keyVar, OPCODE_EvalLocalVariableCached);
                AddVarOp(fobj, body, arrayVal, OPCODE_EvalLocalVariableCached);
                AddScriptCall(
                    fobj,
                    body,
                    OPCODE_CallBuiltinFunction,
                    2,
                    obj.vmInfo->HashField("getnextarraykey"),
                    obj.currentNamespace,
                    tool::gsc::FUNCTION | tool::gsc::GET_CALL
                );
                AddVarOp(fobj, body, keyVar, OPCODE_SetLocalVariableCached);

                // loop back
                fobj.AddNode(LineOf(body), new AscmNodeJump(loopIt, OPCODE_Jump));

                fobj.PopBreakNode();
                fobj.PopContinueNode();
                // end
                fobj.AddNode(LineOf(body), loopBreak);

                // key = undefined; array = undefined; the variables are reset at the end of the loop
                AddOp(fobj, body, OPCODE_GetUndefined);
                AddVarOp(fobj, body, keyVar, OPCODE_SetLocalVariableCached);
                AddOp(fobj, body, OPCODE_GetUndefined);
                AddVarOp(fobj, body, arrayVal, OPCODE_SetLocalVariableCached);
                return ok;
            }

            bool CompileSwitch(const AstSwitch* sw, FunctionObject& fobj) {
                FunctionVar* var{};
                if (!RegisterTmpVar(fobj, sw, "switch", var)) {
                    return false;
                }

                /*
                  var = expression1

                  if (var == case1) goto LOC_1
                  if (var == case2) goto LOC_2
                  ...
                  goto LOC_DEF
                  LOC_1:
                    ...
                  LOC_2:
                    ...
                    ...
                  LOC_DEF:
                    ...
                  LOC_ENDSWITCH:
                    ...
                 */
                bool ok{ true };

                ok = CompileExpr(sw->value.get(), fobj, true) && ok;

                AddVarOp(fobj, sw->value.get(), var, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, sw->value.get(), OPCODE_SetVariableField);

                // build jump table
                std::vector<AscmNode*> caseNodes{};
                AscmNode* defaultNode{};

                for (const AstSwitchCase& c : sw->cases) {
                    AscmNode* jmpNode = new AscmNode();
                    caseNodes.push_back(jmpNode);

                    if (c.isDefault) {
                        if (defaultNode) {
                            Error(c.loc, "A switch can't have more than one default block");
                            ok = false;
                        } else {
                            defaultNode = jmpNode;
                        }
                        continue;
                    }

                    ok = CompileExpr(c.value.get(), fobj, true) && ok;
                    AddVarOp(fobj, c.value.get(), var, OPCODE_EvalLocalVariableCached);
                    AddOp(fobj, c.value.get(), OPCODE_Equal);
                    fobj.AddNode(LineOf(c.value.get()), new AscmNodeJump(jmpNode, OPCODE_JumpOnTrue));
                }

                // push content
                AscmNode* endSwitchNode = new AscmNode();
                fobj.PushBreakNode(endSwitchNode);

                fobj.AddNode(LineOf(sw), new AscmNodeJump(defaultNode ? defaultNode : endSwitchNode, OPCODE_Jump));

                for (size_t i = 0; i < sw->cases.size(); i++) {
                    fobj.AddNode(sw->cases[i].loc.line, caseNodes[i]);

                    ok = CompileStatements(sw->cases[i].stmts, fobj) && ok;
                }

                fobj.AddNode(sw->loc.endLine, endSwitchNode);

                fobj.PopBreakNode();

                return ok;
            }

            bool CompileArrayUnpack(const AstArrayUnpack* unpack, FunctionObject& fobj) {
                FunctionVar* arrVar{};
                if (!RegisterTmpVar(fobj, unpack, "array unpack", arrVar)) {
                    return false;
                }

                if (!CompileExpr(unpack->value.get(), fobj, true)) {
                    return false;
                }
                AddVarOp(fobj, unpack, arrVar, OPCODE_EvalLocalVariableRefCached);
                AddOp(fobj, unpack, OPCODE_SetVariableField);

                for (size_t i = unpack->names.size(); i > 0; i--) {
                    const AstNamedLoc& named{ unpack->names[i - 1] };

                    std::pair<const char*, FunctionVar*> var{ fobj.RegisterVar(named.name, true) };
                    if (var.first) {
                        Error(
                            named.loc,
                            std::format("Error when registering array unpack variable {}: {}", named.name, var.first)
                        );
                        return false;
                    }

                    size_t line{ named.loc.line };
                    fobj.AddNode(line, obj.BuildAscmNodeData((int64_t)(i - 1)));
                    fobj.AddNode(line, new AscmNodeVariable(arrVar->id, OPCODE_EvalLocalVariableCached));
                    fobj.AddNode(line, new AscmNodeOpCode(OPCODE_EvalArray));
                    fobj.AddNode(line, new AscmNodeVariable(var.second->id, OPCODE_EvalLocalVariableRefCached));
                    fobj.AddNode(line, new AscmNodeOpCode(OPCODE_SetVariableField));
                }

                return true;
            }

            bool CompileOperator(const AstOperator* op, FunctionObject& fobj) {
                switch (op->op) {
                case OPERATOR_BREAK: {
                    if (op->hasTarget) {
                        Error(op, "Can't specify jump location with break");
                        return false;
                    }

                    AscmNode* loc = fobj.PeekBreakNode();

                    if (!loc) {
                        Error(op, "Not in a break context");
                        return false;
                    }

                    fobj.AddNode(LineOf(op), new AscmNodeJump(loc, OPCODE_Jump));
                    return true;
                }
                case OPERATOR_CONTINUE: {
                    if (op->hasTarget) {
                        Error(op, "Can't specify jump location with continue");
                        return false;
                    }

                    AscmNode* loc = fobj.PeekContinueNode();

                    if (!loc) {
                        Error(op, "Not in a continue context");
                        return false;
                    }

                    fobj.AddNode(LineOf(op), new AscmNodeJump(loc, OPCODE_Jump));
                    return true;
                }
                case OPERATOR_GOTO: {
                    if (!op->hasTarget) {
                        Error(op, "goto should be used with a jump location");
                        return false;
                    }

                    FunctionJumpLoc& loc = UseLabel(fobj, op);
                    fobj.AddNode(LineOf(op), new AscmNodeJump(loc.node, OPCODE_Jump));
                    return true;
                }
                case OPERATOR_JUMPDEV: {
                    if (!op->hasTarget) {
                        Error(op, "jumpdev should be used with a jump location");
                        return false;
                    }

                    FunctionJumpLoc& loc = UseLabel(fobj, op);

                    AscmNode* djmp = new AscmNodeJump(loc.node, OPCODE_DevblockBegin);
                    obj.m_devBlocks.push_back(djmp);
                    fobj.AddNode(LineOf(op), djmp);
                    return true;
                }
                case OPERATOR_RETURN: {
                    if (!op->value) {
                        AddOp(fobj, op, OPCODE_End);
                        return true;
                    }

                    if (!CompileExpr(op->value.get(), fobj, true)) {
                        return false;
                    }

                    AddOp(fobj, op, OPCODE_Return);
                    return true;
                }
                case OPERATOR_WAIT: {
                    if (!op->value) {
                        Error(op, "wait should be used with a value");
                        return false;
                    }

                    if (!CompileExpr(op->value.get(), fobj, true)) {
                        return false;
                    }

                    AddOp(fobj, op, OPCODE_Wait);
                    return true;
                }
                }

                Error(op, std::format("Unknown operator type {}", op->opName));
                return false;
            }

            /*
             * Top level
             */

            bool CompileFunctionParams(const AstFunction* func, FunctionObject& exp) {
                bool varargDetected{};

                for (const AstParam& param : func->params) {
                    if (varargDetected) {
                        Error(param.loc, "Can't register param after a vararg");
                        return false;
                    }

                    byte idfFlags{};
                    std::string paramIdf{};
                    if (param.vararg) {
                        varargDetected = true;
                        if (!obj.gscHandler->HasFlag(tool::gsc::GOHF_SUPPORT_VAR_VA)) {
                            Error(param.loc, "Modifier not available for this vm: vararg...");
                            return false;
                        }
                        exp.m_flags |= tool::gsc::T8GSCExportFlags::VE;

                        paramIdf = "vararg";

                        if (exp.m_params == 256) {
                            Error(param.loc, std::format("Can't register param '{}': too many params", paramIdf));
                            return false;
                        }

                        exp.m_params++;

                        std::pair<const char*, FunctionVar*> vardef{
                            exp.RegisterVar(paramIdf, false, tool::gsc::opcode::VARIADIC)
                        };
                        if (vardef.first) {
                            Error(param.loc, vardef.first);
                            return false;
                        }

                        if (obj.gscHandler->HasFlag(tool::gsc::GOHF_VAR_VA_COUNT)) {
                            std::string paramIdfCount = "varargcount";
                            if (exp.m_params == 256) {
                                Error(
                                    param.loc,
                                    std::format("Can't register param '{}': too many params", paramIdfCount)
                                );
                                return false;
                            }
                            exp.m_params++;

                            std::pair<const char*, FunctionVar*> countdef{ exp.RegisterVar(paramIdfCount, false) };
                            if (countdef.first) {
                                Error(param.loc, countdef.first);
                                return false;
                            }

                            if (!obj.config.noOptimizer && !IsVarArgModified(func->body.get())) {
                                varArgCountFuncs.insert(&exp);
                            }
                        }
                        continue;
                    }

                    if (param.modifier == '*') {
                        // ptr (T9)
                        if (!obj.gscHandler->HasFlag(tool::gsc::GOHF_SUPPORT_VAR_PTR)) {
                            Error(param.loc, "Modifier not available for this vm: *");
                            return false;
                        }
                        idfFlags = tool::gsc::opcode::T9_VAR_REF;
                    } else if (param.modifier == '&') {
                        // ref (T8)
                        if (!obj.gscHandler->HasFlag(tool::gsc::GOHF_SUPPORT_VAR_REF)) {
                            Error(param.loc, "Modifier not available for this vm: &");
                            return false;
                        }
                        idfFlags = tool::gsc::opcode::ARRAY_REF;
                    } else if (param.modifier) {
                        Error(param.loc, std::format("Modifier not implemented: {}", param.modifier));
                        return false;
                    }

                    paramIdf = param.name;

                    if (exp.m_params == 256) {
                        Error(param.nameLoc, std::format("Can't register param '{}': too many params", paramIdf));
                        return false;
                    }

                    exp.m_params++;

                    std::pair<const char*, FunctionVar*> vardef{ exp.RegisterVar(paramIdf, false, idfFlags) };

                    if (vardef.first) {
                        Error(param.nameLoc, vardef.first);
                        return false;
                    }

                    if (param.defaultValue) {
                        const AstExpr* defaultValueExp{ param.defaultValue.get() };

                        /*
                            if (!isdefined(param)) {
                                param = defaultValueExp;
                            }
                         */
                        if (obj.HasOpCode(OPCODE_EvalLocalVariableDefined)) {
                            AddVarOp(exp, defaultValueExp, vardef.second, OPCODE_EvalLocalVariableDefined);
                        } else {
                            AddVarOp(exp, defaultValueExp, vardef.second, OPCODE_EvalLocalVariableCached);
                            AddOp(exp, defaultValueExp, OPCODE_IsDefined);
                        }
                        AscmNode* afterNode = new AscmNode();
                        exp.AddNode(LineOf(defaultValueExp), new AscmNodeJump(afterNode, OPCODE_JumpOnTrue));
                        if (!CompileExpr(defaultValueExp, exp, true)) {
                            Error(
                                defaultValueExp,
                                std::format("Can't create expression node for variable {}", paramIdf)
                            );
                            return false;
                        }
                        AddVarOp(exp, defaultValueExp, vardef.second, OPCODE_EvalLocalVariableRefCached);
                        AddOp(exp, defaultValueExp, OPCODE_SetVariableField);
                        exp.AddNode(LineOf(defaultValueExp), afterNode);
                    }
                }
                return true;
            }

            FunctionObject* CompileFunction(const AstFunction* func, byte forceFlags = 0) {
                bool hasName{ !func->name.empty() };

                std::string name = hasName ? func->name
                                           : utils::va(
                                                 "$nameless_%llx",
                                                 (obj.config.obfuscate ? (obj.emptyNameInc += 1 + utils::data::Rand())
                                                                       : obj.emptyNameInc++)
                                             );

                obj.AddHash(name);
                uint64_t nameHashed = obj.vmInfo->HashField(name.data());

                std::pair<std::unordered_map<uint64_t, FunctionObject>::iterator, bool> res{
                    obj.exports
                        .try_emplace(nameHashed, obj, nameHashed, obj.currentNamespace, obj.fileNameSpace, obj.vmInfo)
                };

                if (!res.second) {
                    Error(func, std::format("The export {} was defined twice", name));
                    return nullptr;
                }

                FunctionObject& exp = res.first->second;

                exp.m_flags |= forceFlags;

                // handle modifiers

                if (func->isDetour) {
                    if (!func->detourScript.empty()) {
                        // function detour
                        std::string dscriptp{ obj.GetIncludeName(func->detourScript) };
                        obj.AddHash(func->detourNsp);
                        obj.AddHash(dscriptp);
                        obj.AddHash(func->detourFunc);
                        exp.detour.nsp = obj.vmInfo->HashField(func->detourNsp);
                        exp.detour.func = obj.vmInfo->HashField(func->detourFunc);
                        exp.detour.script = obj.vmInfo->HashPath(dscriptp);
                    } else {
                        // builtin detour
                        obj.AddHash(func->detourFunc);
                        exp.detour.nsp = 0;
                        exp.detour.func = obj.vmInfo->HashField(func->detourFunc);
                        exp.detour.script = 0;
                    }
                }

                if (func->isPrivate) {
                    exp.m_flags |= tool::gsc::T8GSCExportFlags::PRIVATE;
                }

                if (func->isAutoexec) {
                    exp.m_flags |= tool::gsc::T8GSCExportFlags::AUTOEXEC;

                    if (func->autoexecOrder) {
                        // use user order
                        int64_t order;
                        if (!EvalIntError(func->autoexecOrder.get(), order)) {
                            return nullptr;
                        }
                        exp.autoexecOrder = order;
                    } else {
                        // use natural order
                        exp.autoexecOrder = obj.autoexecOrder++;
                    }
                }

                if (func->isEventHandler) {
                    if (!obj.gscHandler->HasFlag(tool::gsc::GOHF_SUPPORT_EV_HANDLER)) {
                        Error(func, "event_handler functions not available for this vm");
                        return nullptr;
                    }
                    exp.m_flags |= tool::gsc::T8GSCExportFlags::EVENT;
                    obj.AddHash(func->eventName);
                    exp.m_data_name = obj.vmInfo->HashField(func->eventName.data());
                }

                // handle params

                if (!CompileFunctionParams(func, exp)) {
                    return nullptr;
                }

                // handle block

                // weirdly, their gsc compiler is converting top level breaks to jump to the end of the function
                AscmNode* endNode = new AscmNodeOpCode(OPCODE_End);
                exp.PushBreakNode(endNode);
                bool badRef{};

                if (!CompileStmt(func->body.get(), exp)) {
                    badRef = true;
                }

                exp.PopBreakNode();

                if (obj.devBlockDepth) {
                    // add a dev block from start to begin
                    AscmNode* djmp = new AscmNodeJump(endNode, OPCODE_DevblockBegin);
                    obj.m_devBlocks.push_back(djmp);
                    exp.AddNode(exp.m_nodes.begin(), LineOf(func), djmp);
                }

                exp.AddNode(func->loc.endLine, endNode);

                for (std::pair<const std::string, FunctionJumpLoc>& entry : exp.m_jumpLocs) {
                    FunctionJumpLoc& loc{ entry.second };
                    if (loc.defined) {
                        continue;
                    }

                    Location at{ func->body->loc };
                    if (loc.defLine) {
                        at.line = (uint32_t)loc.defLine;
                        at.column = (uint32_t)loc.defColumn;
                    }
                    Error(at, std::format("The location {} was used, but isn't declared", entry.first));

                    badRef = true;

                    if (loc.node) {
                        delete loc.node; // free loc
                        loc.node = nullptr;
                    }
                }

                exp.AddNode(exp.m_nodes.begin(), LineOf(func), exp.CreateParamNode());

                if (badRef) {
                    Error(func, std::format("Can't compile function '{}'", hasName ? name : "<no name>"));
                    return nullptr;
                }

                return &exp;
            }

            bool CompileClass(const AstClassDef* cls) {
                const std::string& clsName{ cls->name };

                if (!obj.gscHandler->GetVTableImportFlags()) {
                    Error(cls, std::format("This vm doesn't support classes, can't register '{}'", clsName));
                    return false;
                }

                obj.AddHash(clsName);
                uint64_t clsNameHash = obj.vmInfo->HashField(clsName);

                ClassCompileContext cctx{ clsNameHash };
                obj.clsCtx = &cctx;
                utils::CloseEnd ce{ [this] { obj.clsCtx = nullptr; } };

                bool ok = true;

                if (!cls->parents.empty()) {
                    // todo: parse parent classes
                    Error(cls, std::format("Parent classes not implemented yet: class {}", clsName));
                    ok = false;
                }

                std::unordered_set<uint64_t> varNames{};
                for (const AstClassVar& var : cls->vars) {
                    obj.AddHash(var.name);
                    uint64_t varNameHash = obj.vmInfo->HashField(var.name);

                    if (!varNames.insert(varNameHash).second) {
                        Error(var.loc, std::format("Class property {} registered twice in {}", var.name, clsName));
                        ok = false;
                    }
                }

                std::pair<std::unordered_map<uint64_t, FunctionObject>::iterator, bool> res{
                    obj.exports
                        .try_emplace(clsNameHash, obj, clsNameHash, obj.currentNamespace, obj.fileNameSpace, obj.vmInfo)
                };

                if (!res.second) {
                    Error(cls, std::format("The export {} was defined twice", clsName));
                    return false;
                }

                FunctionObject& exp = res.first->second;
                exp.m_flags = tool::gsc::CLASS_VTABLE;

                size_t line{ LineOf(cls) };

                exp.AddNode(line, exp.CreateParamNode());

                /*

        .00000000: 000d CheckClearParams
        .00000002: 000e PreScriptCall
        .00000004: 000f CallBuiltinFunction       params: 0 spawnstruct
        .00000010: 06a1 GetZero
        .00000012: 0d29 EvalFieldVariableFromGlobalObject classes.cluielemtext
        .0000001c: 09b5 SetVariableFieldFromEvalArrayRef

        .0000001e: 0bb2 GetResolveFunction        &cluielem::function_7bfd10e6
        .00000028: 0253 GetUnsignedInteger        2080182502 (0x7bfd10e6)
        .00000030: 0b50 GetZero
        .00000032: 05dc EvalGlobalObjectFieldVariable classes.cluielemtext
        .0000003c: 0096 EvalArray
        .0000003e: 0749 CastFieldObject
        .00000040: 0967 EvalFieldVariableRef      __vtable
        .00000048: 0439 SetVariableFieldFromEvalArrayRef

                */
                exp.AddNode(line, new AscmNodeOpCode(OPCODE_PreScriptCall));
                uint64_t ss = obj.vmInfo->HashField("spawnstruct");
                AddScriptCall(
                    exp,
                    cls,
                    OPCODE_CallBuiltinFunction,
                    0,
                    ss,
                    obj.currentNamespace,
                    tool::gsc::FUNCTION | tool::gsc::GET_CALL
                );
                exp.AddNode(line, new AscmNodeOpCode(OPCODE_GetZero));

                std::unordered_map<uint64_t, GlobalVariableDef>::iterator gvarIt{
                    exp.m_vmInfo->globalvars.find(obj.vmInfo->HashField("classes"))
                };

                if (gvarIt == exp.m_vmInfo->globalvars.end()) {
                    Error(cls, "Can't find classes global variable, does this vm support classes?");
                    return false;
                }

                GlobalVariableDef& gv = gvarIt->second;

                if (obj.HasOpCode(OPCODE_T9_EvalFieldVariableFromGlobalObject)) {
                    // T9
                    if (!AddGlobal(exp, cls, gv, OPCODE_T9_EvalFieldVariableFromGlobalObject)) {
                        return false;
                    }
                    exp.AddNode(line, exp.CreateFieldHashRaw(clsNameHash));
                } else {
                    if (gv.getOpCode) { // T7
                        exp.AddNode(line, new AscmNodeOpCode(gv.getOpCode));
                    } else if (!AddGlobal(exp, cls, gv, OPCODE_GetGlobalObject)) { // T8
                        return false;
                    }

                    exp.AddNode(line, exp.CreateFieldHash(clsNameHash, OPCODE_EvalFieldVariableRef));
                }

                if (obj.HasOpCode(OPCODE_T9_EvalFieldVariableFromGlobalObject)) {
                    exp.AddNode(line, new AscmNodeOpCode(OPCODE_T9_SetVariableFieldFromEvalArrayRef));
                } else {
                    exp.AddNode(line, new AscmNodeOpCode(OPCODE_EvalArrayRef));
                    exp.AddNode(line, new AscmNodeOpCode(OPCODE_SetVariableField));
                }

                exp.AddNode(cls->loc.endLine, new AscmNodeOpCode(OPCODE_End));

                Warning(cls, std::format("Class not yet fully implemented: {}", clsName));
                return ok;
            }

            bool CompileInclude(const AstInclude* inc) {
                // add the include/using into the includes
                obj.AddInclude(inc->path);
                return true;
            }

            bool CompilePrecache(const AstPrecache* prec) {
                if (!obj.config.precache) {
                    Warning(prec, "No precache handler available, but a #preache was declared");
                    return true;
                }

                if (prec->type.empty()) {
                    Error(prec->typeLoc, "Empty precache type");
                    return false;
                }

                if (prec->value.empty()) {
                    Error(prec->valueLoc, "Empty precache value");
                    return false;
                }

                (*obj.config.precache)[prec->type].push_back(prec->value);
                return true;
            }

            bool CompileUsingAnimtree(const AstUsingAnimtree* atr) {
                if (atr->name.empty()) {
                    Error(atr, "Empty animtree");
                    return false;
                }

                // allocate the tree
                obj.animtrees[atr->name];

                // define it at last for #animtree
                obj.lastAnimTree = atr->name;
                return true;
            }

            bool CompileNamespace(const AstNamespace* nsp) {
                // set the current namespace to the one specified
                obj.AddHash(nsp->name);
                obj.currentNamespace = obj.vmInfo->HashField(nsp->name.data());
                if (!obj.fileNameSpace &&
                    obj.gscHandler->HasFlag(tool::gsc::GscObjHandlerBuildFlags::GOHF_FILENAMESPACE)) {
                    obj.fileNameSpace = obj.vmInfo->HashFilePath(nsp->name.data());
                }
                return true;
            }

            bool CompileFileNamespace(const AstFileNamespace* nsp) {
                if (!obj.gscHandler->HasFlag(tool::gsc::GscObjHandlerBuildFlags::GOHF_FILENAMESPACE)) {
                    Warning(nsp, "this vm doesn't support file namespace");
                    return true;
                }

                // set the current file namespace to the one specified
                obj.AddHash(nsp->name);
                obj.fileNameSpace = obj.vmInfo->HashFilePath(nsp->name.data());
                if (!obj.currentNamespace) {
                    obj.currentNamespace = obj.vmInfo->HashField(nsp->name.data());
                }
                return true;
            }

            bool CompileConstExpr(const AstConstExpr* ce) {
                uint64_t hash = hash::Hash64(ce->name.c_str());

                const AstExpr*& expr = m_constexprs[hash];

                if (expr) {
                    Warning(ce, std::format("Redefinition of constexpr {}", ce->name));
                }

                expr = ce->value.get();
                return true;
            }

            bool CompileProg(const AstProg* prog) {
                // find the first namespace (used for multifile inputs)
                for (const NodePtr& item : prog->items) {
                    if (const AstNamespace* nsp = item->As<AstNamespace>()) {
                        if (!CompileNamespace(nsp)) {
                            return false;
                        }
                    } else if (const AstFileNamespace* fnsp = item->As<AstFileNamespace>()) {
                        if (!CompileFileNamespace(fnsp)) {
                            return false;
                        }
                    }
                }

                bool allOk{ true };
                obj.devBlockDepth = 0;
                for (const NodePtr& item : prog->items) {
                    bool ok{ true };
                    switch (item->GetType()) {
                    case AST_DEV_MARKER:
                        if (item->As<AstDevMarker>()->begin) {
                            obj.devBlockDepth++;
                        } else if (!obj.devBlockDepth) {
                            Error(item.get(), "Usage of #/ with no starting /#");
                            return false;
                        } else {
                            obj.devBlockDepth--;
                        }
                        break;
                    case AST_INCLUDE:
                        ok = CompileInclude(item->As<AstInclude>());
                        break;
                    case AST_PRECACHE:
                        ok = CompilePrecache(item->As<AstPrecache>());
                        break;
                    case AST_USING_ANIMTREE:
                        ok = CompileUsingAnimtree(item->As<AstUsingAnimtree>());
                        break;
                    case AST_NAMESPACE:
                        ok = CompileNamespace(item->As<AstNamespace>());
                        break;
                    case AST_FILE_NAMESPACE:
                        ok = CompileFileNamespace(item->As<AstFileNamespace>());
                        break;
                    case AST_CONSTEXPR:
                        ok = CompileConstExpr(item->As<AstConstExpr>());
                        break;
                    case AST_STATIC_ASSERT:
                        // checked by the optimizer (the errors stop the compilation)
                        break;
                    case AST_CLASS_DEF:
                        ok = CompileClass(item->As<AstClassDef>());
                        break;
                    case AST_FUNCTION:
                        ok = CompileFunction(item->As<AstFunction>()) != nullptr;
                        break;
                    case AST_ERROR_STMT:
                        // syntax error, already reported by the parser
                        ok = false;
                        break;
                    default:
                        Error(item.get(), "Bad export rule");
                        ok = false;
                        break;
                    }

                    if (!ok) {
                        // continue to find more errors
                        allOk = false;
                    }
                }

                if (obj.devBlockDepth > 0) {
                    Error(prog, std::format("Missing {} #/", obj.devBlockDepth));
                    return false;
                }

                return allOk;
            }
        };
    } // namespace

    bool CompileAstProg(const ast::AstProg* prog, CompileObject& obj) {
        AstCompiler compiler{ obj };
        return compiler.CompileProg(prog);
    }
} // namespace tool::gsc::compiler
