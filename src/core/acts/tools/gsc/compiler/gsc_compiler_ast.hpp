#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <magic_enum/magic_enum.hpp>

/*
 * AST of the GSC language.
 *
 * The AST is built from the ANTLR parse tree (see gsc_compiler_ast.cpp) and is independent from ANTLR and from the
 * VM definitions: it only describes the syntax of the script (with the source locations of each node), the
 * semantic is applied by the consumers (compiler, formatter, language server, ...).
 */
namespace tool::gsc::opcode {
    struct VmInfo;
} // namespace tool::gsc::opcode

namespace tool::gsc::ast {
    /*
     * Source location. Lines are 1-based, columns are 0-based (same as ANTLR).
     */
    struct Location {
        uint32_t line{};
        uint32_t column{};
        uint32_t endLine{};
        uint32_t endColumn{};

        /*
         * Order the locations by their start (line, column), then by their end (endLine, endColumn)
         */
        bool operator<(const Location& other) const {
            return std::tie(line, column, endLine, endColumn) <
                   std::tie(other.line, other.column, other.endLine, other.endColumn);
        }

        bool operator==(const Location& other) const {
            return std::tie(line, column, endLine, endColumn) ==
                   std::tie(other.line, other.column, other.endLine, other.endColumn);
        }
    };

    class AstNode;
    class AstIdentifier;
    class AstInteger;
    class AstFloat;
    class AstBool;
    class AstUndefined;
    class AstString;
    class AstIString;
    class AstHashString;
    class AstAnimTree;
    class AstAnimRef;
    class AstVector;
    class AstArray;
    class AstStruct;
    class AstClassInit;
    class AstFunctionRef;
    class AstUnary;
    class AstIncDec;
    class AstBinary;
    class AstTernary;
    class AstAssign;
    class AstIs;
    class AstCall;
    class AstMember;
    class AstIndex;
    class AstConstEval;
    class AstBlock;
    class AstDevBlock;
    class AstIf;
    class AstWhile;
    class AstDoWhile;
    class AstFor;
    class AstForeach;
    class AstSwitch;
    class AstExprStmt;
    class AstOperator;
    class AstNop;
    class AstDevOp;
    class AstArrayUnpack;
    class AstFunction;
    class AstDevMarker;
    class AstInclude;
    class AstUsingAnimtree;
    class AstPrecache;
    class AstNamespace;
    class AstFileNamespace;
    class AstConstExpr;
    class AstStaticAssert;
    class AstClassDef;
    class AstErrorExpr;
    class AstErrorStatement;
    class AstProg;

    /*
     * Visitor of the AST nodes, one Visit function per concrete node class. The functions are empty by default, a
     * visitor only has to override the node types it needs.
     */
    class AbstractAstNodeVisitor {
      public:
        virtual ~AbstractAstNodeVisitor() = default;
        virtual void Visit(AstNode& node) {}
        virtual void Visit(AstIdentifier& node) { Visit((AstNode&)node); }
        virtual void Visit(AstInteger& node) { Visit((AstNode&)node); }
        virtual void Visit(AstFloat& node) { Visit((AstNode&)node); }
        virtual void Visit(AstBool& node) { Visit((AstNode&)node); }
        virtual void Visit(AstUndefined& node) { Visit((AstNode&)node); }
        virtual void Visit(AstString& node) { Visit((AstNode&)node); }
        virtual void Visit(AstIString& node) { Visit((AstNode&)node); }
        virtual void Visit(AstHashString& node) { Visit((AstNode&)node); }
        virtual void Visit(AstAnimTree& node) { Visit((AstNode&)node); }
        virtual void Visit(AstAnimRef& node) { Visit((AstNode&)node); }
        virtual void Visit(AstVector& node) { Visit((AstNode&)node); }
        virtual void Visit(AstArray& node) { Visit((AstNode&)node); }
        virtual void Visit(AstStruct& node) { Visit((AstNode&)node); }
        virtual void Visit(AstClassInit& node) { Visit((AstNode&)node); }
        virtual void Visit(AstFunctionRef& node) { Visit((AstNode&)node); }
        virtual void Visit(AstUnary& node) { Visit((AstNode&)node); }
        virtual void Visit(AstIncDec& node) { Visit((AstNode&)node); }
        virtual void Visit(AstBinary& node) { Visit((AstNode&)node); }
        virtual void Visit(AstTernary& node) { Visit((AstNode&)node); }
        virtual void Visit(AstAssign& node) { Visit((AstNode&)node); }
        virtual void Visit(AstIs& node) { Visit((AstNode&)node); }
        virtual void Visit(AstCall& node) { Visit((AstNode&)node); }
        virtual void Visit(AstMember& node) { Visit((AstNode&)node); }
        virtual void Visit(AstIndex& node) { Visit((AstNode&)node); }
        virtual void Visit(AstConstEval& node) { Visit((AstNode&)node); }
        virtual void Visit(AstBlock& node) { Visit((AstNode&)node); }
        virtual void Visit(AstDevBlock& node) { Visit((AstNode&)node); }
        virtual void Visit(AstIf& node) { Visit((AstNode&)node); }
        virtual void Visit(AstWhile& node) { Visit((AstNode&)node); }
        virtual void Visit(AstDoWhile& node) { Visit((AstNode&)node); }
        virtual void Visit(AstFor& node) { Visit((AstNode&)node); }
        virtual void Visit(AstForeach& node) { Visit((AstNode&)node); }
        virtual void Visit(AstSwitch& node) { Visit((AstNode&)node); }
        virtual void Visit(AstExprStmt& node) { Visit((AstNode&)node); }
        virtual void Visit(AstOperator& node) { Visit((AstNode&)node); }
        virtual void Visit(AstNop& node) { Visit((AstNode&)node); }
        virtual void Visit(AstDevOp& node) { Visit((AstNode&)node); }
        virtual void Visit(AstArrayUnpack& node) { Visit((AstNode&)node); }
        virtual void Visit(AstFunction& node) { Visit((AstNode&)node); }
        virtual void Visit(AstDevMarker& node) { Visit((AstNode&)node); }
        virtual void Visit(AstInclude& node) { Visit((AstNode&)node); }
        virtual void Visit(AstUsingAnimtree& node) { Visit((AstNode&)node); }
        virtual void Visit(AstPrecache& node) { Visit((AstNode&)node); }
        virtual void Visit(AstNamespace& node) { Visit((AstNode&)node); }
        virtual void Visit(AstFileNamespace& node) { Visit((AstNode&)node); }
        virtual void Visit(AstConstExpr& node) { Visit((AstNode&)node); }
        virtual void Visit(AstStaticAssert& node) { Visit((AstNode&)node); }
        virtual void Visit(AstClassDef& node) { Visit((AstNode&)node); }
        virtual void Visit(AstErrorExpr& node) { Visit((AstNode&)node); }
        virtual void Visit(AstErrorStatement& node) { Visit((AstNode&)node); }
        virtual void Visit(AstProg& node) { Visit((AstNode&)node); }
    };

// declare the visitor functions of a concrete node class
#define AST_NODE_METHODS                                                                                               \
    /* Visit the node with a visitor @param visitor visitor */                                                         \
    void Visit(AbstractAstNodeVisitor& visitor) override { visitor.Visit(*this); }                                     \
    /* Visit the children nodes with a visitor @param visitor visitor */                                               \
    void VisitChildren(AbstractAstNodeVisitor& visitor) override;                                                      \
    /* @return string version of this node*/                                                                           \
    std::string ToString() const override;

