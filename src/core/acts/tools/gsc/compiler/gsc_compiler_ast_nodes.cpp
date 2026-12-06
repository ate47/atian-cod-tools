#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

namespace tool::gsc::ast {
    namespace {
        void VisitNode(const NodePtr& node, AbstractAstNodeVisitor& visitor) {
            if (node) {
                node->Visit(visitor);
            }
        }
        void VisitNode(const ExprPtr& node, AbstractAstNodeVisitor& visitor) {
            if (node) {
                node->Visit(visitor);
            }
        }
        void VisitNode(const StmtPtr& node, AbstractAstNodeVisitor& visitor) {
            if (node) {
                node->Visit(visitor);
            }
        }
        template<typename T>
        void VisitNode(const std::unique_ptr<T>& node, AbstractAstNodeVisitor& visitor) {
            if (node) {
                node->Visit(visitor);
            }
        }
        template<typename T>
        void VisitAll(const std::vector<T>& nodes, AbstractAstNodeVisitor& visitor) {
            for (const T& node : nodes) {
                VisitNode(node, visitor);
            }
        }

        std::string Quote(const std::string& str) { return std::format("\"{}\"", str); }
    } // namespace

    void AstErrorExpr::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstErrorExpr::ToString() const { return std::format("AstErrorExpr({})", message); }

    void AstErrorStatement::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstErrorStatement::ToString() const { return std::format("AstErrorStatement({})", message); }

    /*
     * Top level
     */