    enum AstType {
        // top level
        AST_PROG,
        AST_DEV_MARKER,
        AST_INCLUDE,
        AST_USING_ANIMTREE,
        AST_PRECACHE,
        AST_NAMESPACE,
        AST_FILE_NAMESPACE,
        AST_CONSTEXPR,
        AST_STATIC_ASSERT,
        AST_CLASS_DEF,
        AST_FUNCTION,
        // statements
        AST_BLOCK,
        AST_DEV_BLOCK,
        AST_IF,
        AST_WHILE,
        AST_DO_WHILE,
        AST_FOR,
        AST_FOREACH,
        AST_SWITCH,
        AST_EXPR_STMT,
        AST_OPERATOR,
        AST_NOP,
        AST_DEVOP,
        AST_ARRAY_UNPACK,
        // expressions
        AST_IDENTIFIER,
        AST_INTEGER,
        AST_FLOAT,
        AST_BOOL,
        AST_UNDEFINED,
        AST_STRING,
        AST_ISTRING,
        AST_HASH_STRING,
        AST_ANIMTREE,
        AST_ANIM_REF,
        AST_VECTOR,
        AST_ARRAY,
        AST_STRUCT,
        AST_CLASS_INIT,
        AST_FUNCTION_REF,
        AST_UNARY,
        AST_INC_DEC,
        AST_BINARY,
        AST_TERNARY,
        AST_ASSIGN,
        AST_IS,
        AST_CALL,
        AST_MEMBER,
        AST_INDEX,
        AST_CONST_EVAL,
        // syntax errors
        AST_ERROR_EXPR,
        AST_ERROR_STMT,
    };

    /*
     * Type of the value of a node, computed after the AST building (see ComputeAstTypes).
     * ADT_ANY means that the type is unknown (variables, calls, ...), the other entries are the types of the VMs
     * (same list as the T10 script variable types). Booleans are integers (like in C, 0 is false).
     */
    enum AstDataType {
        ADT_ANY = 0,
        ADT_UNDEFINED,
        ADT_POINTER,
        ADT_STRING,
        ADT_VECTOR2,
        ADT_VECTOR3,
        ADT_VECTOR4,
        ADT_FLOAT,
        ADT_INTEGER,
        ADT_GUID,
        ADT_LOCALIZED_STRING,
        ADT_XHASH,
        ADT_XHASH_ASSET,
        ADT_XHASH_DVAR,
        ADT_XHASH32,
        ADT_XHASH_SCR,
        ADT_CODEPOS,
        ADT_PRECODEPOS,
        ADT_FUNCTION,
        ADT_BUILTIN_FUNCTION,
        ADT_BUILTIN_METHOD,
        ADT_STACK,
        ADT_ANIMATION,
        ADT_TRY_CATCH,
        ADT_THREAD23,
        ADT_THREAD24,
        ADT_THREAD25,
        ADT_THREAD26,
        ADT_STRUCT,
        ADT_REMOVED_ENTITY,
        ADT_ENTITY,
        ADT_ARRAY,
        ADT_REMOVED_THREAD,
        ADT_FREE,
        ADT_THREAD_LIST,
        ADT_ENDON_LIST,
        ADT_TYPE_COUNT,
    };

} // namespace tool::gsc::ast

/*
 * Names of the types (magic_enum::enum_name), without the ADT_ prefix and in lowercase.
 */
template<>
constexpr magic_enum::customize::customize_t
magic_enum::customize::enum_name<tool::gsc::ast::AstDataType>(tool::gsc::ast::AstDataType value) noexcept {
    using tool::gsc::ast::AstDataType;
    switch (value) {
    case AstDataType::ADT_ANY:
        return "any";
    case AstDataType::ADT_UNDEFINED:
        return "undefined";
    case AstDataType::ADT_POINTER:
        return "pointer";
    case AstDataType::ADT_STRING:
        return "string";
    case AstDataType::ADT_VECTOR2:
        return "vector2";
    case AstDataType::ADT_VECTOR3:
        return "vector3";
    case AstDataType::ADT_VECTOR4:
        return "vector4";
    case AstDataType::ADT_FLOAT:
        return "float";
    case AstDataType::ADT_INTEGER:
        return "integer";
    case AstDataType::ADT_GUID:
        return "guid";
    case AstDataType::ADT_LOCALIZED_STRING:
        return "localized_string";
    case AstDataType::ADT_XHASH:
        return "xhash";
    case AstDataType::ADT_XHASH_ASSET:
        return "xhash_asset";
    case AstDataType::ADT_XHASH_DVAR:
        return "xhash_dvar";
    case AstDataType::ADT_XHASH32:
        return "xhash32";
    case AstDataType::ADT_XHASH_SCR:
        return "xhash_scr";
    case AstDataType::ADT_CODEPOS:
        return "codepos";
    case AstDataType::ADT_PRECODEPOS:
        return "precodepos";
    case AstDataType::ADT_FUNCTION:
        return "function";
    case AstDataType::ADT_BUILTIN_FUNCTION:
        return "builtin_function";
    case AstDataType::ADT_BUILTIN_METHOD:
        return "builtin_method";
    case AstDataType::ADT_STACK:
        return "stack";
    case AstDataType::ADT_ANIMATION:
        return "animation";
    case AstDataType::ADT_TRY_CATCH:
        return "try_catch";
    case AstDataType::ADT_THREAD23:
        return "thread23";
    case AstDataType::ADT_THREAD24:
        return "thread24";
    case AstDataType::ADT_THREAD25:
        return "thread25";
    case AstDataType::ADT_THREAD26:
        return "thread26";
    case AstDataType::ADT_STRUCT:
        return "struct";
    case AstDataType::ADT_REMOVED_ENTITY:
        return "removed_entity";
    case AstDataType::ADT_ENTITY:
        return "entity";
    case AstDataType::ADT_ARRAY:
        return "array";
    case AstDataType::ADT_REMOVED_THREAD:
        return "removed_thread";
    case AstDataType::ADT_FREE:
        return "free";
    case AstDataType::ADT_THREAD_LIST:
        return "thread_list";
    case AstDataType::ADT_ENDON_LIST:
        return "endon_list";
    case AstDataType::ADT_TYPE_COUNT:
        return "type_count";
    default:
        return default_tag;
    }
}

namespace tool::gsc::ast {
    /*
     * Set of the types a value can have. The set can contain known types and the "unknown" flag, which means that the
     * value can also have another type (ADT_ANY). A default set is the unknown type (any), a set without any type is
     * the type of a value that can't exist (unreachable code).
     */
    struct AstTypeSet {
        // 1 << type for each known type, the bit of ADT_ANY isn't used
        uint64_t bits{};
        // the value can have a type that isn't in the bits
        bool unknown{ true };

        static AstTypeSet Any() { return {}; }

        static AstTypeSet Empty() {
            AstTypeSet set{};
            set.unknown = false;
            return set;
        }

        static AstTypeSet Of(AstDataType type) {
            AstTypeSet set{};
            if (type != ADT_ANY) {
                set.bits = 1ull << type;
                set.unknown = false;
            }
            return set;
        }

        bool Has(AstDataType type) const { return type == ADT_ANY ? unknown : ((bits >> type) & 1) != 0; }
        bool IsEmpty() const { return !bits && !unknown; }

        // check if the set has exactly one type, the unknown type counts
        bool IsSingle() const {
            if (unknown) {
                return !bits;
            }
            return bits && !(bits & (bits - 1));
        }

        // get the type if the set contains only one known type, ADT_ANY otherwise
        AstDataType Single() const {
            if (unknown || !IsSingle()) {
                return ADT_ANY;
            }
            for (int type = 1; type <= ADT_TYPE_COUNT; type++) {
                if ((bits >> type) & 1) {
                    return (AstDataType)type;
                }
            }
            return ADT_ANY;
        }

        AstTypeSet Union(const AstTypeSet& other) const {
            AstTypeSet set{};
            set.bits = bits | other.bits;
            set.unknown = unknown || other.unknown;
            return set;
        }

        AstTypeSet Without(AstDataType type) const {
            AstTypeSet set{ *this };
            if (type == ADT_ANY) {
                set.unknown = false;
            } else {
                set.bits &= ~(1ull << type);
            }
            return set;
        }

        // call f(AstDataType) for each type of the set, ADT_ANY for the unknown flag
        template<typename F>
        void ForEach(F&& f) const {
            if (unknown) {
                f(ADT_ANY);
            }
            for (int type = 1; type <= ADT_TYPE_COUNT; type++) {
                if ((bits >> type) & 1) {
                    f((AstDataType)type);
                }
            }
        }