    void AstProg::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitAll(items, visitor); }
    std::string AstProg::ToString() const { return std::format("AstProg({} items)", items.size()); }

    void AstDevMarker::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstDevMarker::ToString() const { return begin ? "AstDevMarker(/#)" : "AstDevMarker(#/)"; }

    void AstInclude::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstInclude::ToString() const { return std::format("AstInclude({})", path); }

    void AstUsingAnimtree::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstUsingAnimtree::ToString() const { return std::format("AstUsingAnimtree({})", Quote(name)); }

    void AstPrecache::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstPrecache::ToString() const { return std::format("AstPrecache({}, {})", Quote(type), Quote(value)); }

    void AstNamespace::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstNamespace::ToString() const { return std::format("AstNamespace({})", name); }

    void AstFileNamespace::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstFileNamespace::ToString() const { return std::format("AstFileNamespace({})", name); }

    void AstConstExpr::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(value, visitor); }
    std::string AstConstExpr::ToString() const { return std::format("AstConstExpr({})", name); }

    void AstStaticAssert::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(condition, visitor); }
    std::string AstStaticAssert::ToString() const {
        return message.empty() ? "AstStaticAssert" : std::format("AstStaticAssert({})", Quote(message));
    }

    void AstClassDef::VisitChildren(AbstractAstNodeVisitor& visitor) {
        for (const AstClassVar& var : vars) {
            VisitNode(var.defaultValue, visitor);
        }
        VisitAll(functions, visitor);
    }
    std::string AstClassDef::ToString() const {
        return std::format(
            "AstClassDef({}, {} parents, {} vars, {} functions)",
            name,
            parents.size(),
            vars.size(),
            functions.size()
        );
    }

    void AstFunction::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(autoexecOrder, visitor);
        for (const AstParam& param : params) {
            VisitNode(param.defaultValue, visitor);
        }
        VisitNode(body, visitor);
    }
    std::string AstFunction::ToString() const {
        std::string res{ std::format("AstFunction({}", name.empty() ? "<anonymous>" : name) };
        if (isPrivate) {
            res += ", private";
        }
        if (isAutoexec) {
            res += ", autoexec";
        }
        if (isEventHandler) {
            res += std::format(", event_handler[{}]", eventName);
        }
        if (isDetour) {
            res += std::format(", detour {}<{}>::{}", detourNsp, detourScript, detourFunc);
        }
        res += std::format(", {} params)", params.size());
        return res;
    }

    /*
     * Statements
     */

    void AstBlock::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitAll(stmts, visitor); }
    std::string AstBlock::ToString() const { return std::format("AstBlock({} statements)", stmts.size()); }

    void AstDevBlock::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitAll(stmts, visitor); }
    std::string AstDevBlock::ToString() const { return std::format("AstDevBlock({} statements)", stmts.size()); }

    void AstIf::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(cond, visitor);
        VisitNode(onTrue, visitor);
        VisitNode(onFalse, visitor);
    }
    std::string AstIf::ToString() const { return onFalse ? "AstIf(with else)" : "AstIf"; }

    void AstWhile::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(cond, visitor);
        VisitNode(body, visitor);
    }
    std::string AstWhile::ToString() const { return "AstWhile"; }

    void AstDoWhile::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(body, visitor);
        VisitNode(cond, visitor);
    }
    std::string AstDoWhile::ToString() const { return "AstDoWhile"; }

    void AstFor::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(init, visitor);
        VisitNode(cond, visitor);
        VisitNode(step, visitor);
        VisitNode(body, visitor);
    }
    std::string AstFor::ToString() const { return "AstFor"; }

    void AstForeach::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(iterable, visitor);
        VisitNode(body, visitor);
    }
    std::string AstForeach::ToString() const {
        if (key.empty()) {
            return std::format("AstForeach({})", value);
        }
        return std::format("AstForeach({}, {})", key, value);
    }

    void AstSwitch::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(value, visitor);
        for (const AstSwitchCase& c : cases) {
            VisitNode(c.value, visitor);
            VisitAll(c.stmts, visitor);
        }
    }
    std::string AstSwitch::ToString() const { return std::format("AstSwitch({} cases)", cases.size()); }

    void AstExprStmt::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(expr, visitor); }
    std::string AstExprStmt::ToString() const { return "AstExprStmt"; }

    void AstOperator::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(value, visitor); }
    std::string AstOperator::ToString() const {
        if (hasTarget) {
            return std::format("AstOperator({} {})", opName, target);
        }
        return std::format("AstOperator({})", opName);
    }

    void AstNop::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(count, visitor); }
    std::string AstNop::ToString() const { return "AstNop"; }

    void AstDevOp::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(value, visitor); }
    std::string AstDevOp::ToString() const { return "AstDevOp"; }

    void AstArrayUnpack::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(value, visitor); }
    std::string AstArrayUnpack::ToString() const {
        std::string res{ "AstArrayUnpack(" };
        for (size_t i = 0; i < names.size(); i++) {
            if (i) {
                res += ", ";
            }
            res += names[i].name;
        }
        return res + ")";
    }

    /*
     * Expressions
     */

    void AstIdentifier::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstIdentifier::ToString() const { return std::format("AstIdentifier({})", name); }

    void AstInteger::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstInteger::ToString() const { return std::format("AstInteger({})", value); }

    void AstFloat::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstFloat::ToString() const { return std::format("AstFloat({})", value); }

    void AstBool::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstBool::ToString() const { return std::format("AstBool({})", value); }

    void AstUndefined::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstUndefined::ToString() const { return "AstUndefined"; }

    void AstString::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstString::ToString() const { return std::format("AstString({})", Quote(value)); }

    void AstIString::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstIString::ToString() const { return std::format("AstIString({})", Quote(value)); }

    void AstHashString::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstHashString::ToString() const {
        if (!hash) {
            return std::format("AstHashString({}, {})", typeChar, Quote(value));
        }
        return std::format("AstHashString({}, {}, 0x{:x})", typeChar, Quote(value), hash);
    }

    void AstAnimTree::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstAnimTree::ToString() const { return std::format("AstAnimTree(${})", name); }

    void AstAnimRef::VisitChildren(AbstractAstNodeVisitor& visitor) {}
    std::string AstAnimRef::ToString() const {
        if (tree.empty()) {
            return std::format("AstAnimRef(%{})", anim);
        }
        return std::format("AstAnimRef(%{}::{})", tree, anim);
    }

    void AstVector::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(x, visitor);
        VisitNode(y, visitor);
        VisitNode(z, visitor);
    }
    std::string AstVector::ToString() const { return "AstVector"; }

    void AstArray::VisitChildren(AbstractAstNodeVisitor& visitor) {
        for (const AstKeyValue& item : items) {
            VisitNode(item.key, visitor);
            VisitNode(item.value, visitor);
        }
    }
    std::string AstArray::ToString() const { return std::format("AstArray({} items)", items.size()); }

    void AstStruct::VisitChildren(AbstractAstNodeVisitor& visitor) {
        for (const AstKeyValue& item : items) {
            VisitNode(item.key, visitor);
            VisitNode(item.value, visitor);
        }
    }
    std::string AstStruct::ToString() const { return std::format("AstStruct({} items)", items.size()); }

    void AstClassInit::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitAll(args, visitor); }
    std::string AstClassInit::ToString() const { return std::format("AstClassInit({})", name); }

    void AstFunctionRef::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(target, visitor); }
    std::string AstFunctionRef::ToString() const {
        switch (kind) {
        case FUNCREF_LOCAL:
            return std::format("AstFunctionRef(&{})", name);
        case FUNCREF_NAMESPACE:
            return std::format("AstFunctionRef(&{}::{})", nsp, name);
        case FUNCREF_LAZY:
            return std::format("AstFunctionRef(@{}<{}>::{})", nsp, path, name);
        case FUNCREF_LVALUE:
            return "AstFunctionRef(&lvalue)";
        }
        return "AstFunctionRef";
    }

    void AstUnary::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(operand, visitor); }
    std::string AstUnary::ToString() const { return std::format("AstUnary({})", op); }

    void AstIncDec::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(target, visitor); }
    std::string AstIncDec::ToString() const {
        const char* opName{ increment ? "++" : "--" };
        return std::format("AstIncDec({})", prefix ? std::format("{}x", opName) : std::format("x{}", opName));
    }

    void AstBinary::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(left, visitor);
        VisitNode(right, visitor);
    }
    std::string AstBinary::ToString() const { return std::format("AstBinary({})", magic_enum::enum_name(op)); }

    void AstTernary::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(cond, visitor);
        VisitNode(onTrue, visitor);
        VisitNode(onFalse, visitor);
    }
    std::string AstTernary::ToString() const { return "AstTernary"; }

    void AstAssign::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(target, visitor);
        VisitNode(value, visitor);
    }
    std::string AstAssign::ToString() const { return std::format("AstAssign({})", op); }

    void AstIs::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(value, visitor); }
    std::string AstIs::ToString() const { return std::format("AstIs({}{})", negate ? "not " : "", typeName); }

    void AstCall::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(self, visitor);
        VisitNode(pointer, visitor);
        VisitAll(args, visitor);
    }
    std::string AstCall::ToString() const {
        std::string res{ "AstCall(" };
        if (self) {
            res += "method ";
        }
        switch (modifier) {
        case CALLMOD_THREAD:
            res += "thread ";
            break;
        case CALLMOD_CHILDTHREAD:
            res += "childthread ";
            break;
        case CALLMOD_BUILTIN:
            res += "builtin ";
            break;
        case CALLMOD_NONE:
            break;
        }
        switch (targetKind) {
        case CALLTARGET_NAME:
            if (!nsp.empty()) {
                res += nsp + "::";
            }
            res += name;
            break;
        case CALLTARGET_POINTER:
            res += "[[ptr]]";
            break;
        case CALLTARGET_CLASS_POINTER:
            res += "[[ptr]]->" + name;
            break;
        }
        return res + std::format(", {} args)", args.size());
    }

    void AstMember::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(object, visitor);
        VisitNode(fieldExpr, visitor);
    }
    std::string AstMember::ToString() const {
        return std::format("AstMember({}{})", safe ? "?." : ".", fieldExpr ? "(expr)" : field);
    }

    void AstIndex::VisitChildren(AbstractAstNodeVisitor& visitor) {
        VisitNode(object, visitor);
        VisitNode(index, visitor);
    }
    std::string AstIndex::ToString() const { return "AstIndex"; }

    void AstConstEval::VisitChildren(AbstractAstNodeVisitor& visitor) { VisitNode(value, visitor); }
    std::string AstConstEval::ToString() const { return "AstConstEval"; }

    /*
     * Scopes
     */

    AstSymbol* AstScope::Find(const std::string& key) const {
        std::unordered_map<std::string, AstSymbol*>::const_iterator it{ m_byName.find(key) };
        return it == m_byName.end() ? nullptr : it->second;
    }

    AstSymbol* AstScope::Declare(
        const std::string& key, AstSymbolKind kind, const std::string& name, const Location& decl, const AstNode* node
    ) {
        AstSymbol* existing{ Find(key) };
        if (existing) {
            return existing;
        }
        AstSymbol* symbol{ CreateUnnamed(kind, name, decl) };
        symbol->node = node;
        m_byName[key] = symbol;
        return symbol;
    }

    AstSymbol* AstScope::CreateUnnamed(AstSymbolKind kind, const std::string& name, const Location& decl) {
        std::unique_ptr<AstSymbol>& symbol{ m_symbols.emplace_back(std::make_unique<AstSymbol>()) };
        symbol->kind = kind;
        symbol->name = name;
        symbol->decl = decl;
        return symbol.get();
    }

} // namespace tool::gsc::ast