        bool operator==(const AstTypeSet& other) const { return bits == other.bits && unknown == other.unknown; }

        /*
         * Describe the set, the types are separated by a '|' ("undefined | vector3")
         */
        std::string ToString() const;
    };

    class AstNode {
        AstType type;

      public:
        Location loc{};
        // type of the value of the node, ADT_ANY if unknown or if the value can have multiple types
        AstDataType dataType{ ADT_ANY };
        // all the types of the value of the node
        AstTypeSet types{};

        // set the types of the node (and the dataType)
        void SetTypes(const AstTypeSet& set) {
            types = set;
            dataType = set.Single();
        }

        explicit AstNode(AstType type) : type(type) {}
        virtual ~AstNode() = default;
        AstNode(const AstNode&) = delete;
        AstNode& operator=(const AstNode&) = delete;

        constexpr AstType GetType() const { return type; }

        /*
         * Call AbstractAstNodeVisitor::Visit for this node
         */
        virtual void Visit(AbstractAstNodeVisitor& visitor) = 0;

        /*
         * Call Visit on each direct child of this node, in the source order
         */
        virtual void VisitChildren(AbstractAstNodeVisitor& visitor) = 0;

        /*
         * Describe the node in one line (type and main values, not the children)
         */
        virtual std::string ToString() const = 0;

        template<typename T>
        bool Is() const {
            return type == T::TYPE;
        }

        template<typename T>
        T* As() {
            return type == T::TYPE ? static_cast<T*>(this) : nullptr;
        }

        template<typename T>
        const T* As() const {
            return type == T::TYPE ? static_cast<const T*>(this) : nullptr;
        }
    };

    class AstExpr : public AstNode {
      public:
        using AstNode::AstNode;
    };
    class AstStatement : public AstNode {
      public:
        // label defined before the statement ("label: statement"), empty if none
        std::string label{};
        Location labelLoc{};
        using AstNode::AstNode;
    };

    using ExprPtr = std::unique_ptr<AstExpr>;
    using StmtPtr = std::unique_ptr<AstStatement>;
    using NodePtr = std::unique_ptr<AstNode>;

    enum AstSymbolKind {
        // name that isn't declared in the script, it can be a global of the VM
        SYM_UNRESOLVED,
        // variable of the function, declared by its first assignment (or by foreach, array unpack, ...)
        SYM_LOCAL,
        // parameter of the function
        SYM_PARAM,
        // global of the VM (level, game, ...)
        SYM_GLOBAL,
        // #define/#constexpr
        SYM_CONSTEXPR,
        // self
        SYM_SELF,
    };

    /*
     * Symbol of a name, the symbols are owned by a scope
     */
    struct AstSymbol {
        AstSymbolKind kind{ SYM_UNRESOLVED };
        std::string name;
        // location of the declaration (first assignment), empty for the globals
        Location decl{};
        // node of the declaration if any (AstConstExpr for the constexpr)
        const AstNode* node{};
    };

    /*
     * Symbols of a function (the locals and the parameters) or of the script (the constexpr and the globals)
     */
    class AstScope {
        std::vector<std::unique_ptr<AstSymbol>> m_symbols{};
        std::unordered_map<std::string, AstSymbol*> m_byName{};

      public:
        /*
         * Find a symbol with its key
         * @return symbol, null if it isn't defined
         */
        AstSymbol* Find(const std::string& key) const;

        /*
         * Create a symbol and register it with a key, the existing symbol is returned if the key is already used
         */
        AstSymbol* Declare(
            const std::string& key, AstSymbolKind kind, const std::string& name, const Location& decl,
            const AstNode* node = nullptr
        );

        /*
         * Create a symbol that can't be found with Find
         */
        AstSymbol* CreateUnnamed(AstSymbolKind kind, const std::string& name, const Location& decl);

        const std::vector<std::unique_ptr<AstSymbol>>& GetSymbols() const { return m_symbols; }
    };

    /*
     * Expressions
     */

    class AstIdentifier : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_IDENTIFIER;
        AST_NODE_METHODS
        std::string name;
        // symbol of the name, set by ResolveAstNames (null before)
        const AstSymbol* symbol{};
        AstIdentifier() : AstExpr(TYPE) {}
    };

    class AstInteger : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_INTEGER;
        AST_NODE_METHODS
        int64_t value{};
        AstInteger() : AstExpr(TYPE) {}
    };

    class AstFloat : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_FLOAT;
        AST_NODE_METHODS
        float value{};
        AstFloat() : AstExpr(TYPE) {}
    };

    class AstBool : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_BOOL;
        AST_NODE_METHODS
        bool value{};
        AstBool() : AstExpr(TYPE) {}
    };

    class AstUndefined : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_UNDEFINED;
        AST_NODE_METHODS
        AstUndefined() : AstExpr(TYPE) {}
    };

    // "str", the value is unescaped
    class AstString : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_STRING;
        AST_NODE_METHODS
        std::string value;
        AstString() : AstExpr(TYPE) {}
    };

    // &"str", the value is unescaped
    class AstIString : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_ISTRING;
        AST_NODE_METHODS
        std::string value;
        AstIString() : AstExpr(TYPE) {}
    };

    /*
     * Hash of a string: #"str", #type"str", r"str", s"str" and #name (script hash, same as s"name").
     * The hash functions are defined by the VM, the node only has the type and the string.
     */
    class AstHashString : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_HASH_STRING;
        AST_NODE_METHODS
        // type of the hash, mapped with MapVMHashTypeToChar (x64, scr, dvar, ...), the unknown types are errors
        char typeChar{};
        std::string value;
        // hash of the value, 0 until it is computed by the optimizer (it needs the VM) or if it can't be computed
        uint64_t hash{};
        AstHashString() : AstExpr(TYPE) {}
    };

    // $name
    class AstAnimTree : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_ANIMTREE;
        AST_NODE_METHODS
        std::string name;
        AstAnimTree() : AstExpr(TYPE) {}
    };

    // %anim or %tree::anim
    class AstAnimRef : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_ANIM_REF;
        AST_NODE_METHODS
        std::string tree; // empty if the last #using_animtree is used
        std::string anim;
        AstAnimRef() : AstExpr(TYPE) {}
    };

    // (x, y, z)
    class AstVector : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_VECTOR;
        AST_NODE_METHODS
        ExprPtr x;
        ExprPtr y;
        ExprPtr z;
        AstVector() : AstExpr(TYPE) {}
    };

    struct AstKeyValue {
        ExprPtr key; // null for array values without a key
        ExprPtr value;
    };

    // [a, b, key: c]
    class AstArray : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_ARRAY;
        AST_NODE_METHODS
        std::vector<AstKeyValue> items;
        AstArray() : AstExpr(TYPE) {}
    };

    // { key: value, ... }
    class AstStruct : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_STRUCT;
        AST_NODE_METHODS
        std::vector<AstKeyValue> items;
        AstStruct() : AstExpr(TYPE) {}
    };

    // new cls(args)
    class AstClassInit : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_CLASS_INIT;
        AST_NODE_METHODS
        std::string name;
        std::vector<ExprPtr> args;
        AstClassInit() : AstExpr(TYPE) {}
    };

    enum AstFunctionRefKind {
        // &func
        FUNCREF_LOCAL,
        // &nsp::func
        FUNCREF_NAMESPACE,
        // @nsp<path>::func
        FUNCREF_LAZY,
        // &left_value
        FUNCREF_LVALUE,
    };

    class AstFunctionRef : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_FUNCTION_REF;
        AST_NODE_METHODS
        AstFunctionRefKind kind{ FUNCREF_LOCAL };
        std::string nsp;
        std::string path;
        std::string name;
        ExprPtr target; // FUNCREF_LVALUE
        AstFunctionRef() : AstExpr(TYPE) {}
    };

    // !x, ~x
    class AstUnary : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_UNARY;
        AST_NODE_METHODS
        std::string op;
        ExprPtr operand;
        AstUnary() : AstExpr(TYPE) {}
    };

    // ++x, x++, --x, x--
    class AstIncDec : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_INC_DEC;
        AST_NODE_METHODS
        bool increment{};
        bool prefix{};
        ExprPtr target;
        AstIncDec() : AstExpr(TYPE) {}
    };

    /*
     * Binary operators, the name of each value (magic_enum::enum_name) is the operator text and
     * magic_enum::enum_cast can be used to find an operator from its text.
     */
    enum AstBinaryOp {
        BINOP_OR,          // ||
        BINOP_AND,         // &&
        BINOP_COALESCE,    // ??
        BINOP_BIT_OR,      // |
        BINOP_BIT_XOR,     // ^
        BINOP_BIT_AND,     // &
        BINOP_EQ,          // ==
        BINOP_NE,          // !=
        BINOP_SUPER_EQ,    // ===
        BINOP_SUPER_NE,    // !==
        BINOP_LT,          // <
        BINOP_LE,          // <=
        BINOP_GT,          // >
        BINOP_GE,          // >=
        BINOP_LE_SUPER_EQ, // <==
        BINOP_GE_SUPER_EQ, // >==
        BINOP_SHL,         // <<
        BINOP_SHR,         // >>
        BINOP_ADD,         // +
        BINOP_SUB,         // -
        BINOP_MUL,         // *
        BINOP_DIV,         // /
        BINOP_MOD,         // %
    };
} // namespace tool::gsc::ast

template<>
constexpr magic_enum::customize::customize_t
magic_enum::customize::enum_name<tool::gsc::ast::AstBinaryOp>(tool::gsc::ast::AstBinaryOp value) noexcept {
    using tool::gsc::ast::AstBinaryOp;
    switch (value) {
    case AstBinaryOp::BINOP_OR:
        return "||";
    case AstBinaryOp::BINOP_AND:
        return "&&";
    case AstBinaryOp::BINOP_COALESCE:
        return "??";
    case AstBinaryOp::BINOP_BIT_OR:
        return "|";
    case AstBinaryOp::BINOP_BIT_XOR:
        return "^";
    case AstBinaryOp::BINOP_BIT_AND:
        return "&";
    case AstBinaryOp::BINOP_EQ:
        return "==";
    case AstBinaryOp::BINOP_NE:
        return "!=";
    case AstBinaryOp::BINOP_SUPER_EQ:
        return "===";
    case AstBinaryOp::BINOP_SUPER_NE:
        return "!==";
    case AstBinaryOp::BINOP_LT:
        return "<";
    case AstBinaryOp::BINOP_LE:
        return "<=";
    case AstBinaryOp::BINOP_GT:
        return ">";
    case AstBinaryOp::BINOP_GE:
        return ">=";
    case AstBinaryOp::BINOP_LE_SUPER_EQ:
        return "<==";
    case AstBinaryOp::BINOP_GE_SUPER_EQ:
        return ">==";
    case AstBinaryOp::BINOP_SHL:
        return "<<";
    case AstBinaryOp::BINOP_SHR:
        return ">>";
    case AstBinaryOp::BINOP_ADD:
        return "+";
    case AstBinaryOp::BINOP_SUB:
        return "-";
    case AstBinaryOp::BINOP_MUL:
        return "*";
    case AstBinaryOp::BINOP_DIV:
        return "/";
    case AstBinaryOp::BINOP_MOD:
        return "%";
    default:
        return default_tag;
    }
}

namespace tool::gsc::ast {
    // a op b
    class AstBinary : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_BINARY;
        AST_NODE_METHODS
        AstBinaryOp op{ BINOP_ADD };
        Location opLoc{};
        ExprPtr left;
        ExprPtr right;
        AstBinary() : AstExpr(TYPE) {}
    };

    // c ? a : b
    class AstTernary : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_TERNARY;
        AST_NODE_METHODS
        ExprPtr cond;
        ExprPtr onTrue;
        ExprPtr onFalse;
        AstTernary() : AstExpr(TYPE) {}
    };

    // target op value, op is the operator text (=, +=, ...)
    class AstAssign : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_ASSIGN;
        AST_NODE_METHODS
        std::string op;
        Location opLoc{};
        ExprPtr target;
        ExprPtr value;
        AstAssign() : AstExpr(TYPE) {}
    };

    // value is [not] type
    class AstIs : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_IS;
        AST_NODE_METHODS
        ExprPtr value;
        bool negate{};
        std::string typeName;
        Location typeLoc{};
        AstIs() : AstExpr(TYPE) {}
    };

    enum AstCallModifier { CALLMOD_NONE, CALLMOD_THREAD, CALLMOD_CHILDTHREAD, CALLMOD_BUILTIN };

    enum AstCallTargetKind {
        // func(...) or nsp::func(...)
        CALLTARGET_NAME,
        // [[ ptr ]](...)
        CALLTARGET_POINTER,
        // [[ ptr ]]->func(...)
        CALLTARGET_CLASS_POINTER,
    };

    class AstCall : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_CALL;
        AST_NODE_METHODS
        ExprPtr self; // null if no caller
        AstCallModifier modifier{ CALLMOD_NONE };
        Location modifierLoc{};
        AstCallTargetKind targetKind{ CALLTARGET_NAME };
        Location targetLoc{};
        // CALLTARGET_NAME
        std::string nsp;  // empty if none
        bool nspIsPath{}; // nsp is a script path (path::func)
        std::string name; // function name (also used by CALLTARGET_CLASS_POINTER)
        // CALLTARGET_POINTER / CALLTARGET_CLASS_POINTER
        ExprPtr pointer;
        std::vector<ExprPtr> args;
        Location argsLoc{};
        AstCall() : AstExpr(TYPE) {}
    };

    // object.field, object.(expr), object?.field
    class AstMember : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_MEMBER;
        AST_NODE_METHODS
        ExprPtr object;
        bool safe{};       // ?.
        std::string field; // empty if fieldExpr is used
        Location fieldLoc{};
        ExprPtr fieldExpr; // object.(expr)
        AstMember() : AstExpr(TYPE) {}
    };

    // object[index]
    class AstIndex : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_INDEX;
        AST_NODE_METHODS
        ExprPtr object;
        ExprPtr index;
        AstIndex() : AstExpr(TYPE) {}
    };

    /*
     * constexpr(value)
     * The value is computed at compile time, it should be a constant after the optimization (the optimizer replaces
     * the operator by the constant and reports an error if it can't).
     */
    class AstConstEval : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_CONST_EVAL;
        AST_NODE_METHODS
        ExprPtr value;
        AstConstEval() : AstExpr(TYPE) {}
    };

    // expression with a syntax error (the error is reported by the parser)
    class AstErrorExpr : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_ERROR_EXPR;
        AST_NODE_METHODS
        std::string message;
        AstErrorExpr() : AstExpr(TYPE) {}
    };

    /*
     * Statements
     */

    class AstBlock : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_BLOCK;
        AST_NODE_METHODS
        std::vector<StmtPtr> stmts;
        AstBlock() : AstStatement(TYPE) {}
    };

    // /# ... #/
    class AstDevBlock : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_DEV_BLOCK;
        AST_NODE_METHODS
        std::vector<StmtPtr> stmts;
        AstDevBlock() : AstStatement(TYPE) {}
    };

    class AstIf : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_IF;
        AST_NODE_METHODS
        ExprPtr cond;
        StmtPtr onTrue;
        StmtPtr onFalse; // null if no else
        AstIf() : AstStatement(TYPE) {}
    };

    class AstWhile : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_WHILE;
        AST_NODE_METHODS
        ExprPtr cond;
        StmtPtr body;
        AstWhile() : AstStatement(TYPE) {}
    };

    class AstDoWhile : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_DO_WHILE;
        AST_NODE_METHODS
        StmtPtr body;
        ExprPtr cond;
        AstDoWhile() : AstStatement(TYPE) {}
    };

    class AstFor : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_FOR;
        AST_NODE_METHODS
        ExprPtr init; // can be null
        ExprPtr cond; // can be null
        ExprPtr step; // can be null
        StmtPtr body;
        AstFor() : AstStatement(TYPE) {}
    };

    class AstForeach : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_FOREACH;
        AST_NODE_METHODS
        std::string key; // empty if no key
        Location keyLoc{};
        std::string value;
        Location valueLoc{};
        ExprPtr iterable;
        StmtPtr body;
        AstForeach() : AstStatement(TYPE) {}
    };

    struct AstSwitchCase {
        Location loc{};
        bool isDefault{};
        ExprPtr value; // null for default
        std::vector<StmtPtr> stmts;
    };

    class AstSwitch : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_SWITCH;
        AST_NODE_METHODS
        ExprPtr value;
        std::vector<AstSwitchCase> cases;
        AstSwitch() : AstStatement(TYPE) {}
    };

    class AstExprStmt : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_EXPR_STMT;
        AST_NODE_METHODS
        ExprPtr expr;
        AstExprStmt() : AstStatement(TYPE) {}
    };

    enum AstOperatorType {
        OPERATOR_BREAK,
        OPERATOR_CONTINUE,
        OPERATOR_GOTO,
        OPERATOR_RETURN,
        OPERATOR_WAIT,
        OPERATOR_JUMPDEV,
    };

    // break, continue, goto label, return [expr], wait expr, jumpdev label
    class AstOperator : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_OPERATOR;
        AST_NODE_METHODS
        AstOperatorType op{ OPERATOR_BREAK };
        std::string opName;
        std::string target; // label for goto/jumpdev
        Location targetLoc{};
        bool hasTarget{};
        ExprPtr value; // return/wait value
        AstOperator() : AstStatement(TYPE) {}
    };

    class AstNop : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_NOP;
        AST_NODE_METHODS
        ExprPtr count; // null for 1
        AstNop() : AstStatement(TYPE) {}
    };

    class AstDevOp : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_DEVOP;
        AST_NODE_METHODS
        ExprPtr value;
        AstDevOp() : AstStatement(TYPE) {}
    };

    struct AstNamedLoc {
        std::string name;
        Location loc{};
    };

    // [a, b, c] = value
    class AstArrayUnpack : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_ARRAY_UNPACK;
        AST_NODE_METHODS
        std::vector<AstNamedLoc> names;
        ExprPtr value;
        AstArrayUnpack() : AstStatement(TYPE) {}
    };

    // statement or top level element with a syntax error (the error is reported by the parser)
    class AstErrorStatement : public AstStatement {
      public:
        static constexpr AstType TYPE = AST_ERROR_STMT;
        AST_NODE_METHODS
        std::string message;
        AstErrorStatement() : AstStatement(TYPE) {}
    };

    /*
     * Top level
     */

    struct AstParam {
        Location loc{};
        std::string name; // empty for varargs
        Location nameLoc{};
        char modifier{}; // 0, '*' or '&'
        bool vararg{};   // ...
        ExprPtr defaultValue;
    };

    class AstFunction : public AstExpr {
      public:
        static constexpr AstType TYPE = AST_FUNCTION;
        AST_NODE_METHODS
        std::string name; // empty for anonymous functions
        Location nameLoc{};
        bool isPrivate{};
        bool isAutoexec{};
        ExprPtr autoexecOrder; // null if natural order
        bool isEventHandler{};
        std::string eventName;
        Location eventLoc{};
        bool isDetour{};
        // detour nsp, script and func, nsp and script are empty for builtin detours
        std::string detourNsp;
        std::string detourScript;
        std::string detourFunc;
        Location detourLoc{};
        bool arrow{}; // =>
        std::vector<AstParam> params;
        std::unique_ptr<AstBlock> body;
        // symbols of the function, set by ResolveAstNames (null before)
        std::unique_ptr<AstScope> scope;
        AstFunction() : AstExpr(TYPE) {}
    };

    // /# or #/ at the top level
    class AstDevMarker : public AstNode {
      public:
        static constexpr AstType TYPE = AST_DEV_MARKER;
        AST_NODE_METHODS
        bool begin{};
        AstDevMarker() : AstNode(TYPE) {}
    };

    // #include / #using
    class AstInclude : public AstNode {
      public:
        static constexpr AstType TYPE = AST_INCLUDE;
        AST_NODE_METHODS
        std::string path;
        AstInclude() : AstNode(TYPE) {}
    };

    class AstUsingAnimtree : public AstNode {
      public:
        static constexpr AstType TYPE = AST_USING_ANIMTREE;
        AST_NODE_METHODS
        std::string name;
        AstUsingAnimtree() : AstNode(TYPE) {}
    };

    class AstPrecache : public AstNode {
      public:
        static constexpr AstType TYPE = AST_PRECACHE;
        AST_NODE_METHODS
        std::string type;
        Location typeLoc{};
        std::string value;
        Location valueLoc{};
        AstPrecache() : AstNode(TYPE) {}
    };

    class AstNamespace : public AstNode {
      public:
        static constexpr AstType TYPE = AST_NAMESPACE;
        AST_NODE_METHODS
        std::string name;
        AstNamespace() : AstNode(TYPE) {}
    };

    class AstFileNamespace : public AstNode {
      public:
        static constexpr AstType TYPE = AST_FILE_NAMESPACE;
        AST_NODE_METHODS
        std::string name;
        AstFileNamespace() : AstNode(TYPE) {}
    };

    // #constexpr / #define
    class AstConstExpr : public AstNode {
      public:
        static constexpr AstType TYPE = AST_CONSTEXPR;
        AST_NODE_METHODS
        std::string name;
        Location nameLoc{};
        ExprPtr value;
        AstConstExpr() : AstNode(TYPE) {}
    };

    /*
     * #static_assert(condition, "message");
     * The condition is checked at compile time, it should be a constant number (the optimizer reports an error if the
     * condition is false or if it isn't a constant).
     */
    class AstStaticAssert : public AstNode {
      public:
        static constexpr AstType TYPE = AST_STATIC_ASSERT;
        AST_NODE_METHODS
        ExprPtr condition;
        // message reported if the condition is false, empty if none
        std::string message;
        Location messageLoc{};
        AstStaticAssert() : AstNode(TYPE) {}
    };

    struct AstClassVar {
        Location loc{};
        std::string name;
        ExprPtr defaultValue;
    };

    class AstClassDef : public AstNode {
      public:
        static constexpr AstType TYPE = AST_CLASS_DEF;
        AST_NODE_METHODS
        std::string name;
        Location nameLoc{};
        std::vector<std::string> parents;
        std::vector<AstClassVar> vars;
        std::vector<std::unique_ptr<AstFunction>> functions;
        AstClassDef() : AstNode(TYPE) {}
    };

    class AstProg : public AstNode {
      public:
        static constexpr AstType TYPE = AST_PROG;
        AST_NODE_METHODS
        // top level elements, in the source order, the invalid elements are AstErrorStatement
        std::vector<NodePtr> items;
        // symbols of the script (constexpr and globals), set by ResolveAstNames (null before)
        std::unique_ptr<AstScope> scope;
        AstProg() : AstNode(TYPE) {}
    };

    // a hint is a possible issue, it isn't important enough for a warning (value that can be undefined, ...)
    enum AstDiagnosticLevel { AST_DIAG_ERROR, AST_DIAG_WARNING, AST_DIAG_HINT };

    struct AstDiagnostic {
        AstDiagnosticLevel level{ AST_DIAG_ERROR };
        Location loc{};
        std::string message;
    };

    struct AstParseResult {
        std::unique_ptr<AstProg> prog;
        std::vector<AstDiagnostic> diagnostics;
        size_t syntaxErrors{};

        bool HasErrors() const;
    };

    // expected types of the params of an operator, ADT_ANY to not check a param
    struct AstOperatorSignature {
        std::vector<AstDataType> params;
        // type of the params after params
        AstDataType variadic{ ADT_ANY };
    };

    /*
     * Information of the VM used to resolve the names of the variables and to check the types. The names are case
     * insensitive.
     */
    struct AstResolveContext {
        // globals of the VM (level, game, ...)
        std::unordered_set<std::string> globals;
        // functions of the VM declaring the variables passed in their params (waittill, ...)
        std::unordered_set<std::string> unpackOperators;
        // true if the globals contain all the globals of the VM, the unknown names are reported as warnings
        bool complete{};
        // params of the operators of the VM, used to check their types
        std::unordered_map<std::string, AstOperatorSignature> operators;

        void AddOperatorSignature(std::string_view name, AstOperatorSignature signature);
        const AstOperatorSignature* GetOperatorSignature(std::string_view name) const;
        void AddGlobal(std::string_view name);
        void AddUnpackOperator(std::string_view name);
        bool IsGlobal(std::string_view name) const;
        bool IsUnpackOperator(std::string_view name) const;
    };

    /*
     * Resolve the names of an AST: the scopes of the script and of the functions are created and the identifiers are
     * linked to their symbol (constexpr, self, global, local, parameter). The names are resolved like the compiler
     * does, in the order of the source: a local is declared by its first assignment, the names that can't be found are
     * unresolved symbols. ParseGscAst calls it, it can be called again to use another context.
     * @param prog AST
     * @param context information of the VM, null to resolve without the globals
     * @param diagnostics diagnostics to add the warnings to
     */
    void ResolveAstNames(AstProg& prog, const AstResolveContext* context, std::vector<AstDiagnostic>& diagnostics);

    /*
     * Compute the types of the nodes of an AST (children before parents), the invalid operations are reported as
     * warnings in the diagnostics (and as hints if only some of the possible types are invalid). The types of the
     * variables are computed following the flow of the function: the type of a variable is the type of its last
     * assignment, the types are merged after the conditions and the loops. The names are resolved by
     * ResolveAstNames, it is called without context if it wasn't called.
     * ParseGscAst calls it, it only needs to be called again after changing the AST.
     * @param prog AST
     * @param diagnostics diagnostics to add the warnings to
     */
    void
    ComputeAstTypes(AstProg& prog, std::vector<AstDiagnostic>& diagnostics, const AstResolveContext* context = nullptr);

    /*
     * Parse a GSC source (already preprocessed) into an AST.
     * The syntax errors are reported in the diagnostics and the invalid parts of the AST are replaced by error nodes
     * (AstErrorExpr/AstErrorStatement), so the AST can always be used.
     * The names are resolved and the types are computed (ResolveAstNames and ComputeAstTypes).
     * @param source preprocessed source
     * @param context information of the VM used to resolve the names, null to ignore the globals of the VM
     * @return result
     */
    AstParseResult ParseGscAst(const std::string& source, const AstResolveContext* context = nullptr);

    /*
     * Get the name of a datatype
     * @param type datatype name
     * @return view of the name
     */
    std::string_view TypeName(AstDataType type);
} // namespace tool::gsc::ast
